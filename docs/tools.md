# Tools

Every tool is a Python script run from the repository root (`python3 tools/<folder>/<tool>.py`). Most explain
their options in their opening docstring and with `--help`; `prune_objects.py`, `debug_identity.py`
and the libraries have no `--help`. Tests are in `tools/tests/` (`make test`); not every tool has one.

Tools that need the retail executable read `res/orig/LEGOStarWarsSaga.exe`
([setup.md](setup.md#original-executable)). Tools marked *reference* need the maintainers' private material in
`build/reference/` ([reference-symbols.md](mapping/reference-symbols.md)); outside contributors cannot run them
fully.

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
- `decomp.py match`: compares functions with the original, by name, address or file. `make match FUNC=NAME`; `make diff FUNC=NAME` prints
  both listings.
- `decomp.py retail` and `decomp.py results`: write the hashes of the original's bytes (`config/retail-hashes.csv`), then
  `matching.json`, the README numbers and the badges. `make match`.
- `decomp.py manifest verify`: compares the source with those hashes, without the original. `make check`, run by CI.
- `decomp.py selfcheck`: checks that the matching tools still find a wrong byte, without the original. Run by CI.
- `decomp.py func`: one call per step of matching a function; `tools/decomp.py func --help` lists them.
- `decomp.py progress`, `decomp.py reloccheck`: what the shared matching code has to know about this game, and its check of the addresses in a function.
- `decomp.py`: runs the shared tools on this repository ([below](#toolsdecomp-tools-tools-shared-with-other-games)).
- `proof.py`: build, object identity, match, scans and tests in one verdict line. `make proof`.
- `sse_align.py`: fails when a global that an aligned SSE instruction touches is not 16-aligned. Run by `make proof`.
- `smoke.py`: starts the Debug build under Wine and checks it reaches the title screen. `make proof` with `--smoke`.
- `crash_symbols.py`: resolves Debug fault addresses offline ([build-kinds.md](build-kinds.md#debugging-crashes)).
- `decomp.py datadiff`: classifies each data difference slot by slot ([data.md](codebase/data.md)).
- `decomp.py unmapped`: classifies every byte the symbol map does not cover ([status.md](mapping/status.md)).
- `decomp.py unitmap`: rewrites `config/units.csv` when run without flags; `--progress` shows compilands in their target file.

Libraries: `lib.py` (configuration, symbol inventory), `candidate_only.py` and `data_members.py`. Reading PE and
COFF files, the exact comparison, the coverage and layout counts, the resource section and the signs of where an
original source file starts come from `tools/decomp-tools/compare/`. `tools/decomp-tools/mapped/` reads
`config/symbols.csv` and has `linkorder`, `datadiff`, `unmapped` and `unitmap`; `decomp.py` says what they need to know
about this game.

## tools/decomp-tools/: tools shared with other games

A submodule, [decomp-tools](https://github.com/opensagadev/decomp-tools), pinned to one version.
`git submodule update --init` fetches it. The commands that `make` has in every game are in its `annotated/commands.mk`; the
Makefile here adds the build. `.clang-format` and `.clang-tidy` are links into it.
Change a shared tool or a compiler note there, then commit the new version here. `python3 tools/decomp.py TOOL` runs:

- `whyline FUNCTION`: each spot where a function differs, with the source lines behind it. Start here.
- `diffclass [FUNCTION ...]`: classifies why a function differs; without a name, every function that differs, with counts.
- `fingerprint [FUNCTION ...]`: what registers and order cannot change (calls, branches, accesses, frame); groups A
  to D. Without a name, every function that differs, with counts.
- `idiomscan [FUNCTION ...]`: tags differing spots with the signatures of [the idiom catalogue](https://github.com/opensagadev/decomp-tools/blob/main/notes/idioms.md).
- `c2trace registers|slots|operands FUNCTION`: the compiler's own register, stack slot and operand order decisions
  for one function of our build; needs gdb.
- `permute FUNCTION`: random search over source mutations of one function; writes patches to `build/permute/` for
  review. Not for agents.

`vc8/setup.py` there downloads the pinned compilers, wibo, runtime update, DirectX SDK and objdiff-cli, each checked
against `vc8/toolchain.json`. `make setup` runs it. `mutate.py` and `rewrite.py` there are libraries of `permute` and `idiomfix.py`. `report/matching_diff.py` is the
Markdown report of the changes between two `matching.json` files, which CI posts on pull requests. `source/` there
also has `tidy` (clang-tidy, `make lint`), `editor` (`make editor`) and the cache of the libclang scans (`unitcache.py`, in
`SAGA_CACHE_DIR`, default `build/cache`).

### Source scans

They run the same way, `python3 tools/decomp.py SCAN`. What they allow in this repository is in `config/`
(`*-budget.json`, `*-keep.csv`) and in `SagaPc` of `tools/decomp.py`. `make check-scans` (part of `make check-source` and CI) runs them; which counts fail CI is in
[CI checks](ci-checks.md). `--list` shows the findings of each scan.

- `budget`: compares the scan counts with their limits in `config/` ([CI checks](ci-checks.md)).
- `oddscan`: oddity classes ([cleanup.md](codebase/cleanup.md)); `--magic` ranks enum and flag candidates.
- `declscan`: file-scope declarations in units, classes A to E ([declarations.md](codebase/declarations.md)).
- `castscan`: every explicit cast by the reason it is there ([casts.md](codebase/casts.md)); `--stats`.
- `literalscan`: named constants that only name their literal; `--fix` writes the literal.
- `floatlit`: floating literals longer than their shortest form; `--fix` rewrites them.
- `layoutcheck`: checks struct layout comments against the MSVC x86 layout ([layout-comments.md](codebase/layout-comments.md)).
- `standalone`: module headers that do not compile on their own; `HEADER` shows the errors.

### Source rewriters run by hand

`python3 tools/decomp.py REWRITER`. Each edits `src/`. Run `make fmt` afterwards and prove the change with `make proof`.

- `magicnames`: writes the named constants of a field at its literals ([magic-values.md](codebase/magic-values.md)).
- `sizeofnames`: writes `sizeof` where a literal is the size or count of the object it acts on; `--dry-run`.
- `rename`: renames identifiers across sources, map, tools and docs from `old,new` CSV lists; `--apply`.
- `tools/fix/unitize.py` (only here): moves the functions of a retail address range into their target file ([units.md](codebase/units.md)).

### The libraries of the original

`python3 tools/decomp.py libmatch --write` finds the functions of the C runtime and the DirectX SDK in the original and writes
their rows of `config/symbols.csv`; the `unit` column names the archive and the object (`libcmt.lib:exit.obj`). Run it again after mapping changes.

## tools/matching/: per-function matching aids

How to read a difference is in [the compiler notes](compiler/README.md). None of these changes `src/` unless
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
- `layoutscan.py`: derives the original compiland layout of `.text` ([units.md](codebase/units.md)). *Reference*.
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
