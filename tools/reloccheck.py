#!/usr/bin/env python3
"""Check what a byte compare masks: every relocation in a matched function.

    tools/reloccheck.py [-v] [ADDR|NAME ...] [src/path/file.cpp ...]

A byte compare masks the 4 bytes at each relocation, so a function that loads
the wrong global, calls the wrong function, writes a struct field at the wrong
offset (the offset is in the masked addend) or uses the wrong float constant
still "matches". This resolves each relocation of every exact function and checks
the original's operand against it (tools/match.py runs the same check):

  - a function: by its linker name's row in config/symbols.csv
  - a global: the same; a symbol this object defines as a static (header
    statics: one copy per TU) or a function-local static is only looked up in
    the rows of its own file. With no row, a name that carries its address (g_unk029f18a0) says where it is
  - a label in the function's own section (jump tables, case labels)
  - __real@<hex> float/double constants: the original's operand must point
    at those bytes
  - string literals (??_C@..., $SG...): the same bytes up to the NUL; our
    __FILE__ strings are skipped (the build path is never TT's)

With the exe, the initial value of every variable a matched function refers to
is compared too, at the address its operand has, so a file static or a global
without a row is covered (Checker.initial): the bytes the debug info says
the variable has, .bss being zeros, and for each pointer in it the string,
function or variable it points at. A variable a dynamic initializer fills is
only compared where ours is not zero.

For a resolved target the original's dword must be target + addend (DIR32)
or target + addend - (site + 4) (REL32), after following the original link's
incremental-link thunks. Anything unresolved counts as unverified.
Exit code = number of bad relocations (capped at 255).

tools/manifest.py verify needs no exe for its answer: it compares hashes
(docs/manifest.md). This says which address in a function is the wrong one.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import match  # noqa: E402,F401  (puts the shared tools on the path)
import progress  # noqa: E402

ILT_LO, ILT_HI = progress.THUNKS
CRT = {}  # {symbol: address} of library functions that config/symbols.csv has no row for

sys.modules.setdefault("reloccheck", sys.modules[__name__])  # one copy for both, also as a command
from annotated.relocations import *  # noqa: E402,F403

if __name__ == "__main__":
    run()  # noqa: F405
