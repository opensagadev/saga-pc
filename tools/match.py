#!/usr/bin/env python3
"""Compile src/ and compare each function's bytes with the original.

    tools/match.py [-v] [ADDR|NAME ...] [src/path/file.cpp ...]
    (a diff's listing cuts long runs of identical instructions; -v prints all)
    (ADDR with or without 0x; NAME = function name. Colour unless piped or NO_COLOR.)

config/symbols.csv says which address each function in src/**/*.c, *.cpp has. The ones that
matching.json calls `different` are left out. Each TU is compiled with the flag set (cflags() below) under wibo into
build/, on all cores, and reused until something it was built from changes
(compile_tu). The function is located in the .obj by its linker name, its bytes
are compared against the original at its address, with the 4
bytes at every relocation masked (the .obj does not know final addresses). What the
mask hides is then checked for each function whose bytes match
(tools/reloccheck.py): a wrong global or callee is a DIFF too. That needs the
object of every file, so it is left out, and said so, until a full run built them.
Exit code is the number of mismatching functions.
"""
import os
import sys
from pathlib import Path

import pefile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import progress  # noqa: E402  (puts wibo and the shared tools on their paths)
import settings  # noqa: E402
from vc8 import compilers, setup  # noqa: E402

ROOT = HERE.parent
EXE = progress.EXE
SRC = ROOT / "src"
BUILD = ROOT / "build/match"  # apart from the objects of `make build`, which have no debug records
COMPILER = compilers.get(settings.COMPILER)
VC8 = Path(os.environ.get("VC8", ROOT / progress.TOOLCHAIN / COMPILER.folder))
WINSDK6 = Path(os.environ.get("WINSDK6", ROOT / progress.TOOLCHAIN / COMPILER.sdk))
DXSDK = Path(os.environ.get("DXSDK", ROOT / progress.TOOLCHAIN / "dxsdk"))
MODULE = settings.NAME
FUNCTIONS, ENDS = ROOT / "config/functions.tsv", ROOT / "config/retail-hashes.csv"
COMPLETE = False  # `match` and `check` do not ask for every byte of the original: `unmapped` does
NOT_BUILT = ("debug",)  # folders of src/ that only the Debug build has
LABEL = ""

# The Makefile's flags; /Z7 tells how long each variable is.
CFLAGS = ["/nologo", "/c", "/O2", "/Gy", "/GS", settings.CRT, "/Z7"]

# Files and folders of src/ that need other flags, proven by matching: {"nu2api/x.cpp": {"/GS": "/GS-"}} replaces
# one, "" drops it, and {"/O2": "/O2 /Op"} adds one.
# The game links a libvorbis that Visual C++ 2005 RTM built, without /GS but for vorbisfile.c. libogg was built with SP1.
# The shader units were compiled with a precompiled header: SHADER_PCH_UNITS in the Makefile.
PCH = ("HLSLShaderBuilder", "ShaderManagerHLSL", "nushadermanager_gen", "shader_compiler", "shader_dictionary", "shader_parser")
EXCEPTIONS = {"lib/libvorbis/lib": {"/GS": "/GS-"},
              "lib/libvorbis/lib/vorbisfile.c": {"/GS-": "/GS"},
              **{f"nu2api/{unit}.cpp": {"/O2": f"/O2 /Ycnu2api/nu3d/shaderpch.h /FpZ:{BUILD}/{unit}.pch"} for unit in PCH}}
RTM = VC8.with_name("msvc8-rtm")
LIBRARIES = setup.sources(SRC / "lib", *settings.LIBRARIES)


def vc8_of(src):
    return RTM if Path(src).resolve().is_relative_to(LIBRARIES / "libvorbis") else VC8


def vc8_bin(src):
    return vc8_of(src) / "bin"


def cflags(src):
    """The flag set for one TU (see EXCEPTIONS), and the include folders."""
    src, compiler = Path(src).resolve(), vc8_of(src)
    flags = list(CFLAGS)
    for place, other in EXCEPTIONS.items():
        if src.is_relative_to((SRC / place).resolve()):
            flags = [new for x in flags for new in other.get(x, x).split()]
    own = (*sorted(LIBRARIES.glob("*/include")), SRC)
    return flags + [f"/IZ:{d}" for d in (*own, compiler / "include", compiler / "PlatformSDK/Include")]


def open_exe():
    return pefile.PE(str(EXE), fast_load=True)  # a full parse counts every byte of the exe


def game_names():
    """{address: name} of the functions whose name something in config/ knows"""
    return progress.read_names()


def corrected(sizes):
    pass


def also_wrong(pe, addr, code, relocs):
    return []


sys.modules.setdefault("match", sys.modules[__name__])  # one copy for both, also as a command
from annotated.matching import *  # noqa: E402,F403

if __name__ == "__main__":
    run()  # noqa: F405
