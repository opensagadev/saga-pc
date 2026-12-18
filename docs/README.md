# Documentation

[CONTRIBUTING.md](../CONTRIBUTING.md) is the entry point; AI agents also follow
[AGENTS.md](../AGENTS.md).

## Getting started

- [setup.md](setup.md): system packages, `make setup`, the retail executable you supply, the pinned toolchain
  and the repository layout.
- [build-kinds.md](build-kinds.md): the Matching and Debug builds, logging, and resolving crash addresses.
- [workflow.md](workflow.md): the steps for one function, proving a change with `make proof`, the matching
  comment on pull requests and what the README numbers measure.
- [ci-checks.md](ci-checks.md): every house rule CI enforces, with the command that checks it.
- [tools.md](tools.md): every tool, what it does and how to run it.

## Mod development plans

- [Four-player online co-op](multiplayer/README.md): prior co-op research, architecture, engine investigation, implementation milestones and automated QA for a separate PC mod.

## Compiler: why code matches or not

Read these before matching work. [compiler/README.md](compiler/README.md) is the overview and working method.

- [registers.md](compiler/registers.md): variables and temporaries, register order, address operands,
  constants in registers.
- [symbol-ids.md](compiler/symbol-ids.md) and [fragile-flips.md](compiler/fragile-flips.md): why unrelated edits
  flip a few functions, and which ones do.
- [calls-and-hooks.md](compiler/calls-and-hooks.md): registers that survive a call, and the empty debug hooks.
- [x87.md](compiler/x87.md): float operand order and other float differences.
- [instruction-order.md](compiler/instruction-order.md), [stack-frames.md](compiler/stack-frames.md),
  [inlining.md](compiler/inlining.md), [control-flow.md](compiler/control-flow.md): instruction motion, stack
  slots, inlining, and return blocks, shrink wrap and loops.
- [idioms.md](compiler/idioms.md): the catalogue of source idioms (`I` and `U` numbers) behind near-exact
  functions.

## Codebase: how the source is written

[codebase/README.md](codebase/README.md) gives the overview.

- [cleanup.md](codebase/cleanup.md): what a hand-written codebase would not have, what is left, and the rules
  for enums, flags and bitfields.
- [layout-comments.md](codebase/layout-comments.md): struct layouts stated in comments, and the asserts that stay.
- [headers.md](codebase/headers.md) and [declarations.md](codebase/declarations.md): module headers, where a
  declaration goes, and file-scope declarations in units.
- [units.md](codebase/units.md): the original compilands and the rules that place a function in a unit.
- [data.md](codebase/data.md): where a global is defined and how initialised data is compared.
- [casts.md](codebase/casts.md), [magic-values.md](codebase/magic-values.md), [names.md](codebase/names.md): cast
  classes, named field values, and PC markers in names.

## Mapping: what the symbol map covers

- [mapping/status.md](mapping/status.md): what the README numbers count, and every byte they do not cover.
- [mapping/reference-symbols.md](mapping/reference-symbols.md): the private sibling references in
  `build/reference/` and the tools that read them.

[DEPENDENCIES.md](../DEPENDENCIES.md) describes the fetched Ogg/Vorbis sources.
