# Contributing

saga-pc reconstructs the GOG PC executable of *LEGO Star Wars: The Complete
Saga* with the original compiler, MSVC 2005 (VC8), and compares each function
against the retail binary. Most game code is ported from the
[Android decompilation](https://github.com/opensagadev/saga).

## Quick start

```sh
make setup                                        # pinned compilers, SDK libraries and objdiff (no game files needed)
make -j"$(nproc)"                                 # build the matching executable
cp /path/to/LEGOStarWarsSaga.exe res/orig/        # your copy of the retail executable, for matching
make -j"$(nproc)" diff FUNC=NuRand                # compare one function
make proof                                        # build, object identity, match, scans and tests: one verdict
```

The system packages and the details are in [setup and toolchain](docs/setup.md);
the Debug build and its logs in [build kinds and logging](docs/build-kinds.md).

## How work lands

- Work on a branch and open a pull request; never push to `main`.
- Commit the `matching.json`, `config/functions-open.csv`, README badges and
  `docs/badges/` that `make proof` or `make match` wrote. A bot comments the
  matching changes on every pull request.
- CI builds both build kinds, runs the scans and tool tests, and lints the
  sources.

The steps for one function, proving a change and what the numbers mean are in
[the workflow](docs/workflow.md); the rules CI enforces are in
[CI checks](docs/ci-checks.md).

## Rules

[docs/source-rules.md](docs/source-rules.md) says what source may and may not
look like. Read it before your first change.

## Where to read next

[docs/README.md](docs/README.md) lists every document by topic:
[the compiler notes](https://github.com/opensagadev/decomp-tools/blob/main/notes/README.md) before matching work,
[the codebase rules](docs/codebase/README.md) before cleanup work, and
[the tools](docs/tools.md). AI agents start at [AGENTS.md](AGENTS.md).
