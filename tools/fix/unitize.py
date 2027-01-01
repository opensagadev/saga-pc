#!/usr/bin/env python3
"""Rebuild one retail translation unit from the definitions spread over our files.

Given a retail address range and a target source file, move every function
definition mapped into that range (config/symbols.csv) from its current file
into the target, in retail address order. File-scope items the moved code
needs travel with it:

  * declarations (prototypes, extern variables, typedefs, structs, enums,
    macros) are copied, and removed from the old file when nothing there
    still uses them;
  * definitions of file-scope variables used only by moved code are moved;
    shared non-static ones stay and the target gets an extern declaration;
  * a source file left without function definitions is merged into the
    target entirely and deleted; references to its path in config/, tools/
    and the Makefile are rewritten to the target.

C definitions moved into a C++ target are wrapped in extern "C" so linker
names do not change. Everything the tool cannot decide safely is printed as
a TODO list (static helpers shared with code that stays behind, conflicting
declarations, C++ code moved into C, ...). Build and fix those by hand.

  python3 tools/fix/unitize.py plan  0x553700-0x557090 src/legoapi/gizspinner.cpp
  python3 tools/fix/unitize.py apply 0x553700-0x557090 src/legoapi/gizspinner.cpp
  python3 tools/fix/unitize.py plan  0x553700        # range and target from config/units.csv
  make check-objects; python3 tools/fix/unitize.py fixconfig

With a single address and no target, the range and target file are the
config/units.csv row (the target compiland of config/layout-target.csv) that
contains it; undetermined compilands have no target and are refused.

`fixconfig` re-keys config/*.json "unit"/"owner_unit" fields whose unit no
longer defines the named symbol to the one unit that now does.
"""
import argparse
import collections
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

IDENT = re.compile(r"[A-Za-z_]\w*")
# A preprocessor line with its backslash continuations.
PREPROCESSOR = re.compile(r"^[ \t]*#(?:\\\n|[^\n])*\n?", re.M)
FUNCTION_KINDS = {"FUNCTION_DECL", "CXX_METHOD", "CONSTRUCTOR", "DESTRUCTOR", "FUNCTION_TEMPLATE"}
TYPE_KINDS = {"TYPEDEF_DECL", "STRUCT_DECL", "UNION_DECL", "ENUM_DECL", "CLASS_DECL"}
PATH_FILES = ("config/*.json", "tools/*.py", "Makefile")


# ---------------------------------------------------------------- source model

class Item:
    """A top-level span of a source file: one declaration or definition."""

    def __init__(self, source, start, end, kind, names, cursor=None):
        self.source, self.start, self.end, self.kind = source, start, end, kind
        self.names = set(names)
        self.mangled = set()
        self.function = False     # function definition
        self.definition = False   # variable/function definition (owns storage)
        self.static = False
        self.c_block = False      # inside an extern "C" { } block in a C++ file
        self.cursor = cursor

    @property
    def text(self):
        return self.source.text[self.start:self.end]

    def refs(self):
        own = self.names
        return {m for m in IDENT.findall(strip_comments(self.text)) if m not in own}

    def __repr__(self):
        return f"<{self.kind} {sorted(self.names)} {self.source.path}:{self.start}-{self.end}>"


COMMENT_OR_STRING = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)



def headers_text():
    """The text of every module header (what a unit can see declared)."""
    import decomp  # noqa: F401, PLC0415 (tells the shared tools about this game)
    from source import standalone  # noqa: PLC0415
    return "\n".join((ROOT / "src" / header).read_text(encoding="latin-1") for header in standalone.module_headers())

def strip_comments(text):
    """Blank comments and string/char literals, keeping every offset."""
    def blank(match):
        token = match.group(0)
        if token[0] in "\"'":
            return token[0] + " " * (len(token) - 2) + token[-1]
        return re.sub(r"[^\n]", " ", token)
    return COMMENT_OR_STRING.sub(blank, text)


class Source:
    def __init__(self, path, text=None):
        self.path = path
        self.text = text if text is not None else (ROOT / path).read_text(encoding="latin-1")
        self.cxx = path.endswith(".cpp")
        self.items = []
        self.blocks = []   # (open_start, open_end, close_start, close_end) of extern "C" { }

    def line_start(self, offset):
        return self.text.rfind("\n", 0, offset) + 1

    def expand(self, start, end):
        """Grow a cursor extent to whole lines: leading comments, trailing ; and newline."""
        text = self.text
        i = end
        while i < len(text) and text[i] in " \t":
            i += 1
        if i < len(text) and text[i] == ";":
            end = i + 1
        rest = text.find("\n", end)
        rest = len(text) if rest < 0 else rest
        tail = text[end:rest].strip()
        if not tail or tail.startswith("//") or (tail.startswith("/*") and tail.endswith("*/")):
            end = min(len(text), rest + 1)
        line = self.line_start(start)
        if text[line:start].strip() == "":
            start = line
            # Attach directly preceding comment lines.
            while start > 0:
                prev = self.line_start(start - 1)
                content = text[prev:start].strip()
                if content.startswith("//"):
                    start = prev
                elif content.endswith("*/"):
                    opening = text.rfind("/*", 0, start)
                    if opening < 0 or text[self.line_start(opening):opening].strip():
                        break
                    start = self.line_start(opening)
                else:
                    break
        return start, end


def parse(source):
    """Fill source.items using libclang."""
    import clang.cindex as ci
    import decomp  # noqa: F401, PLC0415 (tells the shared tools about this game)
    from vc8 import project  # noqa: PLC0415
    global _INDEX
    if _INDEX is None:
        _INDEX = ci.Index.create()
    name = str(ROOT / source.path)
    tu = _INDEX.parse(name, args=project.game.analysis_args(source.path),
                      unsaved_files=[(name, source.text)],
                      options=ci.TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD)
    errors = [d for d in tu.diagnostics if d.severity >= 3 and d.location.file
              and d.location.file.name == name]
    if errors:
        raise ValueError(f"{source.path}: libclang errors: {errors[0].spelling}")
    raw = []

    def mine(cursor):
        start, end = cursor.extent.start, cursor.extent.end
        return start.file is not None and start.file.name == name and end.file is not None \
            and end.file.name == name

    def visit(parent, in_block):
        for cursor in parent.get_children():
            if not mine(cursor):
                continue
            kind = cursor.kind.name
            if kind == "LINKAGE_SPEC":
                start, end = cursor.extent.start.offset, cursor.extent.end.offset
                children = [c for c in cursor.get_children() if mine(c)]
                first = children[0].extent.start.offset if children else end
                if "{" in source.text[start:first]:
                    brace = source.text.index("{", start)
                    source.blocks.append((start, brace + 1, end - 1, end))
                    visit(cursor, True)
                else:
                    for child in children:
                        raw.append((start, child.extent.end.offset, child, False))
                continue
            if kind in ("NAMESPACE",):
                raise ValueError(f"{source.path}: namespaces are not supported")
            if kind in ("MACRO_INSTANTIATION", "MACRO_DEFINITION", "INCLUSION_DIRECTIVE"):
                continue
            raw.append((cursor.extent.start.offset, cursor.extent.end.offset, cursor, in_block))

    visit(tu.cursor, False)
    # Preprocessor lines: includes, defines, pragmas.
    for match in PREPROCESSOR.finditer(source.text):
        line = match.group(0)
        directive = re.match(r"\s*#\s*(\w+)\s*(\w*)", line)
        kind = {"include": "include", "define": "macro", "pragma": "pragma",
                "undef": "undef"}.get(directive.group(1), "pp")
        names = [directive.group(2)] if kind == "macro" else []
        if any(s <= match.start() < e for s, e, _, _ in raw if s != e):
            continue
        raw.append((match.start(), match.end(), kind, names))
    raw.sort(key=lambda r: (r[0], -r[1]))
    items = []
    for start, end, cursor, extra in raw:
        if isinstance(cursor, str):
            item = Item(source, start, end, cursor, extra)
            items.append(item)
            continue
        kind = cursor.kind.name
        names = [cursor.spelling] if cursor.spelling else []
        if kind == "ENUM_DECL":
            names += [c.spelling for c in cursor.get_children() if c.kind.name == "ENUM_CONSTANT_DECL"]
        if not (kind in FUNCTION_KINDS and cursor.is_definition()):
            end = statement_end(source.text, start, end)
        start, end = source.expand(start, end)
        if items and start < items[-1].end and items[-1].cursor is not None:
            # Overlapping extents (struct inside typedef, multi-declarators): one item.
            last = items[-1]
            last.end = max(last.end, end)
            last.names.update(names)
            merge_flags(last, cursor, kind)
            continue
        if kind.startswith("TYPEDEF") and cursor.spelling.startswith("saga_static_assert_"):
            kind, names = "assert", []
        item = Item(source, start, end, classify(kind), names, cursor)
        item.c_block = extra
        merge_flags(item, cursor, kind)
        items.append(item)
    source.items = group_segments(items)
    return source


SEGMENT_OPEN = re.compile(r'#\s*pragma\s+(\w+_seg)\s*\(\s*"')
SEGMENT_CLOSE = re.compile(r'#\s*pragma\s+(\w+_seg)\s*\(\s*\)')


def group_segments(items):
    """`#pragma data_seg("x")` ... `#pragma data_seg()` regions travel as one item."""
    out, i = [], 0
    while i < len(items):
        item = items[i]
        opening = SEGMENT_OPEN.search(item.text) if item.kind == "pragma" else None
        if opening:
            j = i + 1
            while j < len(items) and not (items[j].kind == "pragma" and SEGMENT_CLOSE.search(items[j].text)
                                          and SEGMENT_CLOSE.search(items[j].text).group(1) == opening.group(1)):
                j += 1
            if j < len(items):
                inner = items[i + 1:j]
                group = Item(item.source, item.start, items[j].end,
                             "variable" if any(x.kind == "variable" for x in inner) else "pp",
                             set().union(*[x.names for x in inner]) if inner else set())
                group.definition = any(x.definition for x in inner)
                group.static = any(x.static for x in inner)
                group.c_block = item.c_block or any(x.c_block for x in inner)
                for x in inner:
                    group.mangled |= x.mangled
                out.append(group)
                i = j + 1
                continue
        out.append(item)
        i += 1
    return out


def statement_end(text, start, end):
    """End of a declaration: libclang stops some declarator extents early
    (`void (__cdecl *name)(args)` ends at the name). Extend to the ';' that
    closes the declaration at bracket depth zero."""
    clean = strip_comments(text)
    depth = 0
    for i in range(start, len(clean)):
        ch = clean[i]
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
            if depth < 0:
                return end
        elif ch == ";" and depth == 0:
            return max(end, i)
    return end


def classify(kind):
    if kind in FUNCTION_KINDS:
        return "function"
    if kind == "VAR_DECL":
        return "variable"
    if kind in TYPE_KINDS:
        return "type"
    return kind.lower()


def merge_flags(item, cursor, kind):
    if kind in FUNCTION_KINDS or kind == "VAR_DECL":
        if cursor.is_definition() and not (kind == "VAR_DECL" and cursor.storage_class.name == "EXTERN"):
            item.definition = True
            item.function = item.function or kind in FUNCTION_KINDS
        if cursor.storage_class.name == "STATIC":
            item.static = True
        if cursor.mangled_name:
            item.mangled.add(cursor.mangled_name)
    if kind in TYPE_KINDS:
        item.kind = "type"


_INDEX = None


# ---------------------------------------------------------------- planning

def range_symbols(lo, hi):
    from tools.lib import load_symbols
    return [r for r in load_symbols() if r["address"] is not None and r["size"] and lo <= r["address"] < hi]


def defining_units(symbols):
    """symbol -> list of units whose current object defines it."""
    from tools.lib import DefinitionIndex, compiled_objects
    index = DefinitionIndex(compiled_objects())
    return {s: [u for u, _ in index.definitions_for(s)] for s in symbols}


def prototype(item):
    """Declaration for a function definition: its text up to the body."""
    text = item.text
    head = text[:brace_index(text)].rstrip()
    lines = [line for line in head.splitlines()
             if not line.strip().startswith(("//", "/*", "*"))]
    return "\n".join(lines).strip() + ";\n"


def brace_index(text):
    clean = strip_comments(text)
    return clean.index("{")


def head_text(item):
    """A function definition's text up to its body; other items whole."""
    if item.function and item.definition and "{" in strip_comments(item.text):
        return item.text[:brace_index(item.text)]
    return item.text


def extern_declaration(item):
    """extern declaration for a variable definition (single declarator)."""
    text = strip_comments(item.text).strip()
    text = re.sub(r"^extern\s+\"C\"\s*", "", text)
    head = text.split("=", 1)[0].rstrip().rstrip(";").rstrip()
    head = re.sub(r"^(static\s+)", "", head)
    return f"extern {head};\n"


class Plan:
    def __init__(self, lo, hi, target):
        self.lo, self.hi, self.target = lo, hi, target
        self.todo, self.notes = [], []
        self.sources = {}
        self.moved = []          # (address, item) functions in retail order
        self.moved_data = []     # items moved (variables, file-merge leftovers)
        self.copied = []         # declarations copied
        self.deleted = []        # source paths merged and deleted
        self.target_rest = []    # target functions outside the range
        self.helpers = []        # unmapped static helpers copied into the target
        self.renames = {}        # helper name -> equivalent helper kept


_TEXT = None


def called_from(address, lo, hi):
    """True when retail code in [lo, hi] has a direct call or jump (rel32) to `address`."""
    global _TEXT
    if _TEXT is None:
        from tools.lib import project, retail
        target = project()["target"]
        pe = retail(target)
        text_va = int(str(target["text_va"]), 0)
        _TEXT = (text_va, pe.read_va(text_va, int(str(target["text_size"]), 0)))
    text_va, code = _TEXT
    start, end = max(lo, text_va), min(hi + 1, text_va + len(code))
    for offset in range(start - text_va, end - text_va - 4):
        if code[offset] in (0xE8, 0xE9) and \
                text_va + offset + 5 + int.from_bytes(code[offset + 1:offset + 5], "little", signed=True) == address:
            return True
    return False


def build_plan(lo, hi, target):
    plan = Plan(lo, hi, target)
    rows = range_symbols(lo, hi)
    units = defining_units([r["symbol"] for r in rows])
    by_source = collections.defaultdict(list)
    for r in rows:
        found = units.get(r["symbol"]) or []
        if not found:
            continue
        if len(found) > 1:
            plan.todo.append(f"{r['symbol']} is defined in several units: {', '.join(found)}; not moved")
            continue
        if not found[0].startswith("src/"):
            continue
        if r["size"] == 1 and Path(found[0]).with_suffix("") != Path(target).with_suffix("") \
                and called_from(r["address"], lo, hi):
            # A bare-RET stub called from inside the range: VC8 drops calls to an
            # empty body it can see, so those callers were compiled without it
            # (the linker folded the stub into this unit's copy).
            plan.notes.append(f"left bare-ret stub {r['symbol']} in {found[0]}")
            continue
        by_source[found[0]].append(r)
    if not by_source:
        raise SystemExit("no implemented functions in range")
    paths = sorted(set(by_source) | ({target} if (ROOT / target).is_file() else set()))
    for path in paths:
        plan.sources[path] = parse(Source(path))
    moved_ids = set()
    for path, records in by_source.items():
        source = plan.sources[path]
        for r in records:
            matches = [i for i in source.items if i.function and r["symbol"] in i.mangled]
            if not matches:
                # Internal-linkage functions in extern "C" blocks: clang mangles them as C++.
                from mapped.unitmap import source_name
                name, _ = source_name(r["symbol"])
                matches = [i for i in source.items if i.function and i.static and name in i.names]
            if len(matches) != 1:
                plan.todo.append(f"{r['symbol']} (0x{r['address']:x}): definition not located in {path}")
                continue
            plan.moved.append((r["address"], matches[0]))
            moved_ids.add(id(matches[0]))
    plan.moved.sort(key=lambda m: m[0])
    stem = str(Path(target).with_suffix(""))
    for other in (stem + ".c", stem + ".cpp"):
        if other != target and (ROOT / other).is_file():
            left = [i for i in plan.sources[other].items if i.function and id(i) not in moved_ids] \
                if other in plan.sources else [True]
            if left:
                raise SystemExit(f"{other} keeps definitions outside the range ({', '.join(sorted(n for i in left if i is not True for n in i.names))}) and would share the object "
                                 f"name with {target}; move them first or pick another target name")
    if (ROOT / target).is_file():
        tsrc = plan.sources[target]
        plan.target_rest = [i for i in tsrc.items if i.function and id(i) not in moved_ids]
        inside = [i for _, i in plan.moved if i.source is tsrc]
        if inside:
            first, last = min(i.start for i in inside), max(i.end for i in inside)
            for item in tsrc.items:
                if item.function or not first <= item.start < last or item.kind in ("include",):
                    continue
                if item.kind == "undef":
                    # Function-scoped macros stay defined once the functions are reordered.
                    plan.copied.append(Copy(item, "", remove=True))
                elif item.definition:
                    plan.moved_data.append(item)
                else:
                    plan.copied.append(Copy(item, item.text, remove=True))
                moved_ids.add(id(item))
    # Dependency closure per source file.
    from tools.lib import load_symbols
    mapped = {r["symbol"] for r in load_symbols() if r["address"] is not None}
    take = set(moved_ids)
    for path, source in plan.sources.items():
        if path == target:
            continue
        moved_here = [i for _, i in plan.moved if i.source is source]
        if not moved_here:
            continue
        # Unmapped static helpers do not keep a file alive: the target gets its own copy.
        remaining_functions = [i for i in source.items if i.function and id(i) not in take
                               and not (i.static and not (i.mangled & mapped))]
        if not remaining_functions:
            # The whole file merges into the target.
            plan.deleted.append(path)
            for item in source.items:
                if id(item) in take or item.kind in ("include", "undef"):
                    continue
                if item.kind == "pragma":
                    plan.todo.append(f"{path}: check #pragma moved with the file: {item.text.strip()}")
                plan.moved_data.append(item)
                take.add(id(item))
            continue
        stay = [i for i in source.items if id(i) not in take]
        pending = list(moved_here)
        seen = set()
        while pending:
            refs = set()
            for item in pending:
                refs |= item.refs()
            pending = []
            for item in source.items:
                if id(item) in take or id(item) in seen or not (item.names & refs):
                    continue
                seen.add(id(item))
                used_by_rest = any(item.names & other.refs() for other in stay
                                   if other is not item and id(other) not in take)
                if item.function:
                    decl = prototype(item)
                    if "::" in strip_comments(decl).split("(")[0]:
                        continue  # a member function: its class declares it
                    if item.static and not (item.mangled & mapped):
                        # Unmapped static helper (header-static style): the unit gets its own copy.
                        plan.helpers.append(item)
                        pending.append(item)
                    elif item.static:
                        plan.todo.append(f"static {sorted(item.names)[0]} stays in {path} (outside the range) "
                                         "but moved code calls it")
                    else:
                        plan.copied.append(Copy(item, decl))
                elif item.definition:
                    if used_by_rest:
                        if item.static:
                            plan.todo.append(f"static {sorted(item.names)} in {path} is used by moved and "
                                             "remaining code; kept in the old file")
                        else:
                            if len(item.names) > 1:
                                plan.todo.append(f"{path}: write an extern declaration for {sorted(item.names)}")
                            else:
                                plan.copied.append(Copy(item, extern_declaration(item)))
                    else:
                        plan.moved_data.append(item)
                        take.add(id(item))
                        pending.append(item)
                elif item.kind in ("include", "pragma", "pp", "assert"):
                    continue
                else:
                    plan.copied.append(Copy(item, item.text, remove=not used_by_rest))
                    pending.append(item)
    return plan


class Copy:
    def __init__(self, item, text, remove=False):
        self.item, self.text, self.remove = item, text, remove


# ---------------------------------------------------------------- emitting

def rebase_include(line, path, target):
    """Rewrite a quoted include that names a file next to `path` as a src/-rooted path for `target`."""
    match = re.match(r'#\s*include\s+"([^"]+)"', line)
    if not match or Path(path).parent == Path(target).parent:
        return line
    local = ROOT / Path(path).parent / match.group(1)
    if not local.is_file():
        return line
    rooted = local.resolve().relative_to((ROOT / "src").resolve()).as_posix()
    return line.replace(f'"{match.group(1)}"', f'"{rooted}"', 1)


def wrap_c(item, target_cxx):
    """Does this item need an extern "C" block in the target?"""
    if not target_cxx:
        return False
    if not item.source.cxx:
        return item.kind in ("function", "variable") or (item.function or item.definition)
    return item.c_block


def render_items(entries, target_cxx):
    """entries: list of (text, needs_c). Group C-linkage runs into blocks."""
    out, block = [], []

    def flush():
        if block:
            out.append('extern "C" {\n' + "".join(block) + "}\n")
            block.clear()

    for text, needs_c in entries:
        if not text.endswith("\n"):
            text += "\n"
        if not target_cxx:
            text = re.sub(r'^(\s*)extern\s+"C"\s+(?!\{)', r"\1", text, flags=re.M)
        if needs_c and target_cxx:
            block.append(text)
        else:
            flush()
            out.append(text)
    flush()
    return "".join(out)


def apply_plan(plan, note=None, write=True):
    target = plan.target
    target_cxx = target.endswith(".cpp")
    for path, source in plan.sources.items():
        if source.cxx and not target_cxx and any(i.source is source and not i.c_block
                                                 for _, i in plan.moved):
            plan.todo.append(f"C++ definitions from {path} moved into C target {target}")
    # Order the moved definitions: data before the first function that uses it.
    # Declarations, types, macros and asserts open the unit in source order;
    # variable definitions go before the first function that uses them.
    # C tentative definitions (`static T x;` before `static T x = {...};`) are
    # redefinitions in C++ and unnecessary once the definition precedes its users.
    initialized = {name for item in plan.moved_data if item.kind == "variable"
                   and "=" in strip_comments(item.text) for name in item.names}
    tentative = [item for item in plan.moved_data if item.kind == "variable" and item.names & initialized
                 and "=" not in strip_comments(item.text) and "extern" not in strip_comments(item.text)]
    if tentative:
        plan.notes.append("dropped tentative definitions: " + ", ".join(sorted(n for i in tentative for n in i.names)))
    kept = [item for item in plan.moved_data if item not in tentative]
    preamble_items = [item for item in kept if not item.definition]
    data_left = [item for item in kept if item.definition]
    entries = []
    defined = set()
    forward = []
    for _, fn in plan.moved:
        refs = fn.refs()
        for item in list(data_left):
            if item.names & refs:
                entries.append((item.text, wrap_c(item, target_cxx)))
                defined |= item.names
                data_left.remove(item)
        entries.append(("\n" + fn.text if not fn.text.startswith("\n") else fn.text, wrap_c(fn, target_cxx)))
        defined |= fn.names
    # Forward declarations: a moved function used before its definition.
    order = [fn for _, fn in plan.moved]
    position = {}
    for i, fn in enumerate(order):
        for name in fn.names:
            position.setdefault(name, i)
    early_users = list(plan.moved_data) + [c.item for c in plan.copied]
    for i, fn in enumerate(order):
        later = {n for n, p in position.items() if p > i}
        need = fn.refs() & later
        for user in early_users:
            need |= user.refs() & set(position)
        for name in sorted(need):
            item = order[position[name]]
            decl = prototype(item)
            if "::" in strip_comments(decl):
                continue  # member functions are declared by their class
            if decl not in [d for d, _ in forward]:
                forward.append((decl, wrap_c(item, target_cxx)))
        early_users = []
    # The target's own remaining functions that now sit below code using them.
    if target in plan.sources and plan.target_rest:
        tsrc = plan.sources[target]
        first = min((i.start for _, i in plan.moved if i.source is tsrc), default=None)
        users = set()
        for _, fn in plan.moved:
            users |= fn.refs()
        for item in plan.target_rest:
            if (first is None or item.start > first) and item.names & users and item.definition:
                decl = prototype(item)
                if decl not in [d for d, _ in forward]:
                    forward.append((decl, item.c_block or (wrap_c(item, target_cxx) and not item.source.cxx)))
    # Member functions are declared by their class; redeclaring them is an error.
    forward = [(d, c) for d, c in forward if "::" not in strip_comments(d).split("(")[0]]
    # C code called functions without prototypes (implicit int declarations);
    # C++ needs them, so prototypes are made from the definitions elsewhere.
    if target_cxx:
        implicit = implicit_calls(plan, forward, copies_text=[c.text for c in plan.copied])
        for decl in implicit:
            forward.append((decl, True))
        if implicit:
            plan.notes.append(f"added {len(implicit)} prototypes for calls C compiled without one")
    leftover = [(item.text, wrap_c(item, target_cxx)) for item in data_left]
    # Static helpers: one copy per distinct body; equivalent helpers are renamed.
    helper_entries, kept = [], {}
    if target in plan.sources:
        for item in plan.sources[target].items:
            if item.function and item.static and item not in [fn for _, fn in plan.moved]:
                kept.setdefault(helper_key(item), sorted(item.names)[0])
    for item in plan.helpers:
        name = sorted(item.names)[0]
        key = helper_key(item)
        if key in kept:
            if kept[key] != name:
                plan.renames[name] = kept[key]
            continue
        kept[key] = name
        helper_entries.append((item.text, wrap_c(item, target_cxx)))
    if plan.renames:
        plan.notes.append("renamed equivalent helpers: " + ", ".join(f"{a} -> {b}" for a, b in plan.renames.items()))
    # Copied declarations, deduplicated.
    copies, seen = [], set()
    existing = ""
    if target in plan.sources:
        tsrc = plan.sources[target]
        gone = [(c.item.start, c.item.end) for c in plan.copied if c.remove and c.item.source is tsrc]
        gone += [(i.start, i.end) for _, i in plan.moved if i.source is tsrc]
        gone += [(i.start, i.end) for i in plan.moved_data if i.source is tsrc]
        existing = cut(tsrc.text, gone)
    order = {path: n for n, path in enumerate([target, *sorted(plan.sources)])}
    plan.copied.sort(key=lambda c: (order.get(c.item.source.path, 99), c.item.start))
    moved_names = set()
    for _, fn in plan.moved:
        moved_names |= fn.names
    existing_key = re.sub(r"\s+", " ", existing)
    type_texts = {}
    preamble = []

    type_slots = {}   # type name -> (list, index, fields)

    def admit(item, text, out):
        key = re.sub(r"\s+", " ", text.strip())
        if not key or key in seen or key in existing_key:
            return
        entry = (text, wrap_c(item, target_cxx) or (item.c_block and target_cxx))
        if item.kind == "type":
            body = re.sub(r"\s+", " ", strip_comments(text)).strip()
            if any(type_texts.get(name) == body for name in item.names):
                return
            clash = [name for name in item.names if name in type_texts]
            if clash:
                # Divergent copies of one struct: keep the one whose named fields
                # include the other's at the same offsets.
                where, index, fields = type_slots[clash[0]]
                mine = named_fields(item)
                if fields is not None and mine is not None and mine >= fields:
                    where[index] = entry
                    for name in item.names:
                        type_texts[name], type_slots[name] = body, (where, index, mine)
                    plan.notes.append(f"kept the more complete definition of {clash[0]}")
                elif fields is not None and mine is not None and fields >= mine:
                    plan.notes.append(f"kept the more complete definition of {clash[0]}")
                else:
                    plan.todo.append(f"type {clash[0]} has incompatible definitions in the merged files")
                    seen.add(key)
                    out.append(entry)
                return
            for name in item.names:
                type_texts[name] = body
                type_slots[name] = (out, len(out), named_fields(item))
        seen.add(key)
        out.append(entry)

    for item in preamble_items:
        admit(item, item.text, preamble)
    for copy in plan.copied:
        if copy.item.kind == "function" and not copy.item.definition and copy.item.names & moved_names:
            continue  # the definition is in the unit now; forward declarations are generated from it
        admit(copy.item, copy.text, copies)
    variants = collections.defaultdict(set)
    for copy in plan.copied:
        if copy.item.kind in ("function", "variable"):
            for name in copy.item.names:
                text = re.sub(r'^\s*extern\s+"\s*"\s*|^\s*extern\s+', "", strip_comments(copy.text))
                variants[name].add(re.sub(r"\s+", " ", text).strip())
    for name, texts in sorted(variants.items()):
        if len(texts) > 1:
            plan.todo.append(f"different declarations of {name} were copied; keep one: " + " | ".join(sorted(texts)))
    statics = collections.Counter()
    for _, fn in plan.moved:
        if fn.static:
            for name in fn.names:
                statics[name] += 1
    for name, count in statics.items():
        if count > 1:
            plan.todo.append(f"static {name} defined in several merged files; keep one")
    includes = []
    for path, source in plan.sources.items():
        for item in source.items:
            if item.kind != "include" or not (path == target or any(i.source is source for _, i in plan.moved)):
                continue
            line = rebase_include(item.text.strip(), path, target)
            if not target.endswith(".cpp") and re.match(r"#\s*include\s*<[^.>]+>", line):
                continue  # a C++ standard header such as <new> does not compile in a C target
            if line not in includes:
                includes.append(line)
    header = f"/* Retail unit 0x{plan.lo:06x}-0x{plan.hi:06x}" + (f" ({note})" if note else "") + \
        ": definitions in retail address order. */\n"
    section = (render_items(preamble, target_cxx) + render_items(copies, target_cxx) + ("\n" if copies else "")
               + render_items(helper_entries, target_cxx)
               + render_items(forward, target_cxx)
               + render_items(leftover, target_cxx)
               + render_items(entries, target_cxx))
    # __declspec(allocate("X")) needs the #pragma section("X") of its old file.
    pragmas = []
    for name in dict.fromkeys(re.findall(r'allocate\s*\(\s*"([^"]+)"', section)):
        if re.search(rf'#\s*pragma\s+section\s*\(\s*"{re.escape(name)}"', section):
            continue
        for source in plan.sources.values():
            found = [i.text for i in source.items if i.kind == "pragma" and f'"{name}"' in i.text]
            if found:
                pragmas.append(found[0].strip() + "\n")
                break
        else:
            plan.todo.append(f"no #pragma section found for allocate(\"{name}\")")
    if pragmas:
        section = "".join(pragmas) + "\n" + section
    # Remove moved/merged items from their sources.
    removals = collections.defaultdict(list)
    for _, fn in plan.moved:
        removals[fn.source.path].append(fn)
    for item in plan.moved_data:
        removals[item.source.path].append(item)
    for copy in plan.copied:
        if copy.remove:
            removals[copy.item.source.path].append(copy.item)
    for item in plan.helpers:
        stay = [i for i in item.source.items if i not in removals[item.source.path] and i is not item]
        if not any(item.names & other.refs() for other in stay):
            removals[item.source.path].append(item)
    new_texts = {}
    for path, source in plan.sources.items():
        if path in plan.deleted:
            continue
        drop = sorted(removals.get(path, []), key=lambda i: i.start)
        text = cut(source.text, [(i.start, i.end) for i in drop])
        if path == target:
            first = min((i.start for i in drop if i.function), default=None)
            insert_at = offset_after_cut(source.text, [(i.start, i.end) for i in drop], first) \
                if first is not None else len(text)
            text = text[:insert_at] + rename(section, plan.renames) + text[insert_at:]
        if path != target:
            text = declare_moved_calls(plan, source, drop, text)
        new_texts[path] = tidy(text)
    if target not in new_texts:
        body = "\n".join(includes or ['#include "nu2api/nucore/common.h"']) + "\n\n" + header + "\n" + rename(section, plan.renames)
        new_texts[target] = tidy(body)
    elif header.strip() not in new_texts[target]:
        text = new_texts[target]
        after = after_includes(text)
        new_texts[target] = text[:after] + "\n" + header + text[after:]
    for path in plan.deleted:
        other = [i.text.strip() for i in plan.sources[path].items if i.kind == "include"]
        for inc in other:
            if inc not in new_texts[target]:
                new_texts[target] = inc + "\n" + new_texts[target]
    if plan.target_rest:
        plan.notes.append(f"{target} keeps {len(plan.target_rest)} functions outside the unit range")
    if write:
        for path, text in new_texts.items():
            (ROOT / path).parent.mkdir(parents=True, exist_ok=True)
            (ROOT / path).write_text(text, encoding="latin-1")
        for path in plan.deleted:
            if path != target:
                (ROOT / path).unlink()
        rewrite_paths(plan.deleted, target, plan)
        format_files([p for p in new_texts])
    return new_texts


CALL = re.compile(r"\b([A-Za-z_]\w*)\s*\(")
DEFINITION_AT = r"^[A-Za-z_][^;{{}}()]*?\b{name}\s*\([^;{{}}]*\)\s*\{{"


def declare_moved_calls(plan, source, drop, text):
    """Prototype moved functions that code left in a source still calls.

    Without one, C would call the function implicitly (int return, f32 promoted
    to f64) and C++ would not compile.
    """
    saga = headers_text()
    stay = [i for i in source.items if i not in drop]
    refs = set()
    for item in stay:
        if item.function and item.definition:
            refs |= item.refs()
    declared = "\n".join(head_text(i) for i in stay)
    lines = []
    for _, fn in plan.moved:
        if "static" in head_text(fn).split():
            continue
        for name in sorted(fn.names & refs):
            pattern = re.compile(rf"\b{re.escape(name)}\s*\(")
            if pattern.search(saga) or pattern.search(declared):
                continue
            proto = re.sub(r"\s+", " ", strip_comments(prototype(fn)).strip())
            c_prefix = re.match(r"^extern\s+\"[C ]\"\s*", proto)
            proto = proto[c_prefix.end():] if c_prefix else proto
            linkage_c = source.cxx and (not fn.source.cxx or fn.c_block or bool(c_prefix))
            lines.append(('extern "C" ' if linkage_c else "") + proto + "\n")
    if not lines:
        return text
    lines = sorted(set(lines))
    plan.notes.append(f"declared {len(lines)} moved function(s) still called in {source.path}")
    at = after_includes(text)
    return text[:at] + "\n" + "".join(lines) + text[at:]


def after_includes(text):
    """The offset after a unit's last `#include` line (0 when it has none)."""
    found = list(re.finditer(r"^[ \t]*#[ \t]*include\b[^\n]*\n", text, re.M))
    return found[-1].end() if found else 0


def implicit_calls(plan, forward, copies_text):
    """Prototypes for functions moved C code calls with no declaration in view."""
    saga = headers_text()
    known = "\n".join(copies_text + [d for d, _ in forward])
    for source in plan.sources.values():
        known += "\n" + "\n".join(head_text(i) for i in source.items)
    defined = set()
    for _, fn in plan.moved:
        defined |= fn.names
    for item in plan.helpers:
        defined |= item.names
    names = set()
    for _, fn in plan.moved:
        if fn.source.cxx:
            continue
        body = strip_comments(fn.text)
        head = strip_comments(head_text(fn))
        names |= {m for m in CALL.findall(body[len(head):]) if not re.search(rf"\b{m}\b", head)}
    out = []
    keywords = {"if", "while", "for", "switch", "return", "sizeof", "defined"}
    for name in sorted(names - defined - keywords):
        pattern = re.compile(rf"\b{re.escape(name)}\s*\(")
        if pattern.search(saga) or pattern.search(known) or re.search(rf"#\s*define\s+{re.escape(name)}\b", saga):
            continue
        definition = re.compile(DEFINITION_AT.format(name=re.escape(name)), re.M)
        for path in sorted((ROOT / "src").rglob("*.c*")):
            text = path.read_text(encoding="latin-1")
            match = definition.search(text)
            if match:
                head = strip_comments(match.group(0))[:-1].strip()
                head = re.sub(r"^(static\s+|extern\s+\"[C ]\"\s*)", "", head)
                out.append(re.sub(r"\s+", " ", head) + ";\n")
                break
        else:
            plan.todo.append(f"{name} is called without a declaration in view (system header or missing prototype?)")
    return out


def named_fields(item):
    """{(field, byte offset)} of a struct item's non-padding fields, or None."""
    cursor = item.cursor
    if cursor is None:
        return None
    records = [cursor] if cursor.kind.name in ("STRUCT_DECL", "UNION_DECL", "CLASS_DECL") else \
        [c for c in cursor.get_children() if c.kind.name in ("STRUCT_DECL", "UNION_DECL", "CLASS_DECL")]
    if not records:
        return None
    record = records[0]
    fields = set()
    for child in record.get_children():
        if child.kind.name == "FIELD_DECL" and not child.spelling.startswith(("unknown", "pad", "field_")):
            offset = record.type.get_offset(child.spelling)
            fields.add((child.spelling, offset // 8 if offset >= 0 else None))
    return frozenset(fields)


def helper_key(item):
    """A helper's body with its own name blanked, whitespace-normalised."""
    text = strip_comments(item.text)
    for name in item.names:
        text = re.sub(rf"\b{re.escape(name)}\b", "@", text)
    text = re.sub(r"\b(static|__inline|inline|__forceinline)\b", "", text)
    return re.sub(r"\s+", " ", text).strip()


def rename(text, renames):
    for old, new in renames.items():
        text = re.sub(rf"\b{re.escape(old)}\b", new, text)
    return text


def cut(text, spans):
    out, cursor = [], 0
    for a, b in sorted(spans):
        if a < cursor:
            a = cursor
        out.append(text[cursor:a])
        cursor = max(cursor, b)
    out.append(text[cursor:])
    return "".join(out)


def offset_after_cut(text, spans, offset):
    removed = sum(min(b, offset) - a for a, b in sorted(spans) if a < offset)
    return offset - removed


def tidy(text):
    text = re.sub(r'extern "C" \{\s*\}\n?', "", text)
    text = re.sub(r"\n{3,}", "\n\n", text)
    return text.lstrip("\n")


def rewrite_paths(deleted, target, plan):
    if not deleted:
        return
    for pattern in PATH_FILES:
        for path in ROOT.glob(pattern):
            if path.name == "symbols.csv":
                continue
            text = path.read_text()
            new = text
            for old in deleted:
                new = new.replace(f'"{old}"', f'"{target}"')
                bare = old.removeprefix("src/")
                if bare in new and path.suffix == ".py":
                    plan.todo.append(f"{path.relative_to(ROOT)} mentions {bare}; check it")
            if new != text:
                path.write_text(new)
                plan.notes.append(f"rewrote paths in {path.relative_to(ROOT)}")


def format_files(paths):
    tool = "clang-format-18"
    try:
        subprocess.run([tool, "-i", *[str(ROOT / p) for p in paths]], check=True, cwd=ROOT)
    except (OSError, subprocess.CalledProcessError) as error:
        print(f"clang-format failed: {error}", file=sys.stderr)


def fix_config():
    """Re-key config unit fields to the unit that now defines the symbol."""
    from tools.lib import DefinitionIndex, compiled_objects
    objects = compiled_objects()
    index = DefinitionIndex(objects)
    changed = []
    for name in ("candidate-only.json", "code-groups.json", "data-members.json"):
        path = ROOT / "config" / name
        data = json.loads(path.read_text())
        rows = data.get("entries") or data.get("groups") or data.get("members") or []
        dirty = False
        for row in rows:
            key = "owner_unit" if "owner_unit" in row else "unit"
            symbol = row.get("symbol") or row.get("parent") or row.get("owner_symbol")
            unit = row.get(key)
            if not symbol or not unit or not unit.startswith("src/"):
                continue
            defined = [u for u, _ in index.definitions_for(symbol)]
            if unit in defined or not defined:
                continue
            fresh = [u for u in defined if u not in {r.get(key) for r in rows if (r.get("symbol") or
                     r.get("parent") or r.get("owner_symbol")) == symbol}]
            if len(fresh) == 1:
                row[key] = fresh[0]
                dirty = True
                changed.append(f"{name}: {symbol} {unit} -> {fresh[0]}")
        if name == "candidate-only.json":
            # Drop entries whose unit no longer defines the symbol (helper inlined
            # or removed); the matcher requires one real definition per entry.
            keep = []
            for row in rows:
                unit = row.get("unit", "")
                if unit.startswith("src/") and unit in objects and \
                        unit not in [u for u, _ in index.definitions_for(row["symbol"])]:
                    changed.append(f"{name}: dropped {row['symbol']} ({unit}): no longer defined")
                    dirty = True
                    continue
                keep.append(row)
            rows[:] = keep
        if dirty:
            indent = 1 if name == "candidate-only.json" else 2
            path.write_text(json.dumps(data, indent=indent, ensure_ascii=False) + "\n")
    print("\n".join(changed) or "config unit fields are current")


# ---------------------------------------------------------------- CLI

def parse_range(text):
    """START-END, or one address (the range then comes from the unit table)."""
    if "-" not in text:
        return int(text, 16), None
    lo, hi = text.split("-")
    return int(lo, 16), int(hi, 16)


def unit_for(address, units=ROOT / "config/units.csv"):
    """(start, end, unit, inner files) of the unit-table row containing address."""
    from mapped.unitmap import is_placeholder, read_csv
    for row in read_csv(units):
        start, end = int(row["start"], 16), int(row["end"], 16)
        if start <= address < end:
            if is_placeholder(row["unit"]):
                raise ValueError(f"0x{address:06x} is in an undetermined compiland ({row['unit']}); "
                                 "give START-END and a target")
            return start, end, row["unit"], row["inner_files"]
    raise ValueError(f"0x{address:06x} is in no row of {Path(units).name}")


def report(plan):
    print(f"unit 0x{plan.lo:06x}-0x{plan.hi:06x} -> {plan.target}")
    files = collections.Counter(fn.source.path for _, fn in plan.moved)
    for path, n in files.most_common():
        print(f"  {n:4} functions from {path}{' (merged, deleted)' if path in plan.deleted else ''}")
    print(f"  {len(plan.moved_data)} data/other items moved, {len(plan.copied)} declarations copied")
    for note in plan.notes:
        print("  note:", note)
    if plan.todo:
        print("TODO:")
        for line in plan.todo:
            print("  -", line)


VOID_CONVERSION = re.compile(r"([^\s(]+)\((\d+)\) : error C2440: '(?:=|initializing)' : "
                             r"cannot convert from 'void \*' to '([A-Za-z_][\w ]*\*)'")


def cast_void_conversions(log):
    """Insert the casts C++ needs for C's implicit void* conversions.

    log: MSVC output. Handles `x = expr;` and `T *x = expr;` on the reported
    line; returns the number of casts made.
    """
    edits = collections.defaultdict(list)
    for match in VOID_CONVERSION.finditer(log):
        path = Path(match.group(1).replace("\\", "/").removeprefix("Z:"))
        edits[path].append((int(match.group(2)), match.group(3).strip()))
    count = 0
    for path, items in edits.items():
        lines = path.read_text(encoding="latin-1").split("\n")
        for number, cast in items:
            line = lines[number - 1]
            if f"= ({cast})" in line:
                continue  # already cast on an earlier pass; the error is elsewhere on the line
            fixed = re.sub(r"(?<![=!<>])=\s*(?!=)", lambda m: f"= ({cast})", line, count=1)
            if fixed != line:
                lines[number - 1], count = fixed, count + 1
        path.write_text("\n".join(lines), encoding="latin-1")
    return count


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    for name in ("plan", "apply"):
        p = sub.add_parser(name)
        p.add_argument("range", type=parse_range, help="retail range START-END (hex, end exclusive)")
        p.add_argument("target", nargs="?",
                       help="target source path, e.g. src/legoapi/gizspinner.cpp (default: from config/units.csv)")
        p.add_argument("--note", help="text for the unit comment, e.g. the original file name")
        p.add_argument("--sources", action="store_true", help="only print the source files involved")
    sub.add_parser("fixconfig")
    sub.add_parser("casts", help="read MSVC output on stdin and add C++ casts for void* conversions")
    args = parser.parse_args(argv)
    if args.command == "casts":
        print(f"added {cast_void_conversions(sys.stdin.read())} casts")
        return 0
    if args.command == "fixconfig":
        fix_config()
        return 0
    lo, hi = args.range
    target = args.target
    if hi is None or target is None:
        try:
            start, end, unit, inner = unit_for(lo)
        except ValueError as error:
            parser.error(str(error))
        if hi is None:
            lo, hi = start, end
        target = target or unit
        if inner:
            print(f"note: {unit} is a unity compiland (includes {inner}); its code goes into one file")
    plan = build_plan(lo, hi, target)
    if args.sources:
        print(" ".join(sorted(plan.sources)))
        return 0
    apply_plan(plan, args.note, write=args.command == "apply")
    report(plan)
    return 0


if __name__ == "__main__":
    sys.exit(main())
