# Tools

Every tool is a Python script run from the repository root (`python3 tools/<folder>/<tool>.py`); each one
prints its own options with `--help`, and most explain themselves in their opening docstring. The tests of
all of them are in `tools/tests/` (`make test`). Tools that need the original executable read it from
`res/` (see [setup.md](setup.md#original-executable)); tools that need a private reference
dump read it from `build/reference/` and print a notice without it.

## tools/: build, checks and the matching pipeline

The Makefile, CI and `make proof` call these.

| tool | what it does | typical command | writes |
|---|---|---|---|
| `setup.py` | Downloads and verifies the pinned compilers (VC8 SP1, VC8 RTM for libvorbis), the runtime library update, the PDB helpers, the DirectX SDK libraries and objdiff-cli. `--compiler-only` skips the rest, `--archive` and `--runtime-package` take files you already have. | `make setup` | `build/tools/` |
| `dependencies.py` | Fetches the pinned Ogg/Vorbis archive and materializes its files ([DEPENDENCIES.md](../DEPENDENCIES.md)); `--offline` and `--archive` for a disconnected checkout. | `make dependencies` | `lib/ogg-vorbis/`, `lib/.cache/` |
| `cc.py` | Runs the VC8 compiler and linker under Wine and builds the import libraries from `tools/imports/*.def`; records each compile's warnings next to its object. | called by `make` | objects, `<object>.warnings`, the executables |
| `linkorder.py` | Prints the objects in retail link order (`config/units.csv`). | called by `make` | nothing |
| `prune_objects.py` | Deletes objects no current source produces. | called by `make build` | removes files under the object directory |
| `debug_identity.py` | Build identity of the Debug kind, including uncommitted inputs. | called by `make Debug` | nothing |
| `check.py` | Project checks without the retail executable: config, symbol map, headers (`make check-core`); `--objects` checks that every compiled definition is mapped or candidate-only (`make check-objects`); `--format`, `--format-fix` and `--tidy` are `make lint` and `make format`; `--editor` prepares editor inputs; `--inspect` inspects the retail executable. | `make check-objects` | `build/lint/`, `build/editor/` |
| `lintcache.py` | Pass cache of `make lint`: a clang-tidy or format pass is reused while every input it read is unchanged. | (library) | `build/lint/` |
| `msvcwarn.py` | Counts the distinct MSVC warnings of a build against `config/warning-budget.json`. | `make check-warnings`, `make lower-warning-budget` | `build/warnings.json`, `build/Debug/warnings.json` |
| `match.py` | Compares every mapped function and data symbol with retail (exact bytes and objdiff). `--update` rewrites the report and the README badges, `--function NAME` shows one function. | `make match`, `make diff FUNC=NuRand` | `matching.json`, `README.md` badges, `docs/badges/*.svg`, `build/objdiff/` |
| `matching_diff.py` | Markdown report of the per-function matching changes between two `matching.json` files; the pull request workflow posts it. | `python3 tools/matching_diff.py OLD.json NEW.json` | standard output |
| `diffclass.py` | Classifies why a function differs (`operands`, `registers`, `stack`, `reordered`, `structural`, ...) for `matching.json`; run alone it summarises the classes. | `python3 tools/diffclass.py` | nothing |
| `idiomscan.py` | Tags each differing spot with the idiom signatures of [the idiom catalogue](compiler/idioms.md); `--list` prints the near-exact work queue. | `python3 tools/idiomscan.py --list`, `python3 tools/idiomscan.py NuStrToL` | nothing (`--save` writes a scan) |
| `datadiff.py` | Classifies each data difference slot by slot ([data.md](codebase/data.md)). | `python3 tools/datadiff.py --symbol MenuInfo --slots` | `--json FILE` |
| `unmapped.py` | Classifies every unmapped byte of the executable; `--write KIND` adds provable map rows, `--markdown` gives the table of [status.md](mapping/status.md). | `python3 tools/unmapped.py` | `config/symbols.csv` with `--write` |
| `unitmap.py` | Builds `config/units.csv` (one row per retail compiland) from `config/layout-target.csv` and measures our sources against it; `--progress` shows how many compilands are in their target file. | `python3 tools/unitmap.py --progress` | `config/units.csv` |
| `proof.py` | Builds, compares every object with the last proven build, runs the match only when an object changed, the scans, the tests and `sse_align.py`, and prints one verdict line. `--smoke` adds `smoke.py`. | `make proof` | `build/proof/`, `matching.json` |
| `sse_align.py` | Fails when a global that an aligned SSE instruction touches is not 16-aligned in the link or not declared `__declspec(align(16))`. | `python3 tools/sse_align.py --list` | nothing |
| `smoke.py` | Starts the Debug build under Wine and checks that it reaches the title screen without a fault record. Skips without game data, a display or Wine. | `python3 tools/proof.py --smoke` | `build/smoke/`, `build/log/` |
| `crash_symbols.py` | Resolves Debug fault addresses offline with the exact build's linker map ([build-kinds.md](build-kinds.md#debugging-crashes)). | `python3 tools/crash_symbols.py resolve ...` | the manifest given to `capture` |

Libraries used by the tools above: `lib.py` (project configuration, symbol inventory, file verification),
`binary.py` (PE and COFF reading, relocation and exact comparison), `candidate_only.py`
(`config/candidate-only.json`), `data_members.py` (named data-member comparisons for `match.py`) and
`unitcache.py` (per-unit cache of the libclang scans, shared by worktrees in `SAGA_CACHE_DIR`, default
`build/cache`).

## tools/scan/: counts held to budgets

`make check-scans` (part of `make check-core` and CI) runs each scan with `--check`. A count above its
budget in `config/` fails; `--write-budget` lowers the budget after you removed findings. `--list` shows the
findings.

| tool | what it counts | typical command | budget |
|---|---|---|---|
| `budget.py` | `--guard` fails when a budget file went up against the merge base with `origin/main`, unless `config/budget-raises.txt` has a reviewed line for it. | `python3 tools/scan/budget.py --guard` | all |
| `oddscan.py` | Textual oddity classes ([cleanup.md](codebase/cleanup.md)): pragmas, steering keywords, address names, magic numbers, layout asserts, other-platform names and more. `--magic` ranks enum and flag candidates. | `python3 tools/scan/oddscan.py --list --class noinline` | `oddscan-budget.json` |
| `declscan.py` | File-scope prototypes and `extern`s in units, classes A to E ([declarations.md](codebase/declarations.md)); `--fix` deletes class A. | `python3 tools/scan/declscan.py --list --classes D` | `declscan-budget.json` |
| `castscan.py` | Every explicit cast, by the reason it is there ([casts.md](codebase/casts.md)); `--fix` removes redundant ones. | `python3 tools/scan/castscan.py --stats` | `castscan-budget.json` |
| `literalscan.py` | Named constants that only name their literal; `--fix` writes the literal at each use. | `python3 tools/scan/literalscan.py --list` | `literalscan-budget.json` |
| `floatlit.py` | Floating literals longer than their shortest form; `--fix` rewrites them. | `python3 tools/scan/floatlit.py --list` | none (must be zero) |
| `layoutcheck.py` | Checks struct layout comments against the MSVC x86 layout; `--fix` rewrites the old form, `--convert` turns asserts into comments. | `python3 tools/scan/layoutcheck.py` | none |
| `standalone.py` | Module headers that do not compile on their own; `HEADER` shows the errors, `--vc8 HEADER` compiles with VC8. | `python3 tools/scan/standalone.py --list` | `standalone-budget.json` |

## tools/fix/: source rewriters run by hand

Each one edits `src/` (and the config it affects). Run `make format` afterwards and prove the change with
`make proof`.

| tool | what it does | typical command | writes |
|---|---|---|---|
| `magicnames.py` | Writes the named constants of a field at every literal of that field, also through locals and parameters that carry it ([magic-values.md](codebase/magic-values.md)). | `python3 tools/fix/magicnames.py area_data_s.flags --names AREAFLAG_ --dry-run` | `src/` |
| `sizeofnames.py` | Writes `sizeof(x)`, `sizeof(T)` or `sizeof(a) / sizeof(a[0])` where a literal is the size or count of the object it acts on. | `python3 tools/fix/sizeofnames.py --dry-run` | `src/` |
| `onedecl.py` | Splits declarations with several declarators. | `python3 tools/fix/onedecl.py --fix` | `src/` |
| `rename.py` | Renames identifiers across sources, symbol map, tools and docs from CSV lists (`old,new`). | `python3 tools/fix/rename.py --apply LIST.csv` | `src/`, `config/`, docs |
| `selfcontain.py` | Makes module headers compile on their own: forward declarations, includes from use, type moves (`--move`). | `python3 tools/fix/selfcontain.py --dry-run` | `src/` |
| `unitize.py` | Moves every function of a retail address range into its target file in retail order; `fixconfig` re-keys config owners. | `python3 tools/fix/unitize.py plan 0x553700` | `src/`, `config/*.json`, `Makefile` paths |

## tools/matching/: per-function matching aids

How to read a difference and what to change is in [the compiler notes](compiler/README.md) and
[the idiom catalogue](compiler/idioms.md). None of these tools changes `src/` unless stated.

| tool | what it does | typical command | writes |
|---|---|---|---|
| `whyline.py` | Shows each spot where a function differs from retail, with the source lines behind it (recompiles the unit with an assembly listing). Start here. | `python3 tools/matching/whyline.py StartJump` | `build/tools-local/whyline/` |
| `permute2.py` | Randomised search over source mutations of one function (`mutate.py`), compiled as a reduced unit; an exact find is verified in the full unit and minimised. Review each patch by eye and apply only natural source. | `python3 tools/matching/permute2.py ResetStreaks --minutes 3` | `build/permute2/<name>.patch`, `build/permute2/journal.jsonl` |
| `mutate.py` | The mutation rules of `permute2.py`, each marked safe or not and natural or not. | (library) | |
| `reduced.py` | Reduced translation units: the target function and what it can inline, other bodies cut to prototypes. | (used by `permute2.py`) | `build/tools-local/reduced/` |
| `idiomfix.py` | Applies the mechanical rewrites of one idiom to every function tagged with it and keeps only improvements. Changes `src/`. | `python3 tools/matching/idiomfix.py I20 --only NuStrToL` | `src/`, `build/tools-local/idiomfix.log` |
| `rewrite.py` | Source-shape rewrites located with libclang, used by `idiomfix.py`. | (library) | |
| `callset.py` | Functions that call a different set of functions than retail ("retail calls X, we call Y"). | `python3 tools/matching/callset.py --unit src/legogame/move.cpp` | `--json FILE` |
| `refscan.py` | Differing functions whose retail and rebuilt code read different globals, constants or strings (`--imm`: immediates). | `python3 tools/matching/refscan.py src/legogame/ \| sort -rn` | nothing |
| `altbuild.py` | Compiles one unit with other compiler flags (`-/GS` drops one, `--cxx` compiles C as C++) and compares each function. | `python3 tools/matching/altbuild.py src/nu2api/numaths.c --cxx` | nothing in `build/obj` |
| `unitscore.py` | Scores the functions of a few objects before and after a move, in seconds. | `python3 tools/matching/unitscore.py compare before.json after.json --range 0x553700` | the snapshot files |
| `check_compiler_witnesses.py` | Compares ten selected native function objects with retail, with negative controls; `--capture-inputs` seals the inputs, `--expected-inputs` checks against the seal. | `python3 tools/matching/check_compiler_witnesses.py --object-root build/obj --source-root . --expected-inputs SEAL` | `--output FILE` |
| `check_coff_regions.py` | Audits complete COFF comparison regions between two builds before a new data definition or layout is accepted (exit 1: regression, 2: unresolved). | `python3 tools/matching/check_coff_regions.py --baseline old/obj --candidate build/obj --symbols config/symbols.csv --summary-only` | `--output FILE` |

## tools/mapping/: symbol map, layout and porting

These fill `config/symbols.csv` and the layout tables, or draft ports from the
[Android decompilation](https://github.com/opensagadev/saga) (`--android` points at a checkout).

| tool | what it does | typical command | writes |
|---|---|---|---|
| `callmap.py` | Names unmapped retail functions by aligning Android call sites with retail call targets. Alternate with `calleemap.py` until neither finds anything. | `python3 tools/mapping/callmap.py --android ../saga --write` | `config/symbols.csv` |
| `calleemap.py` | Names an unmapped function by the mapped functions, globals and strings it references. | `python3 tools/mapping/calleemap.py --android ../saga --write` | `config/symbols.csv` |
| `relocmap.py` | Names unmapped references of compiled functions by aligning them with retail operands. | `python3 tools/mapping/relocmap.py --write` | `config/symbols.csv` |
| `codemap.py` | Names or bounds every unmapped function `unmapped.py` decodes, with one evidence class per row (`copy`, `compiler`, `sibling`, `extent`). | `python3 tools/mapping/codemap.py --write --only copy` | `config/symbols.csv`, `config/code-evidence.csv` |
| `libmatch.py` | Identifies statically linked runtime and DirectX SDK functions in retail; rerun after mapping changes. | `python3 tools/mapping/libmatch.py --write` | `config/symbols.csv`, `config/library-objects.json` |
| `datasizes.py` | Fills blank data sizes in the map from the compiled declarations. | `python3 tools/mapping/datasizes.py --write` | `config/symbols.csv` |
| `discover_missing.py` | Read-only, bounded discovery of what selected retail functions reach and what our objects lack; options add call, storage and immediate inventories. | `python3 tools/mapping/discover_missing.py --root _AnimPlaying --depth 1 --output build/missing-code.json` | `--output FILE` |
| `layoutscan.py` | Derives the original compiland layout of `.text` ([units.md](codebase/units.md)). | `python3 tools/mapping/layoutscan.py --batman build/reference/batman-mac --write` | `config/layout-target.csv` |
| `langscan.py` | Language (C or C++) of each compiland from the Rich header and common symbols. | `python3 tools/mapping/langscan.py` | `config/layout-target.csv` with `--apply` |
| `refsyms.py` | Compares our functions and structs with the private PS2 symbol dump ([reference-symbols.md](mapping/reference-symbols.md)). | `python3 tools/mapping/refsyms.py NuAllocFPar` | nothing |
| `sibling.py` | Shows a function as the private sibling build compiled it, next to retail and ours. | `python3 tools/mapping/sibling.py NuPortalWhichRoom --summary` | nothing |
| `sibscan.py` | Ranks non-exact functions by differences the sibling build suggests; `--all --names` proposes original names. | `python3 tools/mapping/sibscan.py --detector calls` | `--names FILE` |
| `port.py` | Drafts a PC port of an Android function with PC types and field offsets; `--insert` places it after its address neighbour. | `python3 tools/mapping/port.py Batarang_GetSightInfo --android ../saga` | `src/` with `--insert` |
| `globals.py` | Makes a ported unit compile and link: declares the globals it uses, infers their retail addresses and defines them with their retail values. | `python3 tools/mapping/globals.py src/legogame/panel.cpp --android ../saga` | `src/globals.h`, `src/data.cpp`, `config/symbols.csv` |
| `typexfer.py` | Transferred named struct fields from Android structs into opaque padding. Paused: it stops with a message until it learns the module headers. | | |

## tools/imports/

`*.def` files from which `tools/cc.py` builds the import libraries of `binkw32`, `d3d9`, `d3dx9_35`,
`dinput8`, `dsound` and `xinput1_3` into `build/lib/imports/`.
