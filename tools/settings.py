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

# its compiler flags, as the Makefile has them; /Z7 tells how long each variable is
CFLAGS = ["/nologo", "/c", "/O2", "/Gy", "/GS", CRT, "/Z7"]

# files and folders of src/ that need other flags, proven by matching: {"lib/libvorbis/lib": {"/GS": "/GS-"}} replaces
# one, "" drops it, and {"/O2": "/O2 /Op"} adds one.
# The game links a libvorbis that Visual C++ 2005 RTM built, without /GS but for vorbisfile.c. libogg was built with SP1
EXCEPTIONS = {"lib/libvorbis/lib": {"/GS": "/GS-"},
              "lib/libvorbis/lib/vorbisfile.c": {"/GS-": "/GS"}}

# windows, or console for a program that starts at main
SUBSYSTEM = "windows"

# functions of the C runtime that the compiler calls on its own
HELPERS = {}

# .def files for DLLs that the toolchain has no import library for
IMPORTS = ["tools/imports/binkw32.def"]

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
