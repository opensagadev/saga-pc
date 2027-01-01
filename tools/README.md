# The tools of this repository

Most tools are shared and listed in [decomp-tools](https://github.com/opensagadev/decomp-tools/blob/main/docs/tools.md); `tools/decomp-tools/decomp.py TOOL` runs them. Here are those that
only this game has.

Each is a Python script run from the repository root (`python3 tools/<folder>/<tool>.py`). Most explain
their options in their opening docstring and with `--help`; `prune_objects.py`, `debug_identity.py`
and the libraries have no `--help`. Tests are in `tools/tests/` (`make test`); not every tool has one.

Tools marked *reference* need the maintainers' private material in `build/reference/`
([reference-symbols.md](../docs/mapping/reference-symbols.md)); outside contributors cannot run them fully.

## tools/: build, checks and the matching pipeline

The Makefile, CI and `make proof` call most of these.

- `cc.py`: runs the VC8 compiler and linker under wibo (a link with a PDB and the resource compiler under Wine) and
  builds the libraries. Called by `make`.
- `resources.py`: takes the icon and the Games Explorer files from your executable and finishes the resource section of the
  linked one as the original's build did. Called by `make`.
- `decomp.py linkorder`: prints the objects in retail link order (`config/units.csv`), called by `make`.
- `prune_objects.py`: deletes objects that no current source produces. Called by `make build`.
- `debug_identity.py`: build identity of the Debug kind, including uncommitted inputs. Called by `make Debug`.
- `check.py`: project checks without the retail executable; `--objects` also checks the symbols. `make check-scans`, `make check-objects`.
- `msvcwarn.py`: counts the distinct MSVC warnings of a build. `make check-warnings`.
- `proof.py`: build, object identity, match, scans and tests in one verdict line. `make proof`.
- `sse_align.py`: fails when a global that an aligned SSE instruction touches is not 16-aligned. Run by `make proof`.
- `smoke.py`: starts the Debug build under Wine and checks it reaches the title screen. `make proof` with `--smoke`.
- `crash_symbols.py`: resolves Debug fault addresses offline ([build-kinds.md](../docs/build-kinds.md#debugging-crashes)).
- `decomp.py datadiff`: classifies each data difference slot by slot ([data.md](../docs/codebase/data.md)).
- `decomp.py unmapped`: classifies every byte the symbol map does not cover ([status.md](../docs/mapping/status.md)).
- `decomp.py unitmap`: rewrites `config/units.csv` when run without flags; `--progress` shows compilands in their target file.
- `decomp.py`: what the shared tools have to know about this repository. `tools/decomp-tools/decomp.py` runs it.

Libraries: `lib.py` (configuration, symbol inventory), `candidate_only.py` and `data_members.py`.

## The shared tools here

- What the scans allow is in `config/` (`*-budget.json`, `*-keep.csv`) and in `SagaPc` of `tools/decomp.py`. `make check-scans` (part
  of `make check-source` and CI) runs them; `--list` shows the findings of each.
- `oddscan --magic` ranks enum and flag candidates.
- The rewriters `magicnames`, `sizeofnames` and `rename` edit `src/`, and so does `tools/fix/unitize.py`, which moves the functions of a
  retail address range into their target file ([units.md](../docs/codebase/units.md)). Run `make fmt` afterwards and prove the change with
  `make proof`.
- `SAGA_CACHE_DIR` (default `build/cache`) has the cache of the libclang scans.

## tools/matching/: per-function matching aids

How to read a difference is in [the compiler notes](../docs/compiler/README.md). None of these changes `src/` unless
stated.

- `idiomfix.py`: applies one idiom's rewrite to every tagged function and keeps improvements. Changes `src/`. Not for agents.
- `callset.py`: functions that call a different set of functions than retail.
- `refscan.py`: functions whose retail and rebuilt code read different data, constants or strings.
- `loopform.py`: functions whose counted loops end in a different form on the two sides; needs a current link.
- `altbuild.py`: compiles one unit with other compiler flags and compares each function.
- `unitscore.py`: scores the functions of a few objects before and after a move, in seconds.

## tools/mapping/: symbol map, layout and porting

`--android` points at a checkout of the [Android decompilation](https://github.com/opensagadev/saga).

- `codemap.py`: names or bounds unmapped functions with one evidence class per row; `sibling` class is *reference*.
- `datasizes.py`: fills blank data sizes in the map from the compiled declarations; `--write`.
- `layoutscan.py`: derives the original compiland layout of `.text` ([units.md](../docs/codebase/units.md)). *Reference*.
- `langscan.py`: language (C or C++) of each compiland from the Rich header and common symbols.
- `refsyms.py`: compares our functions and structs with a sibling game's symbol dump. *Reference*.
- `sibling.py`: shows a function as the sibling build compiled it, next to retail and ours. *Reference*.
- `sibscan.py`: ranks non-exact functions by differences the sibling build suggests. *Reference*.
- `port.py`: drafts a PC port of an Android function; `--insert` places it in `src/`.
- `globals.py`: declares, maps and defines the globals a ported unit uses (writes `src/globals.h` and the unit).
- `typexfer.py`: parsing helpers for `port.py` and `globals.py`; its command line stops with a message.

## tools/imports/

`binkw32.def`, from which `tools/cc.py` builds the import library of the video player into `build/lib/imports/`.
Its `@` numbers are the original's import hints. The other DLLs come from the pinned SDK's own import libraries.
