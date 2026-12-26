# Documentation

[The README](../README.md) is the entry point. The rules for a contribution, by people and AI agents alike, are in
[workflow.md](workflow.md#rules-for-a-contribution); for matching there is also
[the matching skill](../.claude/skills/saga-pc-decomp/SKILL.md). [source-rules.md](source-rules.md) owns the
rules for how source is written.

## Getting started

- [setup.md](setup.md): system packages, `make setup`, the retail executable you supply, the pinned toolchain,
  the repository layout and the fetched Ogg/Vorbis sources.
- [build-kinds.md](build-kinds.md): the Matching and Debug builds, logging, and resolving crash addresses.
- [workflow.md](workflow.md): the steps for one function, proving a change with `make proof`, the matching
  comment on pull requests and what the README numbers measure.
- [ci-checks.md](ci-checks.md): every house rule CI enforces, with the command that checks it.
- [tools.md](tools.md): the tools, what each does and when to use it.

## Compiler: why code matches or not

Read these before matching work. They are shared with other games built with the same compiler: the pages are in
`tools/decomp-tools/notes/`, with [an overview and the working method](https://github.com/opensagadev/decomp-tools/blob/main/notes/README.md).
[compiler/README.md](compiler/README.md) adds what is true for this game only.

- [registers.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/registers.md): variables and temporaries, register order, address operands,
  constants in registers.
- [symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md): why unrelated edits flip a few functions.
- [calls-and-hooks.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/calls-and-hooks.md): registers that survive a call, and the empty debug hooks.
- [x87.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/x87.md): float operand order and other float differences.
- [instruction-order.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/instruction-order.md), [stack-frames.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/stack-frames.md),
  [inlining.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/inlining.md), [control-flow.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/control-flow.md): instruction motion, stack
  slots, inlining, and return blocks, shrink wrap and loops.
- [idioms.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/idioms.md): the catalogue of source idioms (`I` and `U` numbers) behind near-exact
  functions.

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
