#!/usr/bin/env python3
"""Run the matching compiler/linker or build x86 import libraries; Make owns dependencies."""
import argparse
import fcntl
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

if __package__:
    from .lib import ROOT, changed_files, changed_trees, load_json, runtime_libraries, toolchain_pin
    from .msvcwarn import sidecar as warning_record, write_sidecar
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from tools.lib import ROOT, changed_files, changed_trees, load_json, runtime_libraries, toolchain_pin
    from tools.msvcwarn import sidecar as warning_record, write_sidecar


def windows(path):
    return "Z:" + str(path.resolve()).replace("/", "\\")


def linker_output_path(flag):
    """Keep explicit symbol output beside the selected build artifact."""
    name, separator, value = flag.partition(":")
    if separator and name.upper() in ("/MAP", "/PDB"):
        if not re.match(r"^[A-Za-z]:[\\/]", value) and not value.startswith("\\\\"):
            return name + ":" + windows(Path(value))
    return flag


INCLUDE_NOTE = re.compile(r"^Note: including file: *(.+?)\s*$", re.MULTILINE)


def unix_path(name):
    """The worktree path a compiler-reported Windows path names (Z:\\... or relative to the worktree)."""
    name = name.replace("\\", "/")
    if re.match(r"^[A-Za-z]:/", name):
        name = name[2:]
    path = Path(os.path.normpath(name if name.startswith("/") else ROOT / name))
    if not path.exists():
        # The compiler opens files case-insensitively: find the file as it is spelled on disk.
        candidates = [Path("/")]
        for part in path.relative_to("/").parts:
            candidates = [entry for parent in candidates if parent.is_dir() for entry in parent.iterdir()
                          if entry.name.lower() == part.lower()]
        found = sorted(candidate for candidate in candidates if candidate.is_file())
        return found[0] if found else path
    return path


# Files an #include can find in the project: everything under these directories but the units.
INCLUDABLE = ("src", "lib/ogg-vorbis")


def update_name_stamps(directory):
    """One file per lower-case base name of an includable project file, holding the project files of that name,
    rewritten only when that list changes. An object depends on the stamps of the names it read (SDK headers
    too, whose stamps are empty until a project file takes the name): a new or removed header rebuilds only the
    objects that read a file of its name, where an #include may now find another file."""
    table = {}
    for top in INCLUDABLE:
        for path in (ROOT / top).rglob("*"):
            if path.is_file() and path.suffix not in {".c", ".cpp"}:
                table.setdefault(path.name.lower(), []).append(path.relative_to(ROOT).as_posix())
    directory.mkdir(parents=True, exist_ok=True)
    for name in set(table) | {stamp.name for stamp in directory.iterdir() if not stamp.name.endswith(".tmp")}:
        text = "".join(f"{path}\n" for path in sorted(table.get(name, [])))
        stamp = directory / name
        if not stamp.is_file() or stamp.read_text() != text:
            partial = stamp.with_name(f"{name}.{os.getpid()}.tmp")
            partial.write_text(text)
            os.replace(partial, stamp)


def write_depfile(depfile, output, log, stamps=None):
    """A make rule naming the project files (outside build/) the compilation read and, with `stamps` (the
    directory of update_name_stamps), the stamps of the base names of every file it read; each also as an
    empty rule so a deleted header rebuilds instead of failing. Returns the log without the include notes."""
    headers, read = set(), set()
    for name in INCLUDE_NOTE.findall(log):
        path = unix_path(name)
        read.add(path.name.lower())
        if path.is_relative_to(ROOT) and not path.is_relative_to(ROOT / "build"):
            headers.add(path.relative_to(ROOT).as_posix())
    if stamps is not None:
        for name in read:
            stamp = stamps / name
            if not stamp.exists():  # a name only the SDK has: no project file shadows it yet
                stamps.mkdir(parents=True, exist_ok=True)
                stamp.touch()
                os.utime(stamp, (0, 0))
            headers.add(Path(os.path.relpath(stamp, ROOT)).as_posix())
    target = Path(os.path.relpath(output, ROOT)).as_posix()
    names = sorted(headers)
    lines = [f"{target}: \\", *(f" {name} \\" for name in names), "", *(f"{name}:" for name in names)]
    depfile.parent.mkdir(parents=True, exist_ok=True)
    partial = depfile.with_name(depfile.name + ".tmp")
    partial.write_text("\n".join(lines) + "\n")
    os.replace(partial, depfile)
    return "".join(line for line in log.splitlines(keepends=True) if not INCLUDE_NOTE.match(line))


def unresolved_symbols(log):
    """Collect full linker names, excluding LNK2019's referring function."""
    names = re.findall(r"\bLNK(?:2001|2019)\b[^\r\n]*?unresolved external symbol ([^\r\n]+)", log)
    return sorted({name.split(" referenced in function ", 1)[0].strip() for name in names})


def environment(toolchain=None):
    """(compiler folder, wibo, environment): verify the toolchain and isolate the compiler and the linker from
    host options. wibo runs them; a program that needs more of Windows runs in Wine (wine_environment).

    `toolchain` names a secondary compiler from config/toolchain.json; None is the primary one.
    """
    pin, directory = toolchain_pin(ROOT, toolchain)
    compiler = directory / "bin"
    helpers = pin.get("pdb_helpers", {}).get("files", {})
    checksums = {**pin["files"], **{name: item["sha256"] for name, item in helpers.items()}}
    changed = changed_files(compiler, checksums)
    if changed:
        raise ValueError(f"Missing or changed compiler files: {', '.join(changed)}; run make setup")
    changed = changed_trees(compiler.parent, pin["trees"])
    if changed:
        raise ValueError(f"Missing or changed compiler headers/libraries: {', '.join(changed)}; "
                         "run make setup")
    programs = ROOT / "build/tools/bin"
    if changed_files(programs, {"wibo": load_json(ROOT / "config/tools.json")["wibo"]["sha256"]}):
        raise ValueError("Missing or changed wibo; run make setup")
    return compiler, str(programs / "wibo"), without_host_options(os.environ)


def without_host_options(environ):
    env = dict(environ)
    # Host-specific compiler options and SDK paths must not affect matching.
    for key in ("CL", "_CL_", "LINK", "_LINK_", "INCLUDE", "LIB", "LIBPATH"):
        env.pop(key, None)
    return env


def wine_environment():
    """(wine, environment) with the project's own Wine prefix, which is created on first use."""
    wine = shutil.which("wine")
    if wine is None:
        raise ValueError("Wine is required here; see docs/setup.md")
    prefix = ROOT / "build/tools/wine"
    prefix.mkdir(parents=True, exist_ok=True)
    env = dict(without_host_options(os.environ), WINEPREFIX=str(prefix), WINEDEBUG="-all",
               WINEDLLOVERRIDES="winemenubuilder.exe=d")
    with (prefix / ".lock").open("w") as lock:  # processes that start together must not all create it
        fcntl.flock(lock, fcntl.LOCK_EX)
        if not (prefix / ".ready").is_file():
            subprocess.run([wine, "wineboot", "-i"], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL, check=True, timeout=300)
            (prefix / ".ready").touch()
    return wine, env


def debug_linker():
    """(wine, environment) for a link that writes a PDB, or None without Wine. wibo crashes there: mspdb80.dll
    hands the PDB to the mspdbsrv.exe server, which wibo cannot reach."""
    return wine_environment() if shutil.which("wine") else None


def import_library_command(dlltool, source, output, decorated_exports=False):
    """Preserve decorated DLL exports only when the definition explicitly requires them."""
    flags = [] if decorated_exports else ["-k"]
    return [dlltool, "-m", "i386", *flags, "-d", str(source), "-l", str(output)]


def run_tool(command, env, timeout=180):
    """A PDB server can outlive link.exe and inherit stdout/stderr handles.

    Regular files let us wait for the tool itself without waiting for pipe EOF
    from its long-lived descendants. Preserve stdout-then-stderr diagnostics.
    """
    with tempfile.TemporaryFile(mode="w+", errors="replace") as stdout, \
            tempfile.TemporaryFile(mode="w+", errors="replace") as stderr:
        result = subprocess.run(command, cwd=ROOT, env=env, stdout=stdout, stderr=stderr,
                                timeout=timeout)
        stdout.seek(0)
        stderr.seek(0)
        return result, stdout.read() + stderr.read()


def without_debug(arguments):
    return [argument for argument in arguments if not argument.upper().startswith(("/DEBUG", "/PDB:", "/PDBALTPATH:"))]


def run_linker(command, env):
    """Keep long links below CreateProcessW's 32,767 UTF-16-unit limit."""
    native = subprocess.list2cmdline([windows(Path(command[1])), *command[2:]])
    if len(native.encode("utf-16-le")) // 2 + 1 <= 32767:
        return run_tool(command, env)
    if any(any(char in argument for char in "\r\n\0") for argument in command[2:]):
        raise ValueError("Linker response-file arguments cannot contain CR, LF, or NUL")
    # Only the linker supports this transport here. Keep every transformed flag
    # and object in its original position; MSVC uses Windows argument quoting.
    with tempfile.TemporaryDirectory(prefix="link-", dir=ROOT / "build") as temp:
        response = Path(temp) / "arguments.rsp"
        response.write_text(subprocess.list2cmdline(command[2:]) + "\n", encoding="utf-16")
        return run_tool([*command[:2], "@" + windows(response)], env)

def main():
    parser = argparse.ArgumentParser(description=__doc__, epilog=(
        "Compile: cc.py SOURCE OUTPUT [FLAGS...]. "
        "Link: cc.py --link OUTPUT OBJECT... -- [FLAGS...]. "
        "Static library: cc.py --library OUTPUT OBJECT... "
        "Resources: cc.py --resources OUTPUT.res SOURCE.rc [FLAGS...]. "
        "Import library: cc.py --implib OUTPUT DEFINITION.def."))
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--link", action="store_true", help="Link compiled objects into an executable")
    parser.add_argument("--allow-unresolved", action="store_true",
                        help="With --link: link while functions are still unported (/FORCE:UNRESOLVED); "
                             "unresolved symbols are reported, not fatal")
    parser.add_argument("--optional-pdb", action="store_true",
                        help="Link without /DEBUG and /PDB when this Wine cannot write a PDB (LNK1101)")
    mode.add_argument("--library", action="store_true", help="Collect compiled objects in a static library")
    mode.add_argument("--resources", action="store_true", help="Compile a resource script")
    mode.add_argument("--implib", action="store_true", help="Build an import library from a module definition")
    parser.add_argument("--decorated-exports", action="store_true",
                        help="With --implib: preserve the DLL export decorations in the .def")
    parser.add_argument("--depfile", type=Path,
                        help="When compiling: write a make rule of the headers the unit read here (/showIncludes)")
    parser.add_argument("--name-stamps", type=Path, metavar="DIRECTORY",
                        help="With --depfile: also depend on the stamps of the names read (update_name_stamps); "
                             "alone: bring the stamps up to date")
    parser.add_argument("--toolchain", metavar="NAME",
                        help="Compile with this secondary compiler from config/toolchain.json (default: the primary)")
    parser.add_argument("first", type=Path, nargs="?", help="Source when compiling; output for the other modes")
    parser.add_argument("arguments", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    compiling = not (args.link or args.library or args.resources or args.implib)
    if args.name_stamps and args.first is None:
        update_name_stamps(args.name_stamps.resolve())
        return 0
    if args.first is None:
        parser.error("the source (or output) is required")
    if args.decorated_exports and not args.implib:
        parser.error("--decorated-exports requires --implib")
    if args.depfile and not compiling:
        parser.error("--depfile applies to compilation")
    if args.toolchain and not compiling:
        parser.error("--toolchain selects a compiler; linking always uses the primary toolchain")
    if args.implib:
        output = args.first.resolve()
        if len(args.arguments) != 1:
            parser.error("Import library generation requires exactly one .def input")
        source = Path(args.arguments[0]).resolve()
        if source.suffix.lower() != ".def" or output.suffix.lower() != ".lib":
            parser.error("Import library generation requires a .def input and .lib output")
    elif args.resources:
        output = args.first.resolve()
        if not args.arguments or output.suffix.lower() != ".res" or not args.arguments[0].lower().endswith(".rc"):
            parser.error("Resource compilation requires an .rc input and a .res output")
        source, flags = Path(args.arguments[0]).resolve(), args.arguments[1:]
    elif args.library:
        output = args.first.resolve()
        objects = [Path(name).resolve() for name in args.arguments]
        if not objects or output.suffix.lower() != ".lib":
            parser.error("Static library generation requires compiled objects and a .lib output")
    elif args.link:
        output = args.first.resolve()
        split = args.arguments.index("--") if "--" in args.arguments else len(args.arguments)
        objects = [Path(name).resolve() for name in args.arguments[:split]]
        flags = args.arguments[split + 1:]
        if not objects:
            parser.error("Linking requires at least one compiled object")
    else:
        if not args.arguments:
            parser.error("Compilation requires an output object path")
        source = args.first.resolve()
        output = Path(args.arguments[0]).resolve()
        flags = args.arguments[1:]
    # Reject aliases before failure cleanup; deleting output must never delete an input.
    for path in objects if args.link or args.library else [source]:
        if path == output or (path.exists() and output.exists() and path.samefile(output)):
            raise ValueError(f"Output aliases an input file; refusing to overwrite it: {output}")
    success = False
    try:
        if args.implib:
            if not source.is_file():
                raise ValueError(f"Module definition not found: {source}")
            dlltool = (shutil.which(os.environ["LLVM_DLLTOOL"]) if "LLVM_DLLTOOL" in os.environ
                       else shutil.which("llvm-dlltool-18") or shutil.which("llvm-dlltool"))
            if dlltool is None:
                raise ValueError("llvm-dlltool is required; see the prerequisites in CONTRIBUTING.md")
            command = import_library_command(dlltool, source, output, args.decorated_exports)
            env = dict(os.environ)
        else:
            compiler, runner, env = environment(args.toolchain)
        if args.resources:
            runner, env = wine_environment()  # wibo 1.3.0 has no CharNextW, which rc.exe calls
        if args.link or args.library:
            for path in objects:
                if not path.is_file() or path.suffix.lower() not in ((".obj", ".res") if args.link else (".obj",)):
                    raise ValueError(f"Link input must be a compiled .obj file: {path}")
        if args.library:
            command = [runner, str(compiler / "link.exe"), "/lib", "/nologo", "/out:" + windows(output),
                       *(windows(path) for path in objects)]
        elif args.link:
            if any(flag.upper().startswith(("/FORCE", "-FORCE")) for flag in flags):
                raise ValueError("Forced linking is unsupported; resolve all symbols normally")
            if args.allow_unresolved:
                flags = [*flags, "/FORCE:UNRESOLVED"]
            flags = [windows(Path(flag)) if flag.lower().endswith(".lib") and Path(flag).is_file()
                     else flag for flag in flags]
            flags = [linker_output_path(flag) for flag in flags]
            if any(flag.upper() == "/DEBUG" for flag in flags):
                if linker := debug_linker():
                    runner, env = linker
                else:
                    print("Wine is not installed: linking without a PDB", flush=True)
                    flags = without_debug(flags)
            # The pinned runtime update's libcmt.lib/libcpmt.lib come before the package's copies.
            runtime = runtime_libraries(ROOT)
            command = [runner, str(compiler / "link.exe"), *flags,
                       *(["/LIBPATH:" + windows(runtime)] if runtime else []),
                       "/LIBPATH:" + windows(compiler.parent / "lib"),
                       "/LIBPATH:" + windows(compiler.parent / "PlatformSDK/Lib"),
                       "/OUT:" + windows(output), *(windows(path) for path in objects)]
        elif not args.implib:
            if not source.is_file():
                raise ValueError(f"Source not found: {source}")
            if source == ROOT / "src/debug/log.c":
                from tools.debug_identity import build_identity
                flags = [*flags, '/DSAGA_BUILD_ID="' + build_identity(ROOT) + '"']
            command = [runner, str(compiler / "rc.exe"), *flags, "/fo" + windows(output), windows(source)] if args.resources \
                else [runner, str(compiler / "cl.exe"), *flags, *(["/showIncludes"] if args.depfile else []),
                       "/Fo" + windows(output), windows(source)]
        output.parent.mkdir(parents=True, exist_ok=True)
        output.unlink(missing_ok=True)
        if args.depfile:
            args.depfile.unlink(missing_ok=True)
        result, log = (run_linker if args.link or args.library else run_tool)(command, env)
        if args.depfile and not result.returncode:
            log = write_depfile(args.depfile.resolve(), output, log,
                                args.name_stamps.resolve() if args.name_stamps else None)
        if args.link and args.optional_pdb and re.search(r"\bLNK1101\b", log):
            # Symbols are a convenience for the Matching executable; the code does not depend on them.
            print("warning: this installation cannot write a PDB (LNK1101); linking without /DEBUG", flush=True)
            command = without_debug(command)
            output.unlink(missing_ok=True)
            result, log = run_linker(command, env)
        if args.link:
            # The static CRT libraries name libcmt.pdb/libcpmt.pdb, which the toolchain download does not ship;
            # VC8's linker cannot /ignore LNK4099, so drop those lines (one per CRT object, no effect on the image).
            log = re.sub(r"[^\n]*\bLNK4099: PDB 'libc[mp]*t\.pdb' was not found[^\n]*\n?", "", log)
        print(log, end="", flush=True)
        # Ignored options and forced unresolved links can otherwise exit successfully.
        if args.link and args.allow_unresolved:
            # Unported callees are expected here; report how many and keep option checks strict.
            unresolved = unresolved_symbols(log)
            print(f"Linked with {len(unresolved)} unresolved symbols (make link-strict requires none)", flush=True)
            log = re.sub(r"[^\n]*\b(?:LNK2001|LNK2019|LNK4088)\b[^\n]*", "", log)
        rejected = re.search(r"\b(?:D900[12]|LNK4044|LNK2001|LNK2019|LNK1120|LNK4088)\b", log)
        if result.returncode or rejected or not output.is_file():
            action = ("Import library generation" if args.implib else "Static library generation" if args.library
                      else "Linking" if args.link else "Compilation")
            raise RuntimeError(f"{action} failed (or MSVC ignored an option)")
        if compiling:
            # The warning budget (tools/msvcwarn.py, make check-warnings) reads these records.
            write_sidecar(output, log)
        success = True
    finally:
        if not success:
            output.unlink(missing_ok=True)
            if compiling:
                warning_record(output).unlink(missing_ok=True)
                if args.depfile:
                    args.depfile.unlink(missing_ok=True)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        print(f"error: {error}", file=sys.stderr)
        sys.exit(1)
