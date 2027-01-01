# What is particular about saga-pc

Every function is exact today; keep it that way. This page adds to the pages that hold for every game: [setup](https://github.com/opensagadev/decomp-tools/blob/main/docs/setup.md),
[the workflow](https://github.com/opensagadev/decomp-tools/blob/main/docs/workflow.md) and [the checks](https://github.com/opensagadev/decomp-tools/blob/main/docs/ci-checks.md). [codebase/README.md](codebase/README.md) adds to
[the source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md).

## Setup

```sh
sudo apt-get install 7zip               # besides the packages of every game
make setup                              # the compilers, libraries and Python packages, and the commit hook
. .venv/bin/activate                    # in each new shell
make check-source test
make -j"$(nproc)" build check-objects
```

wibo runs the compiler and the linker. Install Wine too for what wibo cannot do: PDB files, the resource section, running the game,
and the few tests that `make test` skips without it.

```sh
sudo dpkg --add-architecture i386 && sudo apt-get update
sudo apt-get install --no-install-recommends wine wine64 wine32:i386 winbind
```

Without Wine every link leaves the PDB out, as in CI: `mspdb80.dll` sends the PDB to a server process (`mspdbsrv.exe`) by RPC, where
wibo 1.3.0 crashes. In Wine 9 that server needs `ntlm_auth` (the `winbind` package). The resource compiler `rc.exe` calls `CharNextW`,
which wibo 1.3.0 does not have, so without Wine the executable has no resource section either.

The libclang tools run 4 workers of about 1 GB each by default (`SAGA_CLANG_JOBS` or `--jobs` changes it). Cap every build:
`make -j"$(nproc)"` or lower, never a bare `make -j`.

The tools read the original from `res/orig/LEGOStarWarsSaga.exe` (`config/project.json`; a symlink works). Private reference material
(symbol dumps of sibling builds) stays untracked in `build/reference/` ([reference-symbols.md](mapping/reference-symbols.md)).

## Toolchain

The compiler is VC8 SP1 14.00.50727.762 with `/O2 /Gy /GS /MT`; the retail Rich header lists no LTCG objects. Use VC8's own C++98/03
dialect; `.c` files compile as C, `.cpp` files as C++. The one exception is the prebuilt libvorbis the game links: it was compiled by
VC8 RTM 14.00.50727.42, so those units use the second pinned compiler, `msvc8-rtm` (`tools/cc.py --toolchain rtm`, installed in
`build/tools/msvc8-rtm`).

The game links the runtime statically from the Visual Studio 2005 SP1 security update KB971090 (CRT 8.0.50727.4053), not the SP1
`libcmt.lib`/`libcpmt.lib`; the update changed, among others, the size of `ioinfo`. `make setup` extracts only those two libraries from
the pinned update package. It also links `dxerr9.lib` and the DirectInput data formats of the **August 2007** DirectX SDK (the only
release whose `d3dx9.lib` imports `d3dx9_35.dll`), fetched unmodified into `build/tools/dxsdk/Lib/x86`.
`tools/decomp-tools/decomp.py libmatch --write` maps the functions of both archives in retail; the `unit` column of their rows in
`config/symbols.csv` names the archive and the object. They are compared like compiled sources. Run it again after mapping changes.

The icon, the box picture and the Games Explorer texts are not ours to publish, so the build takes them from your executable
(`tools/resources.py`, into `build/resources/`) and compiles `src/resources/saga.rc` with the SDK's resource compiler. The finished
resource section is equal to the original's byte by byte. Without the original executable or without Wine the build works and leaves
the resources out; `make SAMPLE_RESOURCES=1` puts blank files of the same sizes in their place, so the section keeps its size and
layout.

## Source tree

```text
config/          target, symbol map, layout and unit tables, scan limits
src/nu2api/      engine, resources, rendering and Windows platform services
src/legoapi/     characters, movement, world loading, menus and gameplay
src/legogame/    the game library of The Complete Saga
src/gameapi/     objects, AI, scripts and collision
src/gamelib/, src/gameframework/, src/editor/  shared game library, framework and level editor
src/debug/       Debug-only diagnostics
src/externals/   the native Bink ABI declarations
src/resources/   resource script and manifest
src/MechInputTouch/  the packet types of the per-frame thing processing
src/lib/         the fetched Ogg and Vorbis sources (below)
tools/           build, checks and mapping (tools/README.md)
```

## Ogg and Vorbis

The original has libogg 1.1.3 and libvorbis 1.2.0 in it. [Setup](https://github.com/opensagadev/decomp-tools/blob/main/docs/setup.md#third-party-code) says where the sources come from; any
build that finds them missing or changed fetches them again. Each has its COPYING beside it.

The Vorbis units are compiled with the RTM compiler and, except `vorbisfile.c`, with `/GS-`; the two Ogg units use the game's compiler
and flags. Only this way are all their functions exact.

## One function

The build is this game's own (`Makefile`), and `FUNC=` takes a name too: `make match FUNC=NuRand`.

1. Map the function in [config/symbols.csv](../config/symbols.csv) (address, linker name, size, type; see
   [mapping/symbols.md](mapping/symbols.md)). No tool writes its rows from `src/`.
2. Implement it under `src/`, in the file of its retail compiland ([codebase/units.md](codebase/units.md)). Types, prototypes and
   globals go in the module header that owns them; each unit includes the headers it uses, and every header compiles on its own. APIs
   missing from the bundled SDK go in `src/externals.h`.
3. Compare: `tools/decomp-tools/decomp.py fingerprint NuRand` (C name, linker name or address) prints the structural differences and
   the hints, `whyline NuRand` the source lines behind each difference, and `make diff FUNC=NuRand` both listings side by side. What
   holds for this game only is in [compiler/README.md](compiler/README.md).
4. Run `make proof`, and open a pull request.

Before you guess a type, check the [Android decompilation](https://github.com/opensagadev/saga) and the sibling functions in the same
unit. The PC executable decides identity, ABI, constants, layouts and control flow; Android bodies are a starting point.

## Proving a change

`make proof` (`tools/proof.py`) builds, compares every object's code, data, relocations and symbols with the last proven build
(timestamps and debug sections ignored, so comments do not count), writes the hashes and `matching.json` only when an object changed,
runs the scans, the tool tests and `tools/sse_align.py`, and prints one verdict line. A sample (the counts are from an older tree):

```text
proof: PASS; functions 13513->13513 (+0 -0); data 15111->15111 (+0 -0); exact 3,972,838->3,972,838 bytes; 47 s
```

The counts compare the new `matching.json` with the committed one, so run it before you commit. Losses are listed by address and fail;
why an unrelated edit can lose a few functions is in [symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md). Logs are in `build/proof/`. `--smoke` (or
`SAGA_SMOKE=1`) also starts the Debug build under Wine and checks that it reaches the title screen without a fault; it skips without
game data (`SAGA_GAME_DATA` or `res/`), a display or Wine. `make -j"$(nproc)" match` alone refreshes `matching.json` without the rest.

- Commit what the proof rewrites: `matching.json`, `config/retail-hashes.csv`, the README numbers and `docs/badges/`.
- After a change to `config/symbols.csv`, `config/units.csv` or a unit's globals, also run `make check-objects`: CI runs it and
  `make proof` does not.
- A correct type or declaration wins over a [fragile function](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md#the-fragile-list) (`config/fragile-functions.txt`):
  prove it with `make proof ALLOW_FRAGILE=1` and name the lost functions in the pull request. Any other loss is acceptable only when
  the new source is clearly closer to the original; name the function and the reason there.
- For documents only, `python3 tools/check.py` is enough.
- A reusable check goes into an existing tool, with a test in `tools/tests/`. Do not edit or skip a test to get green, and report one
  that also fails without your change as such.

What the symbol map covers is in [mapping/status.md](mapping/status.md). None of the numbers measure playability.

## Checks

Besides [what CI checks in every game](https://github.com/opensagadev/decomp-tools/blob/main/docs/ci-checks.md), the job `Debug exe` runs `make test` (the tool tests) and the Matching and
Debug builds with `check-objects` and `check-warnings`. A pull request that changes only documents runs this job alone. The rules about
source are listed in [codebase/README.md](codebase/README.md#what-ci-checks).

`make stats` prints every counter of the last checks in one table. Raising a ceiling in `config/*-budget.json` needs the project
owner's agreement. When a count falls below its ceiling, the scan prints the command that lowers it (`--write-budget`, or
`make lower-warning-budget`); lower it in the same change.
