"""Shared project configuration, symbol inventory and file verification helpers."""
import hashlib
import json
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.append(str(ROOT / "tools/decomp-tools"))
from compare.archive import archive_members  # noqa: E402
from compare.binary import COFF, PE, ObjectAnalysis, validate_code_group_descriptor  # noqa: E402
from compare.coverage import number  # noqa: E402,F401
from mapped import symbols  # noqa: E402
from mapped.symbols import (DefinitionIndex, bindings_for, definitions_for, map_errors, mapping_progress,  # noqa: E402,F401
                            source_name)
from vc8 import setup  # noqa: E402

sys.path.insert(0, str(ROOT / "tools"))  # first: the settings of this checkout
import settings  # noqa: E402

TOOLCHAIN = "tools/decomp-tools/vc8/toolchain.json"
# Clang's builtin headers (stdint.h etc.) for libclang parses of the Android sources.
CLANG_INCLUDE = str(next((p for pattern in ("/usr/lib/llvm-18/lib/clang/18/include", "/usr/lib/clang/*/include",
                                            "/usr/lib/llvm-*/lib/clang/*/include")
                          for p in sorted(Path("/").glob(pattern.lstrip("/")), reverse=True)),
                         "/usr/lib/llvm-18/lib/clang/18/include"))


def load_json(path):
    return json.loads(Path(path).read_text())


def toolchain_pins(root):
    """{part: its pinned files}, of the toolchain that `make setup` installs in build/tools."""
    return load_json(Path(root) / TOOLCHAIN)


RUNTIME_DIRECTORY = "build/tools/msvc8-runtime/lib"


def runtime_pin(root):
    """The pinned static runtime update (msvc8-runtime of the toolchain) and its library directory.

    The retail executable links a later security update's libcmt.lib/libcpmt.lib than the
    compiler package ships; these replace the package's copies for linking and identification.
    Returns (None, None) when no update is pinned.
    """
    pin = toolchain_pins(root).get("msvc8-runtime") if (Path(root) / TOOLCHAIN).is_file() else None
    return (pin, Path(root) / RUNTIME_DIRECTORY) if pin else (None, None)


def runtime_libraries(root):
    """The verified runtime update library directory, or None when no update is pinned."""
    pin, directory = runtime_pin(root)
    if pin is None:
        return None
    if not directory.is_dir():
        # Not installed yet: fall back to the compiler package's libraries, which link the
        # same way but leave the update's runtime functions different from retail.
        if str(directory) not in _WARNED:
            _WARNED.add(str(directory))
            print(f"warning: pinned runtime update is not installed ({RUNTIME_DIRECTORY}); "
                  "using the compiler package's libcmt/libcpmt. Run make setup.", file=sys.stderr)
        return None
    changed = [Path(name).name for name, item in pin["files"].items()
               if not (directory.parent / name).is_file()
               or cached_sha256(directory.parent / name) != item["sha256"]]
    if changed:
        raise ValueError(f"Missing or changed runtime libraries: {', '.join(changed)}; run make setup")
    return directory


def digest(data):
    return hashlib.sha256(data).hexdigest()


def sha256(path):
    with Path(path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


_DIGESTS = {}
_WARNED = set()


def cached_sha256(path):
    """SHA-256 of a file, recomputed only when its size or modification time changes."""
    status = Path(path).stat()
    key = (str(Path(path).resolve()), status.st_size, status.st_mtime_ns)
    if key not in _DIGESTS:
        _DIGESTS[key] = sha256(path)
    return _DIGESTS[key]


def project():
    return load_json(ROOT / "config/project.json")


def retail(target):
    path = ROOT / target["exe"]
    if not path.is_file():
        raise ValueError(f"Place your own retail executable at {path}; see docs/setup.md")
    pe = PE(path)
    if digest(pe.data) != target["sha256"]:
        raise ValueError("Retail executable SHA-256 differs from the configured target")
    sections = [s for s in pe.sections if s["name"] == ".text"]
    if (pe.image_base != number(target["image_base"])
            or pe.image_size != number(target["image_size"]) or len(sections) != 1
            or pe.image_base + sections[0]["virtual_address"] != number(target["text_va"])
            or sections[0]["virtual_size"] != number(target["text_size"])):
        raise ValueError("Retail image or .text extent differs from the configured boundaries")
    return pe


def dependency_files(root=None):
    """The files of the libraries that are compiled with the game (LIBRARIES in tools/settings.py), fetched or not."""
    root = ROOT if root is None else Path(root)
    if not (root / TOOLCHAIN).is_file():
        return []
    parts = [(name, toolchain_pins(root)[name]) for name in settings.LIBRARIES]
    return [root / "src/lib" / part.get("folder", name) / file for name, part in parts if part.get("source") for file in part["files"]]


def dependency_units():
    """Those of them that are compiled on their own, fetched if they are not there: libvorbis' lsp.c includes its lookup.c."""
    units = [path for path in dependency_files() if path.suffix == ".c"]
    if units:
        setup.sources(ROOT / "src/lib", *settings.LIBRARIES)
    texts = "".join(path.read_text(encoding="latin-1") for path in units)
    return [path for path in units if f'#include "{path.name}"' not in texts]


def own_files(root, *suffixes):
    """The files of src/ without the fetched libraries in src/lib/."""
    source = Path(root) / "src"
    return [path for path in sorted(source.rglob("*"))
            if path.suffix in suffixes and path.relative_to(source).parts[0] != "lib" and path.is_file()]


def compiled_objects():
    """Read outputs for current sources only, ignoring stale objects."""
    sources = sorted([*own_files(ROOT, ".c", ".cpp"), *dependency_units()])
    objects = {}
    for source in sources:
        unit = source.relative_to(ROOT).as_posix()
        if unit in {"src/debug/log.c", "src/debug/skin_trace.cpp", "src/debug/skin_trace_windows.cpp",
                   "src/debug/crash_diagnostics.cpp",
                   "src/debug/stream_capture.c", "src/debug/log_copier.c", "src/debug/sound_monitor.c"}:
            continue
        path = object_path(unit)
        if not path.is_file():
            raise ValueError(f"Missing {path.relative_to(ROOT)}; run make build")
        objects[unit] = localize_unit_statics(COFF(path), unit)
    return objects


_UNIT_STATICS = {}


def unit_statics():
    """mapped/symbols.py unit_statics of config/symbols.csv, read again when the file changes."""
    config = ROOT / "config/project.json"
    path = ROOT / load_json(config).get("symbols", "") if config.is_file() else None
    if path is None or not path.is_file():
        return {}
    stamp = path.stat().st_mtime_ns
    if _UNIT_STATICS.get("stamp") != stamp:
        _UNIT_STATICS.update(stamp=stamp, names=symbols.unit_statics(symbols.load(path, units=True)))
    return _UNIT_STATICS["names"]


def localize_unit_statics(obj, unit):
    """Qualify the file-local symbols of one compiled unit that config/symbols.csv names per unit."""
    return symbols.localize(obj, unit, unit_statics())


def load_symbols(path=None):
    return symbols.load(path or ROOT / project()["symbols"], units=True)


def library_entries():
    """The archive members that the `unit` column of config/symbols.csv names (`libcmt.lib:freea.obj`)."""
    return symbols.library_entries(load_symbols(), archive_path)


DXSDK_LIBRARIES = ROOT / "build/tools/dxsdk/Lib/x86"


def archive_path(archive):
    """Pinned archive file: `dxsdk/NAME` is a DirectX SDK library, `platformsdk/NAME` a Windows SDK one of the
    compiler package, anything else a VC8 one.

    A library the pinned runtime update provides is taken from it, verified, instead
    of the compiler package's copy.
    """
    pin, runtime = runtime_pin(ROOT)
    if archive.startswith("dxsdk/"):
        path = DXSDK_LIBRARIES / archive.removeprefix("dxsdk/")
    elif archive.startswith("platformsdk/"):
        path = ROOT / "build/tools/msvc8/PlatformSDK/Lib" / archive.removeprefix("platformsdk/")
    elif pin and "lib/" + archive in pin["files"] and runtime_libraries(ROOT) is not None:
        path = runtime / archive
    else:
        path = ROOT / "build/tools/msvc8/lib" / archive
    if not path.is_file():
        raise ValueError(f"Missing pinned library {archive}; run make setup")
    return path


def library_member_path(archive, index, body=None):
    """Extract one pinned archive member under build/lib/ (once) and return its path.

    The extracted members are stamped with their archive's SHA-256, so a changed pin
    (such as the runtime update replacing the compiler package's libcmt.lib) re-extracts them.
    """
    path = ROOT / "build/lib" / archive / f"{index:05d}.obj"
    if body is not None:
        if not path.is_file() or path.read_bytes() != body:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(body)
        return path
    source = archive_path(archive)
    stamp = path.parent / ".archive-sha256"
    expected = cached_sha256(source)
    if not path.is_file() or not stamp.is_file() or stamp.read_text().strip() != expected:
        for member_index, _, member in archive_members(source):
            library_member_path(archive, member_index, member)
        stamp.write_text(expected + "\n")
    return path


def object_path(unit):
    return ROOT / "build/obj" / Path(unit).relative_to("src").with_suffix(".obj")


def load_code_groups(config=None):
    """An optional reviewed descriptor is a real fingerprinted project input."""
    config = project() if config is None else config
    path = config.get("code_groups")
    if path is None:
        return []
    if not isinstance(path, str) or not path:
        raise ValueError("Complete code group configuration requires a descriptor path string")
    payload = load_json(ROOT / path)
    if (not isinstance(payload, dict) or set(payload) != {"version", "groups"}
            or type(payload["version"]) is not int or payload["version"] != 1
            or not isinstance(payload["groups"], list)):
        raise ValueError("Unsupported complete code group descriptor")
    for group in payload["groups"]:
        validate_code_group_descriptor(group)
    return payload["groups"]


def prepare_code_group_objects(objects, groups, records):
    """Bind explicit groups to one fixed owner/map analysis, never a global cache."""
    # Group authorization belongs to this explicit owner/descriptor/map call.
    # Never inherit it from an analysis snapshot prepared for another call.
    groups = list(groups)
    for group in groups:
        validate_code_group_descriptor(group)
    configured_units = {group["unit"] for group in groups}
    for unit, obj in objects.items():
        if isinstance(obj, ObjectAnalysis) and obj._groups and unit not in configured_units:
            raise ValueError("Group-enabled analysis requires an explicit current source-owner descriptor")
    if not groups:
        return objects
    rows = {}
    for row in records:
        rows.setdefault(row["symbol"], []).append(row)
    by_unit, parents, members = {}, set(), set()
    for group in groups:
        validate_code_group_descriptor(group)
        unit, parent = group["unit"], group["parent"]
        if unit not in objects or (unit, parent) in parents:
            raise ValueError("Code group has an absent or duplicate source owner")
        parents.add((unit, parent))
        candidates = rows.get(parent, [])
        if (len(candidates) != 1 or candidates[0]["address"] != number(group["address"])
                or candidates[0]["size"] != number(group["size"])):
            raise ValueError("Code group parent requires its full unambiguous original map extent")
        for member in group["components"]:
            key = unit, member["symbol"]
            candidates = rows.get(member["symbol"], [])
            if (key in members or len(candidates) != 1 or candidates[0]["size"] is not None
                    or candidates[0]["ctype"]
                    or candidates[0]["address"] != number(member["address"])):
                raise ValueError("Internal EH point requires one genuine blank-extent mapping")
            members.add(key)
        by_unit.setdefault(unit, []).append(group)
    return {unit: ObjectAnalysis(obj, by_unit[unit], unit) if unit in by_unit else obj
            for unit, obj in objects.items()}


def clang_jobs(requested=None):
    """Worker count for tools that load libclang translation units (scans, clang-tidy). Each worker holds
    a parse of the module headers (about 1 GB), so the default is 4 whatever the core count; SAGA_CLANG_JOBS or an
    explicit --jobs overrides it."""
    if requested:
        return requested
    return int(os.environ.get("SAGA_CLANG_JOBS", "4"))


if __name__ == "__main__":  # for the Makefile
    print(*(path.relative_to(ROOT).as_posix() for path in dependency_units()))
