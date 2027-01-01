# Documentation

Read the [rules for a contribution](https://github.com/opensagadev/decomp-tools/blob/main/docs/workflow.md#rules-for-a-contribution) first, and the
[source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md) before you edit `src/`.

The pages that hold for every game are in [decomp-tools](https://github.com/opensagadev/decomp-tools/blob/main/docs/README.md), and in your clone in `tools/decomp-tools/docs/`:

- [setup](https://github.com/opensagadev/decomp-tools/blob/main/docs/setup.md)
- [workflow](https://github.com/opensagadev/decomp-tools/blob/main/docs/workflow.md)
- [source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md)
- [matching a function](https://github.com/opensagadev/decomp-tools/blob/main/docs/matching.md)
- [CI checks](https://github.com/opensagadev/decomp-tools/blob/main/docs/ci-checks.md)
- [tools](https://github.com/opensagadev/decomp-tools/blob/main/docs/tools.md)
- [how a match is checked, and the numbers](https://github.com/opensagadev/decomp-tools/blob/main/docs/manifest.md)
- [compiler notes](https://github.com/opensagadev/decomp-tools/blob/main/notes/README.md): why code matches or not

This folder has what is true for this repository only:

- [game.md](game.md): what differs here: Wine, the toolchain's libraries and resources, the source tree, proving a change and the checks.
- [build-kinds.md](build-kinds.md): the Matching and Debug builds, logging, and resolving crash addresses.
- [compiler/README.md](compiler/README.md): what the compiler notes lack about this game, and the method for closing a difference.
- [../tools/README.md](../tools/README.md): the tools that only this game has.

## Codebase: how the source is written

[codebase/README.md](codebase/README.md) gives the overview.

- [cleanup.md](codebase/cleanup.md): the oddity scan, what steers code generation, and the rules for enums,
  flags and bitfields.
- [layout-comments.md](codebase/layout-comments.md): struct layouts stated in comments, and the asserts that stay.
- [headers.md](codebase/headers.md) and [declarations.md](codebase/declarations.md): module headers, where a
  declaration goes, and file-scope declarations in units.
- [units.md](codebase/units.md): the original compilands and the rules that place a function in a unit.
- [data.md](codebase/data.md): where a global is defined and how initialised data is compared.
- [casts.md](codebase/casts.md), [magic-values.md](codebase/magic-values.md), [names.md](codebase/names.md): cast
  classes, named field values, and PC markers in names.

## Mapping: what the symbol map covers

- [mapping/status.md](mapping/status.md): what the README numbers count, and how the uncovered bytes are
  classified.
- [mapping/symbols.md](mapping/symbols.md): the format and naming rules of `config/symbols.csv`.
- [mapping/reference-symbols.md](mapping/reference-symbols.md): the private sibling references in
  `build/reference/` and the tools that read them.
