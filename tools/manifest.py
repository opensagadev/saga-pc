#!/usr/bin/env python3
"""Check matches without the exe (CI, or anyone without one).

    tools/manifest.py verify [-s] [file...] compile src/ and compare every function and
                                            variable with config/retail-hashes.csv
                                            (needs VC8, not the exe); -s also reports
                                            the inexact ones. Exit code = number of
                                            problems.
    tools/manifest.py generate              the same as tools/decomp.py retail: write
                                            that file (needs the exe and VC8)
    tools/manifest.py allow                 rewrite config/unchecked.tsv: a
                                            maintainer's word for what src/ compiles
                                            unchecked

A function passes when it has the hash of the original's bytes with every
address filled in from config/symbols.csv (tools/decomp-tools/annotated/retail.py).
docs/manifest.md says what that proves and what the file publishes.

A full verify also checks that no address has two functions
(duplicate_addresses), that no two files' matched address ranges interleave
(verify_layout), and that src/ compiles nothing that escapes all of this
(tools/decomp-tools/annotated/surface.py).

MANIFEST and CONSTS are written from the exe for the tools that search for a
match. They say where each operand of the original points.
"""
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.modules.setdefault("manifest", sys.modules[__name__])  # one copy for both, also as a command
import match  # noqa: E402

ROOT = match.ROOT
HASHES = ROOT / "config/retail-hashes.csv"
MANIFEST = ROOT / "build/manifest.tsv"
CONSTS = ROOT / "build/consts.tsv"
DATA = (match.VERSION,)
STARTS = ROOT / "config/starts.txt"
UNCHECKED = ROOT / "config/unchecked.tsv"
NOTES = ONLY_NOTES = ROOT / "docs/functions"
PRAGMAS = {"push_macro", "pop_macro"}
OTHER_FILES = (".rc", ".manifest")
OTHER_BUILDS = {"SAGA_DEBUG"}
SWITCH = None
# Third-party code the game really was built from, asm and all, and its license: {path: sha256 of the file}. Pinned by
# content: an edit to one of these files is checked like any other file. tools/dependencies.py fetches these.
ALLOWED = {f"src/lib/ogg-vorbis/{name}": digest
           for name, digest in json.loads((ROOT / "config/ogg-vorbis.json").read_text())["files"].items()}
# The game's own functions that were asm in its source. Each entry pins one
# function, from its first line to the closing brace, so asm can neither
# grow nor sit in an inexact function, and adding one needs the maintainer. What an entry needs: docs/manifest.md, "Asm".
# {address: the digest of its pinned text}
ASM = {
    0x00604110: "6aa0163823a12339939ea6fbe27ba8fe214e4de4d1b77f455e9007627e684392",  # PCVecMtxTransformClipBlocks
    0x006e5f60: "8ab88c572c99adb615e2d424eebad37744d6103b418f90d0d09d59e9b3d0371a",  # CpuDetectFeatures
}

# Files whose matched functions are not one contiguous run of the exe, though
# the linker lays a translation unit out contiguously: {file: why}. Inlines and
# templates the linker folded away can land elsewhere, and are listed here with
# what they are. Any other entry is debt: split the file, delete the entry (one
# that no longer interleaves with a file outside this table is an error, so the
# table only shrinks).
LAYOUT_EXEMPT = {}

from annotated.verifying import *  # noqa: E402,F403

if __name__ == "__main__":
    run()  # noqa: F405
