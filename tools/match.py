#!/usr/bin/env python3
"""Compile src/ and compare each function's bytes with the original.

    tools/match.py [-v] [ADDR|NAME ...] [src/path/file.cpp ...]    (make match FUNC=...)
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
from vc8 import compilers  # noqa: E402

ROOT = HERE.parent
EXE = progress.EXE
SRC = ROOT / "src"
BUILD = ROOT / "build/match"  # apart from the objects of `make build`, which have no debug records
COMPILER = compilers.get("vc8-sp1")
VC8 = Path(os.environ.get("VC8", ROOT / progress.TOOLCHAIN / COMPILER.folder))
WINSDK6 = Path(os.environ.get("WINSDK6", ROOT / progress.TOOLCHAIN / COMPILER.sdk))
DXSDK = Path(os.environ.get("DXSDK", ROOT / progress.TOOLCHAIN / "dxsdk"))
MODULE = progress.MODULE
VERSION = "original"
FUNCTIONS, ENDS = ROOT / "config/functions.tsv", ROOT / "config/retail-hashes.csv"
COMPLETE = False  # `match` and `check` do not ask for every byte of the original: `unmapped` does
NOT_BUILT = ("debug",)  # folders of src/ that only the Debug build has
LABEL = ""

CFLAGS = ["/nologo", "/c", "/O2", "/Gy", "/GS", "/MT", "/Z7"]  # the Makefile's; /Z7 tells how long each variable is
# The game links a libvorbis that Visual C++ 2005 RTM built, without /GS but for vorbisfile.c. libogg was built with SP1.
OGG_VORBIS = SRC / "lib/ogg-vorbis"
RTM = VC8.with_name("msvc8-rtm")
# These units were compiled with a precompiled header: SHADER_PCH_UNITS in the Makefile.
PCH = {"HLSLShaderBuilder", "ShaderManagerHLSL", "nushadermanager_gen", "shader_compiler", "shader_dictionary", "shader_parser"}


def vc8_of(src):
    src = Path(src).resolve()
    vorbis = src.is_relative_to(OGG_VORBIS) and (src.parent.name == "vorbis" or src.name.startswith("vorbis_"))
    return RTM if vorbis else VC8


def vc8_bin(src):
    return vc8_of(src) / "bin"


def cflags(src):
    """The flag set for one TU, and the include folders."""
    src, compiler = Path(src).resolve(), vc8_of(src)
    flags = list(CFLAGS)
    if src.stem in PCH:
        flags += ["/Ycnu2api/nu3d/shaderpch.h", f"/FpZ:{BUILD}/{src.stem}.pch"]
    if compiler == RTM and src.name != "vorbisfile.c":
        flags[flags.index("/GS")] = "/GS-"
    return flags + [f"/IZ:{d}" for d in (SRC, OGG_VORBIS / "vorbis", compiler / "include", compiler / "PlatformSDK/Include")]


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
