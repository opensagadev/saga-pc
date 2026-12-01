---
name: saga-pc-decomp
description: Work on the saga-pc matching decompilation (MSVC 2005 PC build of LEGO Star Wars: The Complete Saga).
---

# saga-pc decompilation

Follow [AGENTS.md](../../../AGENTS.md) (rules and commit trailer) and
[CONTRIBUTING.md](../../../CONTRIBUTING.md) (setup, workflow, CI rules). Before
matching work read [docs/compiler/README.md](../../../docs/compiler/README.md) and
[docs/compiler/idioms.md](../../../docs/compiler/idioms.md);
[docs/tools.md](../../../docs/tools.md) describes every tool.

- Measure before and after every change: `make -j"$(nproc)" diff FUNC=<name>`
  for one function, `make proof` for the whole tree.
- `python3 tools/matching/whyline.py <name>` shows each differing spot with the
  source lines behind it; start there.
- `python3 tools/matching/permute2.py <name> --minutes 3` searches source
  mutations and writes a patch to `build/permute2/` for review only; apply a
  result by hand and only when it is natural source.
- Port Android bodies, then apply PC evidence: layouts, constants, ABI and
  translation-unit placement come from the PC executable.
- Keep notes short. Git history and `matching.json` are the record; do not add
  per-function journals or checkpoint documents.
