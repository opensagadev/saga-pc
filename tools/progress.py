"""What the shared matching code (tools/decomp-tools/annotated) has to know about this game. annotated/__init__.py
there says what each value is.

It has no command: `python3 tools/decomp.py results` counts what matches, for matching.json and README.md.
"""
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
if not (HERE / "decomp-tools/annotated/counting.py").is_file():
    sys.exit("tools/decomp-tools is empty or old; run: git submodule update --init")
sys.path[:0] = [folder for folder in (str(HERE), str(HERE / "decomp-tools")) if folder not in sys.path]

import settings  # noqa: E402

MODULE = settings.NAME
TOOLCHAIN = "build/tools"  # from make setup
os.environ["PATH"] = f"{ROOT / TOOLCHAIN / 'bin'}{os.pathsep}{os.environ['PATH']}"  # wibo
EXE = Path(os.environ.get("EXE", ROOT / "res/orig" / settings.EXE))
GAME, THUNKS, DATA_LO, BUILT_AT = settings.CODE, settings.THUNKS, settings.DATA, settings.BUILT_AT
SYMBOLS = ROOT / "config"
SYMBOL_FILE = ROOT / "config/symbols.csv"
SYMBOLS_BY_HAND = True  # it also has types, the compiler's own functions and the originals' files of shared functions
MANIFEST = ROOT / "config/retail-hashes.csv"
FUNCS = SYMBOLS / "functions.tsv"  # there is none: every function is in SYMBOL_FILE
SIZES = SYMBOLS / "sizes.tsv"      # the same
LIBRARY = frozenset()
LINKMAP = ROOT / "docs/mapping/linkmap.md"
NOTES = ROOT / "docs/functions"
COMPILER_NOTES = "tools/decomp-tools/notes/spots"
UNPROVEN, GAME_FOLDER, AFTERWARDS = "", "legogame", ""
METHOD, FOUND_BY, WEAK = {}, {}, ()
RUNS = f"https://github.com/{settings.REPOSITORY}/actions/workflows/build.yml"
BESIDE_BADGES = (f"[![build](https://img.shields.io/github/actions/workflow/status/{settings.REPOSITORY}/build.yml?branch=main"
                 f"&style=for-the-badge&label=build)]({RUNS})")


def read_names():
    """Names from anywhere but SYMBOL_FILE: there are none."""
    return {}


sys.modules.setdefault("progress", sys.modules[__name__])
from annotated.counting import *  # noqa: E402,F403
