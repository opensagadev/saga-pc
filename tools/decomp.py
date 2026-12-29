#!/usr/bin/env python3
"""The tools shared with other games (tools/decomp-tools, a submodule) for this repository.

    python3 tools/decomp.py whyline StartJump                # each differing spot with its source lines
    python3 tools/decomp.py diffclass [FUNCTION ...]         # why a function differs
    python3 tools/decomp.py fingerprint StartJump            # what registers and order cannot change
    python3 tools/decomp.py idiomscan [FUNCTION ...]         # notes/idioms.md tags of each spot
    python3 tools/decomp.py c2trace registers StartJump      # the compiler's own choices; also slots, operands
    python3 tools/decomp.py permute StartJump                # random source variations, printed as a patch
    python3 tools/decomp.py datadiff --symbol MenuInfo       # why a table or a global differs, slot by slot
    python3 tools/decomp.py unmapped                         # the bytes config/symbols.csv does not cover
    python3 tools/decomp.py results                          # what matches: matching.json and the numbers in README.md
    python3 tools/decomp.py retail                           # the hashes of the original, config/retail-hashes.csv
    python3 tools/decomp.py oddscan --check                  # the source checks and fixes: docs/tools.md lists them

A function is its source name, linker name or 0xADDRESS. SagaPc below is all that decomp-tools knows about this
repository. Other tools import the shared modules from here: `from tools.decomp import diffclass, castscan`.
"""
from functools import cached_property
import importlib
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
if not (HERE / "decomp-tools/source").is_dir():
    raise SystemExit("tools/decomp-tools is empty or old; run: git submodule update --init")
if not __package__:
    sys.path.insert(0, str(HERE.parent))
sys.path[:0] = [folder for folder in (str(HERE), str(HERE / "decomp-tools")) if folder not in sys.path]
from tools import check, lib  # noqa: E402
from compare import binary  # noqa: E402
import annotated  # noqa: E402
import annotated.game  # noqa: E402
from vc8 import project  # noqa: E402

# The modules' static libraries: where the original's code of each starts. Everything before the first
# is the game's own objects. The runtime library's code lies in front of the last two.
LIBRARIES = {
    "nucore": 0x4eeda0, "cutscene": 0x4fff00, "gameapi": 0x502000, "socksys": 0x53d800, "nuobject": 0x5435f0, "legoapi": 0x5476e0, "numath": 0x5b2da0,
    "nu3d": 0x5c12e0, "gamelibnet": 0x60dee0, "edtools": 0x617c10, "apiobject": 0x62a5e0, "nufmv": 0x630d60,
    "support": 0x633390, "gamelibutil": 0x633df0, "gamelibobject": 0x642340, "gameliball": 0x64fd90,
    "nusound": 0x693b60, "vorbis": 0x69b220, "editor": 0x6b7c40, "nuwin32": 0x6d3070,
    "stackallocator": 0x740f00, "shader": 0x7412e0,
}
# Units whose code does not show their library. Nothing asks for the rain and the video texture on the first round, so
# their code stands behind all libraries, but their C variables without a start value keep the place of the library.
LIBRARY_OF_UNIT = {"nu2api/exepath": "legoapi", "nu2api/nutrigtable": "nu3d",
                   "nu2api/nurain": "nuobject", "nu2api/nufmv/nufmvtexture": "nufmv"}


class SagaPc(annotated.game.Game):
    root = lib.ROOT
    build = lib.ROOT / "build"
    executable = build / "LEGOStarWarsSaga.exe"
    provisional = "saga_"
    libraries = LIBRARIES
    vendored_library = "vorbis"
    not_linked = ("src/debug/",)
    other_port_only = ("MechInputTouch/", "host/", "java/", "gameframework/")
    environment_prefix = "SAGA_"
    vendored = ("src/lib/ogg-vorbis",)
    include_folders = ("src", "src/lib/ogg-vorbis/vorbis")
    header_list = check.HEADER_LIST
    debug_define = "SAGA_DEBUG"
    debug_macros = (r"\b(?:LOG(?:_[A-Z_]+)?|SAGA_DEBUG|SAGA_SKIN_CALL|SAGA_SOUND_[A-Z_]+|STUBBED(?:_NAMED)?"
                    r"|UNIMPLEMENTED)\b")
    own_names = ("saga_static_assert_", "SAGA_JOIN")
    other_platforms = r"(?i:android)|\biOS\b|IOS_|OpenGL|\bGLES\d*\b"
    budgets = {f"msvcwarn-{kind}": ("config/warning-budget.json", kind) for kind in ("Matching", "Debug")}
    pages = {"oddscan": "docs/codebase/cleanup.md", "castscan": "docs/codebase/casts.md",
             "declscan": "docs/codebase/declarations.md"}

    def inventory(self):
        return lib.load_symbols()

    def program(self):
        return lib.retail(lib.project()["target"])

    def text_range(self):
        target = lib.project()["target"]
        start = lib.number(target["text_va"])
        return start, start + lib.number(target["text_size"])

    def object_path(self, unit):
        return lib.object_path(unit)

    @property
    def unit_statics(self):
        return lib.unit_statics()

    def library_files(self):
        tools = self.build / "tools"
        return [path for pattern in ("msvc8-runtime/lib/*.lib", "msvc8/lib/*.lib", "msvc8/PlatformSDK/Lib/*.[Ll]ib",
                                     "dxsdk/Lib/x86/*.lib") for path in tools.glob(pattern) if path.is_file()]

    def library_entries(self):
        return lib.library_entries()

    def archive_path(self, archive):
        return lib.archive_path(archive)

    def library_member_path(self, archive, index, body=None):
        return lib.library_member_path(archive, index, body)

    def area_of(self, address):
        return layoutscan().area_of(address)

    def unity_start(self, unit, low, start):
        return layoutscan().unity_review(unit, low, start)

    def unit_markers(self, functions):
        scan = layoutscan()
        return scan.unit_markers(functions, scan.read_csv(scan.ANDROID_UNITS))

    @cached_property
    def analysis(self):
        return check.analysis_configuration()

    def analysis_flags(self):
        _, overlay, flags = self.analysis
        return [*flags, "-ivfsoverlay", str(overlay)]

    def analysis_language(self, unit):
        return check.analysis_language(str(unit))

    def vendored_units(self):
        return [path for path in lib.dependency_files() if path.suffix == ".c" and path.is_file()]

    def clang_format(self):
        return check.clang_tool("clang-format")

    def original_sections(self):
        exe = self.root / "res/orig/LEGOStarWarsSaga.exe"
        if not exe.is_file():
            return {}
        pe = binary.PE(exe)
        starts = {s["name"]: pe.image_base + s["virtual_address"] for s in pe.sections}
        return {s["name"]: (starts[s["name"]], starts[s["name"]] + s["virtual_size"]) for s in pe.sections}


def layoutscan():
    """Imported when a tool needs it: it reads this module."""
    return importlib.import_module("tools.mapping.layoutscan")


project.setup(SagaPc())


def place_units():
    """Make linkorder follow LIBRARY_OF_UNIT: it asks for a unit's library by the unit's address."""
    linkorder = importlib.import_module("mapped.linkorder")
    by_address = linkorder.library_of
    placed = {linkorder.source_keys()[unit]: library for unit, library in LIBRARY_OF_UNIT.items()}
    linkorder.library_of = lambda address: placed.get(address) or by_address(address)


def __getattr__(name):
    """A shared module, imported when it is first asked for: each scan needs only some of the packages."""
    for package in ("vc8", "source", "report", "compare", "mapped", "annotated"):
        if (HERE / "decomp-tools" / package / f"{name}.py").is_file():
            return importlib.import_module(f"{package}.{name}")
    raise AttributeError(name)


if __name__ == "__main__":
    if sys.argv[1:2] == ["linkorder"]:
        place_units()
    sys.exit(annotated.run(project.game))
