# Contributing

saga-pc reconstructs the GOG PC executable of *LEGO Star Wars: The Complete
Saga* with the original compiler, MSVC 2005 (VC8), and compares each function
against the retail binary. Most game code is ported from the
[Android decompilation](https://github.com/opensagadev/saga).

## Quick start

```sh
make setup                                   # pinned compilers, SDK libraries and objdiff (no game files needed)
make -j"$(nproc)"                            # build the matching executable
cp /path/to/LEGOStarWarsSaga.exe res/        # your copy of the retail executable, for matching
make -j"$(nproc)" diff FUNC=NuRand           # compare one function
make proof                                   # build, object identity, match, scans and tests: one verdict
```

The system packages and the details are in [setup and toolchain](docs/setup.md);
the Debug build and its logs in [build kinds and logging](docs/build-kinds.md).

## How work lands

- Never push to `main`. Work on a branch and open a pull request; other people
  work on this repository too.
- Commit the `matching.json`, README badges and `docs/badges/` that
  `make proof` or `make match` wrote. A bot comments the matching changes on
  every pull request.
- CI builds both build kinds, runs the scans and tool tests, and lints the
  sources.

The steps for one function, proving a change and what the numbers mean are in
[the workflow](docs/workflow.md); the rules CI enforces are in
[CI checks](docs/ci-checks.md).

## Rules in short

- Source should look like the original and compile to identical code. Find
  out why a function differs; do not game the compiler or the metrics.
- No `goto`, branch hints or other constructs the original plausibly did
  not have. Extra locals (parameter copies, values read into a local first)
  are ordinary source and need no marker. Unavoidable unnatural source carries a
  `// MATCH-EXCEPTION:` comment that says why.
- Never write `// clang-format off`; leave an over-long line as it is.
- No third-party precompiled files in the repository.

## Where to read next

[docs/README.md](docs/README.md) lists every document by topic:
[the compiler notes](docs/compiler/README.md) before matching work,
[the codebase rules](docs/codebase/README.md) before cleanup work, and
[the tools](docs/tools.md). AI agents also follow [AGENTS.md](AGENTS.md).
