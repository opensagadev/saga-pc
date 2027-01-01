"""What the tools have to know about this game. After another COMPILER or library, run `make setup`.
"""

# the short name of the project; also what `// TODO NAME 0x...` comments start with
NAME = "SAGA"

# the game's full name
TITLE = "LEGO Star Wars: The Complete Saga"

# the file name of the original in res/orig/
EXE = "LEGOStarWarsSaga.exe"

# owner/name on GitHub, or empty
REPOSITORY = "opensagadev/saga-pc"

# what built the original: a name in tools/decomp-tools/vc8/compilers.py
COMPILER = "vc8-sp1"

# files and folders of src/ that another compiler built, a part in tools/decomp-tools/vc8/toolchain.json. The game links a libvorbis
# that the first release of Visual C++ 2005 built, without /GS but for vorbisfile.c. libogg was built with SP1
COMPILERS = {"lib/libvorbis": "msvc8-rtm"}

# what it was built with: names in tools/decomp-tools/vc8/toolchain.json. The ones we compile go into src/lib/
LIBRARIES = ["libogg-1.1.3", "libvorbis-1.2.0", "dxsdk-aug2007", "msvc8-runtime", "objdiff"]

# the address ranges of the game's own code. What lies outside is not counted
CODE = [(0x00401000, 0x0075078e)]

# addresses of library functions in CODE that have no name in config/functions.tsv
LIBRARY_FUNCTIONS = ()

# the exe's incremental-link jmp thunks: the first address, and the one behind the last. Both 0: it has none
THUNKS = (0x00000000, 0x00000000)

# where the data starts: past the end of .text
DATA = 0x00751000

# the folder the original was built in, as its __FILE__ strings start
BUILT_AT = "d:\\projects\\game_saga\\"

# /MT or /MD: how the original was linked with the C runtime
CRT = "/MT"

# its compiler flags; /Z7 tells how long each variable is
CFLAGS = ["/nologo", "/c", "/O2", "/Gy", "/GS", CRT, "/Z7"]

# files and folders of src/ that need other flags, proven by matching: {"lib/libvorbis/lib": {"/GS": "/GS-"}} replaces
# one, "" drops it, and {"/O2": "/O2 /Op"} adds one.
# The shader units were compiled with a precompiled header: its functions stand in the middle of each unit's code, behind the
# functions that wait for nothing (docs/codebase/units.md, "Function order in a unit")
EXCEPTIONS = {"lib/libvorbis/lib": {"/GS": "/GS-"},
              "lib/libvorbis/lib/vorbisfile.c": {"/GS-": "/GS"},
              **{f"nu2api/{unit}.cpp": {"/O2": "/O2 /Ycnu2api/nu3d/shaderpch.h"}
                 for unit in ("HLSLShaderBuilder", "ShaderManagerHLSL", "nushadermanager_gen", "shader_compiler",
                              "shader_dictionary", "shader_parser")}}

# windows, or console for a program that starts at main
SUBSYSTEM = "windows"

# functions of the C runtime that the compiler calls on its own
HELPERS = {}

# .def files for DLLs that the toolchain has no import library for
IMPORTS = ["tools/imports/binkw32.def"]

# how it is linked: tools/decomp-tools/annotated/link.py. Visual Studio's list of system libraries comes first, then the game's own
# static libraries (tools/decomp.py). Nothing asks for the first two of those until the others are in, so the linker takes them on
# its second round. The original's library code, GUID tables and import tables stand in this order
LINK = {
    "complete": True,
    "libraries": ["kernel32", "user32", "gdi32", "advapi32", "shell32", "ole32", "oleaut32", "uuid",
                  "stackallocator", "shader", "nucore", "cutscene", "gameapi", "socksys", "nuobject", "legoapi", "numath", "nu3d",
                  "gamelibnet", "edtools", "apiobject", "nufmv", "support", "gamelibutil", "gamelibobject", "gameliball", "nusound",
                  "vorbis", "editor", "nuwin32",
                  "libcpmt", "libcmt", "d3dx9", "d3d9", "dxguid", "DxErr9", "winmm", "dsound", "dinput8", "binkw32", "XInput"],
    # the debug record names the PDB as the original's does; a debugger also looks for that file name beside the program
    "flags": ["/DEBUG", "/PDBALTPATH:d:\\Projects\\GAME_SAGA\\saga\\PC_Release\\LEGOStarWarsSaga.pdb"],
    "resources": "src/resources/saga.rc",
}

# `make Debug`: the same code with diagnostics (docs/build-kinds.md). Wine can give a program of the windows subsystem no stdout when a
# terminal started it, so this one has a console, and still starts at WinMain
BUILDS = {"Debug": {
    "exe": "LEGOStarWarsSaga_debug.exe",
    "cflags": ["/DSAGA_DEBUG"],
    "sources": ["debug/stream_capture.c", "debug/sound_monitor.c", "debug/crash_diagnostics.cpp", "debug/skin_trace.cpp",
                "debug/skin_trace_windows.cpp"],
    "flags": ["/subsystem:console", "/entry:WinMainCRTStartup", "/DEBUG"],
    "before": "debug_build:prepare",
}}

# folders of src/ that only such a build has
NOT_BUILT = ("debug",)

# the folder in src/ for a function that nothing places
GAME_FOLDER = "legogame"

# True: config/symbols.csv also has types, the compiler's own functions and the originals' files of shared functions, which
# no tool writes
SYMBOLS_BY_HAND = True

# the game's own functions that were asm in its source: {address: the digest of its text}. Each entry pins one function, from
# its first line to the closing brace, so asm can neither grow nor sit in an inexact function. Adding one needs the
# maintainer; what it needs: tools/decomp-tools/docs/manifest.md, "Asm"
ASM = {
    0x00604110: "6aa0163823a12339939ea6fbe27ba8fe214e4de4d1b77f455e9007627e684392",  # PCVecMtxTransformClipBlocks
    0x006e5f60: "8ab88c572c99adb615e2d424eebad37744d6103b418f90d0d09d59e9b3d0371a",  # CpuDetectFeatures
}

# headers whose macros are asm of the game's own source: {file: sha256}. Only the functions in ASM may use them
ASM_MACROS = {}

# third-party code the game really was built from, asm and all, and its license: {path: sha256 of the file}. An edit to one
# of these files is checked like any other file
ALLOWED = {}

# files whose matched functions are not one contiguous run of the exe, though the linker lays a translation unit out
# contiguously: {file: why}. Inlines and templates the linker folded away can land elsewhere, and are listed here with what
# they are. Any other entry is debt: split the file, delete the entry (one that no longer interleaves with a file outside
# this table is an error, so the table only shrinks)
LAYOUT_EXEMPT = {}

# suffixes of files in src/ that the compiler does not read
OTHER_FILES = (".rc", ".manifest")

# macros that only the Debug build defines. What stands in their `#ifdef` is not in the original
OTHER_BUILDS = {"SAGA_DEBUG"}
