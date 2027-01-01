"""Small programs that a test compiles and links with the game's compiler, and runs."""
import os
from pathlib import Path
import shutil
import subprocess
import unittest

import tools.lib  # noqa: F401 (finds the shared tools)
import decomp  # noqa: F401 (tells them about this game)
from tools.lib import ROOT
from annotated import link, matching
from compare.binary import COFF
from vc8 import wine

needs_wine = unittest.skipUnless(shutil.which("wine"), "wibo cannot run this program")


def need_compiler(test):
    if not (ROOT / "build/tools/msvc8/bin/cl.exe").is_file():
        message = "This test needs the compiler; run make setup"
        if os.environ.get("CI"):
            test.fail(message)
        test.skipTest(message)


def compiled(source, obj, *flags):
    """The object of one file, with the flags of the game and these."""
    done = matching.cl(source, *flags, f"/Fo{link.windows(obj)}")
    if done.returncode:
        raise AssertionError(done.stdout + done.stderr)
    return COFF(obj)


def linked(exe, *objects, flags=()):
    said, made = link.run(objects, Path(exe), flags=flags, subsystem="console")
    if not made:
        raise AssertionError(said)
    return said


def run(exe, *arguments, in_wine=False, returncode=0, **options):
    """What the program printed: the finished process."""
    command = [link.windows(exe), *map(str, arguments)]
    options.setdefault("timeout", 180)
    done = (wine.run(command, link.TOOLCHAIN, **options) if in_wine else
            subprocess.run(["wibo", *command], capture_output=True, text=True, **options))
    if done.returncode != returncode:
        raise AssertionError(f"exit code {done.returncode}\n{done.stdout}{done.stderr}")
    return done
