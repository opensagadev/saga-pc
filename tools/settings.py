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

# the exe's incremental-link jmp thunks: the first address, and the one behind the last. Both 0: it has none
THUNKS = (0x00000000, 0x00000000)

# where the data starts: past the end of .text
DATA = 0x00751000

# the folder the original was built in, as its __FILE__ strings start
BUILT_AT = "d:\\projects\\game_saga\\"

# /MT or /MD: how the original was linked with the C runtime
CRT = "/MT"

# windows, or console for a program that starts at main
SUBSYSTEM = "windows"

# functions of the C runtime that the compiler calls on its own
HELPERS = {}

# .def files for DLLs that the toolchain has no import library for
IMPORTS = ["tools/imports/binkw32.def"]
