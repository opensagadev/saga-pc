# Documentation

Start with [CONTRIBUTING.md](../CONTRIBUTING.md) (setup, build, workflow, CI rules) and, for AI agents,
[AGENTS.md](../AGENTS.md).

**Matching**

- [vc8-codegen.md](vc8-codegen.md): how VC8 allocates registers, orders code and inlines, and how to read a
  difference; read it before matching work.
- [vc8-idioms.md](vc8-idioms.md): the source idioms behind near-exact functions, with their `I` and `U`
  signatures.
- [fragile-flips.md](fragile-flips.md): the functions that move with unrelated changes, and their state.
- [tools.md](tools.md): every tool, what it does and how to run it.

**Mapping and layout**

- [mapping-status.md](mapping-status.md): what the README numbers count, and every byte they do not cover.
- [source-layout.md](source-layout.md): the original compilands, the rules that place a function in a unit,
  and the progress of the move to them.
- [data-status.md](data-status.md): how initialised data is compared, where a global is defined, and what
  differs.
- [reference-symbols.md](reference-symbols.md): the private sibling references in `build/reference/` and the
  tools that read them.

**Source rules and their state**

- [cleanup-audit.md](cleanup-audit.md): what a hand-written codebase would not have, what is left, and the
  rules for enums, flags and layout comments.
- [header-plan.md](header-plan.md): the module headers that replaced saga.h, and where a declaration goes.
- [declarations.md](declarations.md): file-scope declarations in units (declscan classes A to E).
- [cast-audit.md](cast-audit.md): the cast classes, the kept casts and what is open.
- [magic-values.md](magic-values.md): which field values are named, from what evidence, and which are still
  literal.
- [pc-names.md](pc-names.md): where a PC marker belongs in a name, and the kept names.

[DEPENDENCIES.md](../DEPENDENCIES.md) describes the fetched Ogg/Vorbis sources.
