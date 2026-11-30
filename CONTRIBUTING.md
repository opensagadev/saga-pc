# Contributing

saga-pc reconstructs the GOG PC executable of *LEGO Star Wars: The Complete
Saga* with the original compiler, MSVC 2005 (VC8), and compares each function
against the retail binary. Most game code is ported from the
[Android decompilation](https://github.com/opensagadev/saga).

This page covers setup, the build, the workflow and the rules CI enforces.
[docs/README.md](docs/README.md) lists the other documents, and
[docs/tools.md](docs/tools.md) describes every tool.

## Setup

Linux x86-64 with Python 3.11+, GNU Make, Git, Wine (32-bit), LLVM's
`llvm-dlltool`, 7-Zip (`7zz` or `7z`) and clang-format/clang-tidy 18. On
Ubuntu 24.04:

```sh
sudo dpkg --add-architecture i386
sudo apt-get update
sudo apt-get install --no-install-recommends \
    ca-certificates git make python3 wine wine64 wine32:i386 winbind clang-format-18 clang-tidy-18 llvm-18 7zip
python3 -m pip install capstone==5.0.9   # diff classes in matching.json, discovery tools, tests
python3 -m pip install libclang==18.1.1  # the scans of make check-core, permute2
make setup                              # pinned compilers, runtime update, PDB helpers, DirectX SDK libraries, objdiff-cli
make check
make -j"$(nproc)" build check-objects
```

`make setup` downloads every pinned input and verifies its SHA-256, and it
materializes the adapted Ogg/Vorbis sources in the ignored `lib/ogg-vorbis/`
([DEPENDENCIES.md](DEPENDENCIES.md) has their provenance and the offline cache).
`python3 tools/setup.py --compiler-only` installs only the compilers;
`--archive` and `--runtime-package` take files you already have. Wine 9 needs
`ntlm_auth` (the `winbind` package) for the PDB server of the Debug build.

Set `SAGA_CLANG_PYTHON` to an interpreter whose libclang is the pinned 18 when
the default one has another. The libclang tools run 4 workers of about 1 GB
each by default (`SAGA_CLANG_JOBS` or `--jobs` changes it).

## Original executable

Put your own `LEGOStarWarsSaga.exe` in `res/` (a symlink works). The supported
file is 5,111,808 bytes with SHA-256
`239f6c09b73e5764ced7469f158b621ff34c9984b5b0a850fe77248add259113`.
Never commit original game files, assets, compiler binaries, SDK files or
extracted objects. Private reference material (symbol dumps of sibling
builds) stays untracked in `build/reference/`.

## Build kinds and logging

There are exactly two build kinds:

```sh
make                       # BUILD_KIND=Matching, the default: build/LEGOStarWarsSaga.exe
make Debug                 # build/LEGOStarWarsSaga_debug.exe, with its PDB and map
make BUILD_KIND=Debug run  # run the Debug executable
```

Both compile the same source with `/O2 /Gy /GS /MT` and the same link
settings. Debug adds `/Z7`, `/DEBUG`, a PDB, a map, the console subsystem and
`SAGA_DEBUG`; it does not define `DEBUG` or `_DEBUG` or select a debug CRT.
`match`, `diff` and `check-objects` use Matching objects only. `make link`
links with `/FORCE:UNRESOLVED` while the decompilation is incomplete (every
reference must still be mapped, `check-objects`); `make link-strict` is the
complete link and requires none.

**Only diagnostics may differ.** Both kinds share native game behaviour,
including bugs, crashes and incomplete paths. The one exception is the save
location: Debug saves to `SavedGames` under the `res` working directory. Never
use a build-kind `#ifdef` to add guards, fallbacks or Matching-only logic, and
never replace a required native call with a diagnostic macro; the project
check rejects build-kind conditionals in game source. The private selector
lives only in `src/debug/diagnostics.h`; the logging, stream capture and
exception observer are in `src/debug/`.

Logging follows the sibling saga repository's `src/decomp.h`: `LOG(level, ...)`,
`LOG_ERR`, `LOG_WARN`, `LOG_INFO`, `LOG_DEBUG`, `LOG_INFO_IF`, `LOG_WARN_ONCE`,
`STUBBED()`, `STUBBED_NAMED(description)` and `UNIMPLEMENTED(...)`. `STUBBED`
marks a verified PC call whose callee is still missing; it emits no code and
implements nothing. Arguments and conditions of these macros must be free of
side effects: Matching removes them entirely, so do required work before
logging.

Debug writes each run's log to stdout and to a timestamped file in `log/`
beside the executable (`build/log/`), and captures raw stdout and stderr
through the adjacent `saga_debug_capture.exe` (keep it beside the executable).
A Debug-only observer records first-chance exceptions (which can include
handled ones) in the log and in a `.fault.log` file with the same stem. For
Wine's own Unix messages redirect the host output, for example
`make BUILD_KIND=Debug run >build/human-test.log 2>&1`.

### Debugging crashes

Keep the exact Debug executable, its PDB and its map together. Wine's crash
debugger reads the PDB for function names and source lines, but optimized x86
frames can be skipped and local values can be wrong, so a short backtrace is
not the full stack.

Without the PDB, `tools/crash_symbols.py` resolves a fault record offline with
the build's linker map. Capture a binding of the executable and map right after
the build (a new manifest path per build; it refuses to overwrite one):

```sh
python3 tools/crash_symbols.py capture --exe build/LEGOStarWarsSaga_debug.exe \
  --map build/Debug/LEGOStarWarsSaga_debug.map --manifest /tmp/debug-crash-binding.json
```

Then take `build=`, the main executable's `module-at-init` `base=` and `EIP=`
from one record of the `.fault.log` (hexadecimal arguments need `0x`):

```sh
python3 tools/crash_symbols.py resolve --exe build/LEGOStarWarsSaga_debug.exe \
  --map build/Debug/LEGOStarWarsSaga_debug.map --manifest /tmp/debug-crash-binding.json \
  --build-id abcdef012345-123456abcdef --module-base 0x00400000 --ip 0x0041ed70 \
  --stack 0x0041ed60 --stack 0x00000000
```

It rejects a changed executable or map and a fault from another build. It
reports the function that contains or precedes each address; an offset is not
checked against the function's extent, and the up to 16 stack words are only
candidates, not unwound frames. Faults inside a DLL need that DLL's symbols.

## Workflow

Never push to `main`. Work on a branch and land it through a pull request;
other people work on this repository too.

1. Map the function in [config/symbols.csv](config/symbols.csv) (address,
   linker name, size, type; see [config/symbols.md](config/symbols.md)).
   Unknown names are `fun_<8 hex digit VA>` and `dat_<address>`.
2. Implement it under `src/`, in the file of its retail compiland
   ([docs/source-layout.md](docs/source-layout.md)). Types, prototypes and
   globals go in the module header that owns them; each unit includes the
   headers it uses, and every header compiles on its own. APIs missing from
   the bundled SDK go in `src/externals.h`.
3. Compare: `make -j"$(nproc)" diff FUNC=NuRand` (C name, linker name or
   address), and `python3 tools/matching/whyline.py NuRand` for the source
   lines behind each difference. The matching technique is in
   [docs/vc8-codegen.md](docs/vc8-codegen.md) and
   [docs/vc8-idioms.md](docs/vc8-idioms.md); read both before matching work.
4. Run `make proof` and commit `matching.json`, the README badges and
   `docs/badges/` with your change (`tools/check.py` fails when they disagree).
5. Open a pull request against `main`.

The PC executable decides identity, ABI, constants, layouts and control flow;
Android bodies are a starting point. Use named fields with stated offsets,
never byte-offset casts. Write globals and function statics that the original
zero-initialised with an explicit `= 0` or `= {0}`; never zero an automatic
local to hide an original uninitialised read.

### Proving a change

`make proof` (`tools/proof.py`) builds, compares every object's code, data,
relocations and symbols with the last proven build (timestamps and debug
sections ignored, so comments do not count), runs `tools/match.py --update`
only when an object changed, runs the budget guard, the scans, the tool tests
and `tools/sse_align.py`, and prints one line:

```text
proof: PASS; functions 13513->13513 (+0 -0); data 15111->15111 (+0 -0); file data 972838->972838 bytes; bss ...; 47 s
```

The counts compare the new `matching.json` with the committed one. Losses are
listed by address; a loss of a function listed in
[docs/fragile-flips.md](docs/fragile-flips.md) is counted as a fragile flip.
Logs are in `build/proof/`. `--smoke` (or `SAGA_SMOKE=1`) also starts the Debug
build under Wine and checks that it reaches the title screen without a fault;
it skips without game data (`SAGA_GAME_DATA` or `res/`), a display or Wine.
`make -j"$(nproc)" match` alone refreshes `matching.json` without the rest.

### The matching report on pull requests

CI has no original executable, so it does not measure matching itself. You
commit the `matching.json` that `make match` or `make proof` wrote
(`tools/match.py --update`), and
[.github/workflows/matching-diff.yml](.github/workflows/matching-diff.yml)
compares it with the `matching.json` at the pull request's merge base. It runs
`tools/matching_diff.py` and posts the result as one comment on the pull
request, updated on every push: exact functions, exact and fuzzy match
percentages before and after, the counts of functions that became exact, lost
exact, improved or regressed, and a table of the changed functions by address
(grouped by unit when there are many). A pull request that does not commit an
updated `matching.json` shows no change. Run the same report locally with
`python3 tools/matching_diff.py OLD.json NEW.json`.

### What the numbers measure

`matching.json` records, per function, exact equality and objdiff
similarity. The fuzzy badge is the objdiff-weighted coverage of the whole
original `.text` (unimplemented code counts as zero); the exact badge counts
byte-identical functions plus the alignment padding that follows an exact
function. Non-exact functions also get a `diff_class`, `diff_hunks` and
`idioms` (with capstone; [docs/tools.md](docs/tools.md) explains them). A data
row is only `exact` or `different`; `tools/datadiff.py` says why
([docs/data-status.md](docs/data-status.md)). The mapping badges and every
byte they do not cover are explained in
[docs/mapping-status.md](docs/mapping-status.md). None of these measure
playability.

### House rules enforced by CI

CI runs everything that needs no original files: `make check-core` (project
checks, the scans and the tool tests), `make lint` in four shards, and the
Matching and Debug builds with `check-objects` and `check-warnings`.

| rule | checked by | run locally |
|---|---|---|
| Formatting follows [.clang-format](.clang-format); the Ogg Vorbis sources keep [their own style](config/clang-format-vendored). Never turn formatting off (`// clang-format off`): leave a line over the column limit as it is | `make lint` | `make format` rewrites `src/` |
| No clang-tidy finding ([.clang-tidy](.clang-tidy) and the clean compiler warning classes), Matching and `SAGA_DEBUG` view of each unit | `make lint` | `python3 tools/check.py --tidy` (`--matching-only` is quicker); passes are cached in `build/lint/` |
| No new file-scope prototypes or `extern`s in units ([declarations.md](docs/declarations.md)): declare in the owner's header | `make check-core` | `python3 tools/scan/declscan.py --list --classes D` |
| No new oddities ([cleanup-audit.md](docs/cleanup-audit.md): section pragmas, `noinline`, address names, magic numbers, mid-file `#include`s, very long functions, commented-out code, `NOLINT`, ...) | `make check-core` | `python3 tools/scan/oddscan.py --list --class NAME` |
| No new casts beyond the budget per cause ([cast-audit.md](docs/cast-audit.md)) | `make check-core` | `python3 tools/scan/castscan.py --stats` |
| No attributes the code does not need: no explicit `__cdecl` or `__thiscall` on members; `__stdcall` only where a Win32, COM, SDK or retail callback ABI needs it; `__declspec(align)`, `noreturn`, `dllimport`, `__restrict` only where the object code or an SDK header needs them | `make check-core` (oddscan) | `python3 tools/scan/oddscan.py --list --class stdcall` |
| Write a literal where it is used, not a `static const char Name[] = "..."` or `const f32 Name = 0.5f` that only names it; VC8 pools literals anyway. A named constant needs a meaning beyond its text; exceptions with a reason go in [config/literalscan-keep.csv](config/literalscan-keep.csv) | `make check-core` | `python3 tools/scan/literalscan.py --list`; `--fix` |
| Sizes and counts are `sizeof(x)` or `sizeof(a) / sizeof(a[0])`, not a number and not an `ARRAY_COUNT` macro | review; `castscan` counts `size-literal` | `python3 tools/fix/sizeofnames.py --dry-run` |
| This is the PC game: no Android, iOS or OpenGL in `src/` paths, identifiers or comments | `make check-core` (oddscan `other-platform`) | `python3 tools/scan/oddscan.py --list --class other-platform` |
| Floating literals in their shortest form: `0.1f`, not `0.10000000149011612f` | `make check-core` | `python3 tools/scan/floatlit.py --fix` |
| `src/decomp.h` holds decompilation scaffolding only, never a game type | `make check-core` (oddscan `decomp-type`) | `python3 tools/scan/oddscan.py --list --class decomp-type` |
| One declarator per declaration (`u32 a : 2;` and `u32 b : 1;`) | `make lint`, `make check-core` | `python3 tools/fix/onedecl.py --fix`, then `make format` |
| Headers start with `#pragma once`, never an include guard | `make check-core` | `python3 tools/check.py` |
| Every module header compiles on its own, as C and as C++ ([header-plan.md](docs/header-plan.md)) | `make check-core` | `python3 tools/scan/standalone.py HEADER` |
| Struct layouts are stated in [layout comments](#layout-comments) | `make check-core` | `python3 tools/scan/layoutcheck.py` |
| No new MSVC warnings (distinct per code, Matching and Debug) | `make check-warnings` | `make build check-warnings`; report in `build/warnings.json` |

Each count has a budget in `config/` (`oddscan-budget.json`,
`declscan-budget.json`, `castscan-budget.json`, `literalscan-budget.json`,
`standalone-budget.json`, `warning-budget.json`). A count above its budget
fails; a count below it is reported with the command that lowers it. Lower the
budget in the same change that removed the findings (`--write-budget` on the
scan, or `make lower-warning-budget`). Budgets only go down:
`python3 tools/scan/budget.py --guard` compares them with the merge base of
`origin/main` and fails on a raise, unless the change adds a line
`FILE KEY NEW-VALUE REASON` to [config/budget-raises.txt](config/budget-raises.txt)
for a reviewed exception.

Remove temporary files, object copies and compiler experiments when their task
no longer needs them.

## Layout comments

A struct states its layout in trailing comments instead of `STATIC_ASSERT`
lines. `tools/scan/layoutcheck.py` computes the layouts with the MSVC x86 ABI
(libclang, C and C++, with and without `SAGA_DEBUG`) and fails on a wrong,
missing or misformatted comment in any struct that has a size comment.

```c
typedef struct EXAMPLE_PC { // size 0x14
    i32 id;                 // 0x00
    union {                 // size 0x4   every nested struct/union: size on its `{` line
        f32 timer;          //            direct members of a union: no offset
        struct {            // size 0x4
            i16 lo;         // 0x04       members of a struct in a union: absolute offsets
            i16 hi;         // 0x06  a note may follow the offset
        } halves;
    };                      // 0x04       anonymous: offset on the closing line
    u32 active : 1;         // 0x08:0     bitfields: storage unit and first bit
    u32 mode : 3;           // 0x08:1
    struct {                // size 0x2
        u8 x;               // 0x0c
    } grid[2];              // 0x0c       named: offset on the line of its identifier
    u32 tag;                // 0x10
} EXAMPLE_PC;
```

The size goes on the `{` line of the record and of every nested record (for an
array of inline records, the size of one element). A member's offset goes on
the line of its identifier, measured from the start of the outermost record;
members directly inside a union carry none. Offsets are lower-case hex,
zero-padded to the digits of `size - 1`. `layoutcheck.py --fix` rewrites the
older form, and `--convert FILE|STRUCT` writes the comments and deletes the
size and offset asserts that agree. Why a few asserts are kept is in
[docs/cleanup-audit.md](docs/cleanup-audit.md#6-layout-comments-instead-of-static_assert).

## Toolchain

The compiler is VC8 SP1 14.00.50727.762 with `/O2 /Gy /GS /MT`; the retail
Rich header lists no LTCG objects. Use VC8's own C++98/03 dialect; `.c` files
compile as C, `.cpp` files as C++. The one exception is the prebuilt libvorbis
the game links: it was compiled by VC8 RTM 14.00.50727.42, so those units use
the secondary `rtm` compiler of `config/toolchain.json`
(`tools/cc.py --toolchain rtm`, installed in `build/tools/msvc8-rtm`).

The game links the runtime statically from the Visual Studio 2005 SP1 security
update KB971090 (CRT 8.0.50727.4053), not the SP1 `libcmt.lib`/`libcpmt.lib`;
the update changed, among others, the size of `ioinfo`. `make setup` extracts
only those two libraries from the pinned update package. It also links
`dxerr9.lib` and the DirectInput data formats of the **August 2007** DirectX
SDK (the only release whose `d3dx9.lib` imports `d3dx9_35.dll`), fetched
unmodified into `build/tools/dxsdk/Lib/x86`. `tools/mapping/libmatch.py` maps
the functions of both archives in retail and records their members in
`config/library-objects.json`; `match.py` compares them like compiled sources.

```text
config/          target and tool pins, symbol map, layout and unit tables, budgets
src/nu2api/      engine, resources, rendering and Windows platform services
src/legoapi/     characters, movement, world loading, menus and gameplay
src/legogame/    the game library of The Complete Saga
src/gameapi/     objects, AI, scripts and collision
src/gamelib/, src/gameframework/, src/editor/  shared game library, framework and level editor
src/debug/       Debug-only diagnostics
lib/ogg-vorbis/  fetched adapted Ogg/Vorbis sources (DEPENDENCIES.md)
tools/           build, checks and matching (docs/tools.md)
build/           objects, executables, objdiff reports, pinned tools (ignored)
```
