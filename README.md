# saga-pc

<!-- matching-badge -->
<img src="docs/badges/fuzzy-code-match.svg" alt="fuzzy match: 99.647%" width="194" height="28"> <img src="docs/badges/exact.svg" alt="exact match: 92.394%" width="194" height="28"><!-- /matching-badge --> [![build](https://img.shields.io/github/actions/workflow/status/opensagadev/saga-pc/build.yml?branch=main&style=for-the-badge&label=build)](https://github.com/opensagadev/saga-pc/actions/workflows/build.yml)

<!-- mapping-badge -->
<details>
<summary>What the numbers mean, and more detail</summary>

- **Fuzzy match**: how much of all the code lines up with the original, by size. A function that differs still counts for the part that matches.
- **Exact match**: how much of the code, by size, sits in functions that are byte-identical (linked libraries included). One differing instruction makes its whole function count as not exact.
- By count, **14,010 of 14,214 game functions** (98.56%) are byte-identical; 151 still differ and 53 are not written yet. The 1,588 functions of linked libraries are not counted.
- Identified: **99.99%** of the code (99.75% of it by size under real names; 490 small functions are still `fun_XXXXXXXX`), **98.99%** of the data stored in the executable (98.39% reproduced byte for byte) and **99.97%** of the zero-filled storage.
- What each number counts exactly, and every byte not yet covered: [docs/mapping/status.md](docs/mapping/status.md).

</details>
<!-- /mapping-badge -->

**saga-pc** is a matching decompilation of the GOG PC release of
*LEGO Star Wars: The Complete Saga*: C/C++ source that compiles with the original
compiler (MSVC 2005) into the same x86 code as the retail executable. Most game
code comes from the [Android decompilation](https://github.com/opensagadev/saga)
and is adapted to the PC build.

See [CONTRIBUTING.md](CONTRIBUTING.md) for setup and the workflow, and
[docs/README.md](docs/README.md) for the documentation and the tools.

`make Matching` (the default) builds the matching executable. `make Debug`
builds a separate executable with diagnostics and symbols. Both share the same
game behavior; build-kind differences are strictly diagnostics only. See
[build kinds and logging](docs/build-kinds.md).

## License

Source is distributed under [GNU GPL version 3](LICENSE). This independent
project does not distribute the original game or its assets, which remain the
property of their respective owners.

Ogg/Vorbis sources are fetched into ignored `lib/ogg-vorbis/` during the build;
see [dependency setup and provenance](DEPENDENCIES.md).
