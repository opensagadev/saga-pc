# The tools of this repository

Most tools are shared and listed in [decomp-tools](https://github.com/opensagadev/decomp-tools/blob/main/docs/tools.md); `tools/decomp-tools/decomp.py TOOL` runs them. Here are those that
only this game has.

Each is a Python script run from the repository root (`python3 tools/<folder>/<tool>.py`). Most explain
their options in their opening docstring and with `--help`; `debug_build.py`, `debug_identity.py`
and the libraries have no `--help`. Tests are in `tools/tests/` (`make test`); not every tool has one.

## tools/: build, checks and the matching pipeline

`make` and CI call most of these.

- `extra.mk`: the `make` targets that only this game has.
- `debug_build.py`: what the Debug build links besides its own sources: the log with its build identity, and the helper that copies
  the program's output. Called by `make Debug`.
- `debug_identity.py`: build identity of the Debug kind, including uncommitted inputs. Called by `make Debug`.
- `check.py`: project checks without the retail executable; `--objects` also checks the symbols. `make check-scans`, `make check-objects`.
- `msvcwarn.py`: compiles, and holds the distinct MSVC warnings to a budget. `make check-warnings`.
- `sse_align.py`: fails when a global that an aligned SSE instruction touches is not 16-aligned. `make check-objects`.
- `smoke.py`: starts the Debug build under Wine and checks it reaches the title screen. `make smoke`.
- `crash_symbols.py`: resolves Debug fault addresses offline ([build-kinds.md](../docs/build-kinds.md#debugging-crashes)).
- `decomp.py datadiff`: classifies each data difference slot by slot ([data.md](../docs/codebase/data.md)).
- `decomp.py unmapped`: classifies every byte the symbol map does not cover ([status.md](../docs/mapping/status.md)).
- `decomp.py unitmap --progress`: shows compilands in their target file. `mapping/layoutscan.py --units` rewrites `config/units.csv`.
- `settings.py`: what the shared tools have to know about this repository.

Libraries: `lib.py` (configuration, symbol inventory), `candidate_only.py` and `data_members.py`.

## The shared tools here

- What the scans allow is in `config/` (`*-budget.json`, `*-keep.csv`) and in `tools/settings.py`. `make check-scans` (part
  of `make check-source` and CI) runs them; `--list` shows the findings of each.
- `oddscan --magic` ranks enum and flag candidates.
- The rewriters `magicnames`, `sizeofnames` and `rename` edit `src/`. Run `make fmt` afterwards and prove the change with `make proof`.
- `DECOMP_CACHE_DIR` (default `build/cache`) has the cache of the libclang scans.

## tools/mapping/: the original's source files

- `layoutscan.py`: derives the original compiland layout of `.text` ([units.md](../docs/codebase/units.md)). It needs the map of
  another build in `build/reference/`, which is not in the repository.
- `langscan.py`: language (C or C++) of each compiland from the Rich header and common symbols.

## tools/imports/

`binkw32.def`, from which the link makes the import library of the video player.
Its `@` numbers are the original's import hints. The other DLLs come from the pinned SDK's own import libraries.
