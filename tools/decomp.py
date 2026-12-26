#!/usr/bin/env python3
"""The tools shared with other games (tools/decomp-tools, a submodule) for this repository.

    python3 tools/decomp.py whyline StartJump                # each differing spot with its source lines
    python3 tools/decomp.py diffclass [FUNCTION ...]         # why a function differs
    python3 tools/decomp.py idiomscan [FUNCTION ...]         # notes/idioms.md tags of each spot
    python3 tools/decomp.py c2trace registers StartJump      # the compiler's own choices; also slots, operands

A function is its source name, linker name or 0xADDRESS. SagaPc below is all that vc8/ of decomp-tools knows
about this repository. Other tools import it for vc8's parts: `from tools.decomp import diffclass`.
"""
from functools import cached_property
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
if not (HERE / "decomp-tools/vc8").is_dir():
    raise SystemExit("tools/decomp-tools is empty; run: git submodule update --init")
if not __package__:
    sys.path.insert(0, str(HERE.parent))
sys.path.append(str(HERE / "decomp-tools"))
from tools import binary, check, lib  # noqa: E402
from tools.cc import environment, windows  # noqa: E402
import vc8  # noqa: E402
from vc8 import diffclass, idiomscan, project, whyline  # noqa: E402,F401  (whyline, idiomscan: for other tools)

FLAGS = ["/nologo", "/c", "/O2", "/Gy", "/GS", "/MT"]
INCLUDES = ["src", "lib/ogg-vorbis/vorbis", "build/tools/msvc8/include", "build/tools/msvc8/PlatformSDK/Include"]


class SagaPc(project.Game):
    root = lib.ROOT
    build = lib.ROOT / "build"

    @cached_property
    def records(self):
        return [r for r in lib.load_symbols() if r["address"]]

    @cached_property
    def report(self):
        """{symbol: its row in matching.json}"""
        return {row["symbol"]: row for row in json.loads((self.root / "matching.json").read_text())["functions"]}

    @cached_property
    def bindings(self):
        return lib.bindings_for(self.records)

    @cached_property
    def sizes(self):
        return {r["symbol"]: r["size"] for r in self.records}

    @cached_property
    def toolchain(self):
        return environment()

    @cached_property
    def analysis(self):
        return check.analysis_configuration()

    def analysis_args(self, unit):
        _, overlay, flags = self.analysis
        return [*flags, "-ivfsoverlay", str(overlay), *check.analysis_language(str(unit))]

    def functions(self, selectors, unit=None):
        found = []
        for r in self.records:
            row = self.report.get(r["symbol"])
            if not (unit or row and row.get("units")):
                continue
            if (selectors and not {lib.source_name(r["symbol"]), r["symbol"], f"0x{r['address']:08x}"}.intersection(selectors)
                    or not selectors and row.get("status") != "different"):
                continue
            found.append(project.Function(unit or self.root / row["units"][0], r["address"], r["symbol"],
                                          lib.source_name(r["symbol"])))
        return found

    def compiler(self, unit):
        return self.toolchain[0]

    def command(self, unit, *options, compiler=None):
        return [self.toolchain[1], str((compiler or self.compiler(unit)) / "cl.exe"), *FLAGS,
                *("/I" + windows(self.root / i) for i in INCLUDES), *options, windows(unit)]

    def environment(self):
        return self.toolchain[2]

    def object(self, function):
        path = lib.object_path(function.unit.relative_to(self.root).as_posix())
        return path if path.is_file() else None

    def bytes(self, function, obj):
        """(original, ours relocated to the original's address, the relocations)"""
        parsed = lib.localize_unit_statics(binary.COFF(obj), function.unit.relative_to(self.root).as_posix())
        try:
            ours, relocations = binary.relocate_function(parsed, function.symbol, function.address, self.bindings)
            retail = lib.retail(lib.project()["target"])
        except ValueError as error:
            raise LookupError(str(error))
        return retail.read_va(function.address, self.sizes[function.symbol]), ours, relocations

    def compare(self, function, obj):
        original, ours, relocations = self.bytes(function, obj)
        return project.Comparison(diffclass.disassemble(original, function.address),
                                  diffclass.disassemble(ours, function.address), original == ours, len(original),
                                  tuple(r["offset"] for r in relocations))

    def frame(self, function, obj):
        original, ours, _ = self.bytes(function, obj)
        names = {r["address"]: r["symbol"] for r in self.records}.get
        return project.Frame(ours, original, names, names)


project.setup(SagaPc())

if __name__ == "__main__":
    sys.exit(vc8.run(project.game))
