# AGENTS.md

Notes for AI agents contributing to saga-pc.

## Read first

- [docs/source-rules.md](docs/source-rules.md): what source may and may not look like, and the process rules.
  Follow it exactly.
- [CONTRIBUTING.md](CONTRIBUTING.md): setup and how work lands.
- [docs/workflow.md](docs/workflow.md): the steps for one function and `make proof`.
- Before matching work: [the compiler notes](docs/compiler/README.md) and
  [the idiom catalogue](docs/compiler/idioms.md).
- [docs/tools.md](docs/tools.md): the tools. [docs/README.md](docs/README.md): every other document.

Do not rewrite other people's history. Keep notes short: git history and `matching.json` are the record, so
do not add per-function journals or checkpoint documents.

## Commits

Add yourself as co-author with one trailer at the end of every commit message, naming the model that did
the work, as the existing history does:

```
Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
```

Keep the human author as the commit author and any other co-author trailers.
