"""gdb side of c2trace.py: run inside `gdb -batch -x` around Wine and a scratch copy of the compiler.

c2trace.py starts it; it is not a command of its own. The scratch c2.dll has one byte changed: the
entry of dop2_GetInitialTuples (`push ecx`) is an int3, so the script stops once at the start of every
function's back end, emulates the push, and enables its breakpoints only while the wanted function
compiles. Each event is one JSON line in $C2TRACE_OUT; c2trace.py parses and prints them.

Environment: C2TRACE_OUT (output file), C2TRACE_FUNCTION (decorated name), C2TRACE_VIEW (registers,
slots or operands).

Addresses are those of c2.dll 14.00.50727.762 (image base 0x10b00000), the build that
config/toolchain.json pins; c2trace.py checks its hash before patching. The routine each one lies in
is named in the comment (public symbol names).
"""
import json
import os

import gdb

HOOK = 0x10C06670               # dop2_GetInitialTuples, entry (patched to int3)
ENTRY = 0x10D1239C              # _Entry: the function being compiled, its decorated name at +4

# registers
INSERT = 0x10B11970             # InsertInList, entry: eax = candidate put on the priority list
BLOCK = 0x10B11484              # Spillcosts+0x1064: edi = pressure, ebp = weight, [esp+0x1c] = block
COST = (0x10B1149B, 0x10B114CA)  # Spillcosts+0x107b, +0x10aa: eax = candidate, ecx = cost * pressure * weight
IDLE = 0x10B114E0               # Spillcosts+0x10c0: eax = candidate live without use, esi = pressure * weight
CHOOSE = 0x10B14E2A             # ChoosePhysReg+0x2ba: eax = candidate, ebx = the register chosen
WEIGHTS = 0x10D14F10            # _ChoosePhysReg_weights: preference weight per register
NOTES = {                       # address: (what happened, register holding the candidate or None for [esp+8])
    0x10B17220: ("memory", None),                                        # Spill, entry
    0x10B0D6A9: ("no register: allowed set restricted, retried", "esi"),  # SpillOrDefer+0x19
    0x10B0D6E5: ("no register: deferred", "esi"),                         # SpillOrDefer+0x55
    0x10B0D729: ("no register: split", "esi"),                            # SpillOrDefer+0x99
    0x10B0D730: ("no register: split into single-block pieces", "esi"),   # SpillOrDefer+0xa0
    0x10B11630: ("one definition, one use: substituted", "eax"),          # SpillObvious+0xd0
    0x10B0D3C5: ("no register allowed", "ebp"),                           # Color+0x485
}
SCRATCH = {                     # address: (how, register with the result, register with the temporary)
    0x10BDA8D4: ("hint", "eax", "ecx"),                 # RegAssign+0x114
    0x10BDAB4F: ("turn", "edi", "edx"),                 # RegAssign+0x38f
    0x10BDAC2B: ("scan", "edi", "ebp"),                 # RegAssign+0x46b
    0x10BDAC73: ("free of the destination", "esi", "eax"),  # RegAssign+0x4b3
    0x10BDAB06: ("spill farthest use", "ebp", "ecx"),   # RegAssign+0x346
    0x10BDABC3: ("special", "esi", "ecx"),              # RegAssign+0x403
}
# slots
COLOR_STACK = 0x10BEAEF0        # ColorStackElements, entry
STACK_ELEMENTS = 0x10D0FAB0     # _symStackElements: sorted element list, linked through +0x30
# operands
COMPARE = 0x10BB6490            # OptCmpHashVal, entry: ecx, edx = the two trees
PHASES = {
    0x10C06890: "initial optimisation",    # dop2_InitialOptsAndSetup
    0x10B49300: "after global optimisation",  # GlobalOptimize (its expression table renumbers values)
}

KIND_NAMES = {4: "local", 5: "parameter", 7: "global", 8: "static"}
INFIX = {0x2A5: "+", 0x2A7: "*"}  # float add and multiply; 0x291 is the conversion around a float operand
REGISTERS = {1: "eax", 2: "ecx", 3: "edx", 4: "ebx", 5: "esp", 6: "ebp", 7: "esi", 8: "edi"}
REGISTERS.update({31 + i: f"gf{i}" for i in range(8)})  # float pseudo registers


def read(address, size=4):
    return int.from_bytes(bytes(gdb.selected_inferior().read_memory(address, size)), "little")


def signed(value):
    return value - (1 << 32) if value >> 31 else value


def register(name):
    return int(gdb.parse_and_eval("$" + name)) & 0xFFFFFFFF


def string(address, limit=256):
    data, step = b"", 16
    while b"\0" not in data and len(data) < limit:
        try:
            data += bytes(gdb.selected_inferior().read_memory(address + len(data), step))
        except gdb.MemoryError:
            if step == 1:
                return None
            step = 1  # the string ends close to unmapped memory
    data = data.split(b"\0")[0]
    if data and all(32 <= c < 127 for c in data):
        return data.decode()
    return None


def function_name():
    try:
        return string(read(read(ENTRY) + 4))
    except gdb.MemoryError:
        return None


def symbol_name(symbol, depth=0):
    """The source-level name of a back-end symbol: its front-end symbol (+0) holds the name at +4. A
    member split off an aggregate has none; it points at the aggregate (+8) and holds its offset (+0x24)."""
    try:
        front = read(symbol)
        if front:
            return string(read(front + 4))
        parent = read(symbol + 8)
        if parent and depth < 4:
            name = symbol_name(parent, depth + 1)
            return f"{name}+{read(symbol + 0x24):#x}" if name else None
    except gdb.MemoryError:
        pass
    return None


def node(pointer, depth=0):
    """A tree node as text: symbols by name or kind#number, memory as [..], operators as opNNN(..)."""
    if not pointer or depth > 6:
        return "?"
    try:
        return node_text(pointer, depth)
    except gdb.MemoryError:  # a stale tree (the definition of a reused temporary)
        return "?"


def node_text(pointer, depth):
    kind, opcode = read(pointer + 8, 1), read(pointer + 4, 2)
    if kind in (1, 2, 3, 4):
        return leaf(read(pointer + 0x18))
    if kind in (5, 6):
        offset, base, index = signed(read(pointer + 0x28)), read(pointer + 0x2C), read(pointer + 0x30)
        text = node(base, depth + 1) if base else ""
        if index:
            text += " + " + node(index, depth + 1)
        if offset:
            text += f" {'-' if offset < 0 else '+'} {abs(offset):#x}" if text else f"{offset:#x}"
        return f"[{text}]"
    if kind in (7, 8):
        return str(signed(read(pointer + 0x18)))
    if kind == 9:               # an x87 extended value: 64-bit mantissa at +0x18, sign and exponent at +0x20
        mantissa, top = read(pointer + 0x18) | read(pointer + 0x1C) << 32, read(pointer + 0x20, 2)
        value = mantissa / (1 << 63) * 2.0 ** ((top & 0x7FFF) - 16383) if top & 0x7FFF else 0.0
        return repr(-value if top & 0x8000 else value)
    children, child = [], read(pointer + 0x28)
    while child and len(children) < 8:
        children.append(node(child, depth + 1))
        child = read(child)
    if opcode in INFIX and len(children) == 2:
        return f"({children[0]} {INFIX[opcode]} {children[1]})"
    if opcode == 0x291 and len(children) == 1:
        return f"cvt {children[0]}"
    return f"op{opcode:x}({', '.join(children)})"


def leaf(symbol):
    """A variable by its name (its number is in the symbol list), a temporary or table entry as tmp#N."""
    kind, number = read(symbol + 4, 1), read(symbol + 0x1C)
    name = symbol_name(symbol) if kind in (4, 5, 7, 8) else None
    if name:
        return name[1:] if name.startswith("_") and not name.startswith("__") else name
    return f"tmp#{number:x}" if kind == 3 else f"{KIND_NAMES.get(kind, f'k{kind}')}#{number:x}"


def symbol_info(symbol):
    kind = read(symbol + 4, 1)
    info = {"kind": kind, "id": read(symbol + 0x1C)}
    if kind == 13:              # a constant or address candidate: its tree hangs at +0x28
        tree = read(symbol + 0x28)
        if tree and read(tree + 8, 1) in (1, 2, 3, 4):
            info["value"] = "&" + (symbol_name(read(tree + 0x18)) or leaf(read(tree + 0x18)))
        else:
            info["value"] = node(tree)
    elif kind == 3:             # a compiler temporary: its defining tree, if it still has one
        definition = read(symbol + 0x14)
        if definition:
            info["value"] = node(definition)
    else:
        info["name"] = symbol_name(symbol)
    return info


def allowed(candidate):
    result, part = [], read(read(candidate + 0x20))
    while part:
        base, bits = read(part), read(part + 4) | read(part + 8) << 32
        result += [REGISTERS.get(base + i, f"r{base + i}") for i in range(64) if bits >> i & 1 and base + i < 40]
        part = read(part + 12)
    return result


def candidate_info(candidate):
    return {"num": read(candidate + 0x1C), "priority": signed(read(candidate + 0xC)),
            "tie": read(candidate + 0x44), "uses": read(candidate + 0x24),
            "benefit": signed(read(candidate + 0x40))}


def block_lines(block):
    """Source line numbers of the instructions of a basic block (1 = the function's first line)."""
    lines, instruction, end = [], read(block + 0x1C), read(block + 0x20)
    for _ in range(2000):
        if not instruction or instruction == end:
            break
        line = read(instruction + 0x14, 2)
        if line and line not in lines:
            lines.append(line)
        instruction = read(instruction)
    return lines


class Tracer:
    def __init__(self, out, wanted, view):
        self.out, self.wanted, self.view = out, wanted, view
        self.breakpoints, self.active = [], False

    def emit(self, **event):
        self.out.write(json.dumps(event) + "\n")

    def addresses(self):
        if self.view == "registers":
            return [INSERT, BLOCK, *COST, IDLE, CHOOSE, *NOTES, *SCRATCH]
        if self.view == "slots":
            return [COLOR_STACK]
        return [COMPARE, *PHASES]

    def hook(self):
        # Emulate the replaced `push ecx` of dop2_GetInitialTuples.
        gdb.execute("set $esp = $esp - 4")
        gdb.execute("set *(unsigned int *)$esp = $ecx")
        if not self.breakpoints:
            for address in self.addresses():
                self.breakpoints.append(gdb.Breakpoint(f"*{address:#x}", internal=True))
                self.breakpoints[-1].enabled = False
        name = function_name()
        active = name == self.wanted
        if active:
            self.emit(e="function", name=name)
        if active != self.active:
            for breakpoint in self.breakpoints:
                breakpoint.enabled = active
            self.active = active

    def stop(self, pc):
        if self.view == "registers":
            self.registers(pc)
        elif self.view == "slots":
            self.slots()
        else:
            self.operands(pc)

    def registers(self, pc):
        if pc == INSERT:
            candidate = register("eax")
            self.emit(e="insert", sym=symbol_info(read(candidate)), allowed=allowed(candidate),
                      **candidate_info(candidate))
        elif pc == BLOCK:
            block = read(register("esp") + 0x1C)
            self.emit(e="block", pressure=register("edi"), weight=register("ebp"), lines=block_lines(block))
        elif pc in COST:
            candidate = register("eax")
            self.emit(e="cost", num=read(candidate + 0x1C), cost=read(candidate + 0x18), value=register("ecx"))
        elif pc == IDLE:
            self.emit(e="idle", num=read(register("eax") + 0x1C), value=register("esi"))
        elif pc == CHOOSE:
            candidate, chosen = register("eax"), register("ebx")
            weights = {REGISTERS.get(i, f"r{i}"): signed(read(WEIGHTS + 4 * i)) for i in range(1, 24)}
            self.emit(e="choose", num=read(candidate + 0x1C), reg=REGISTERS.get(chosen, f"r{chosen}"),
                      prefs={name: weight for name, weight in weights.items() if weight})
        elif pc in NOTES:
            what, holder = NOTES[pc]
            candidate = register(holder) if holder else read(register("esp") + 8)
            self.emit(e="note", what=what, sym=symbol_info(read(candidate)), **candidate_info(candidate))
        elif pc in SCRATCH:
            how, result, holder = SCRATCH[pc]
            instruction = read(register("esp") + 0x2C)
            chosen = register(result)
            self.emit(e="scratch", id=read(register(holder) + 0x1C), op=read(instruction + 4),
                      line=read(instruction + 0x14, 2), how=how, reg=REGISTERS.get(chosen, f"r{chosen}"))

    def slots(self):
        elements, element = [], read(STACK_ELEMENTS)
        while element and len(elements) < 4000:
            elements.append({"kind": read(element + 4, 1), "id": read(element + 0x1C), "name": symbol_name(element),
                             "size": read(element + 0x20), "count": read(element + 0x38),
                             "address_taken": bool(read(element + 6, 1) & 4)})
            element = read(element + 0x30)
        self.emit(e="elements", list=elements)

    def operands(self, pc):
        if pc in PHASES:
            self.emit(e="phase", name=PHASES[pc])
            return
        left, right = register("ecx"), register("edx")
        symbols = []
        for tree in (left, right):
            collect(tree, symbols)
        self.emit(e="compare", a=node(left), b=node(right), ka=read(left + 0x10), kb=read(right + 0x10),
                  syms=symbols)


def collect(pointer, symbols, depth=0):
    """Add (kind, number, name) of every variable in a tree to `symbols`."""
    if not pointer or depth > 6:
        return
    kind = read(pointer + 8, 1)
    if kind in (1, 2, 3, 4):
        symbol = read(pointer + 0x18)
        sym_kind = read(symbol + 4, 1)
        entry = None
        if sym_kind in (4, 5, 7, 8):
            entry = [sym_kind, read(symbol + 0x1C), symbol_name(symbol)]
        elif sym_kind == 3 and read(symbol + 0x14) and depth < 3:
            entry = [3, read(symbol + 0x1C), node(read(symbol + 0x14), 3)]
        if entry and entry not in symbols:
            symbols.append(entry)
    elif kind in (5, 6):
        collect(read(pointer + 0x2C), symbols, depth + 1)
        collect(read(pointer + 0x30), symbols, depth + 1)
    elif kind > 12:
        child = read(pointer + 0x28)
        while child:
            collect(child, symbols, depth + 1)
            child = read(child)


def main():
    gdb.execute("set pagination off")
    gdb.execute("set confirm off")
    for signal in ("SIGUSR1", "SIGSEGV", "SIGILL", "SIGCHLD", "SIGPIPE"):
        gdb.execute(f"handle {signal} nostop noprint pass")
    with open(os.environ["C2TRACE_OUT"], "w") as out:
        tracer = Tracer(out, os.environ["C2TRACE_FUNCTION"], os.environ["C2TRACE_VIEW"])
        gdb.execute("run")
        while True:
            try:
                gdb.selected_frame()
            except gdb.error:
                break
            pc = register("pc")
            if pc == HOOK + 1:
                tracer.hook()
            elif tracer.active:
                try:
                    tracer.stop(pc)
                except gdb.MemoryError as error:
                    tracer.emit(e="error", pc=pc, text=str(error))
            try:
                gdb.execute("continue")
            except gdb.error:
                break
        tracer.emit(e="end")


main()
