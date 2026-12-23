# saga-pc

<!-- matching-badge -->
<img src="docs/badges/functions-exact.svg" alt="functions exact: 98.326%" width="223" height="28"> <img src="docs/badges/exact.svg" alt="exact code: 90.857%" width="186" height="28"> <img src="docs/badges/fuzzy-code-match.svg" alt="fuzzy code match: 99.480%" width="232" height="28"><!-- /matching-badge --> [![build](https://img.shields.io/github/actions/workflow/status/opensagadev/saga-pc/build.yml?branch=main&style=for-the-badge&label=build)](https://github.com/opensagadev/saga-pc/actions/workflows/build.yml)

<!-- mapping-badge -->

- **13,976 of 14,214 game functions** compile to the same bytes as the original; 180 still differ and 58 are not written yet. The 1,588 functions of linked libraries are not counted.
- By code size, **90.85%** sits in byte-identical functions (linked libraries included), and **99.48%** of all code lines up with the original.
- Identified: **99.99%** of the code (99.75% of it by size under real names; 495 small functions are still `fun_XXXXXXXX`), **98.99%** of the data stored in the executable (98.39% reproduced byte for byte) and **99.97%** of the zero-filled storage.

<!-- /mapping-badge -->

What the mapping numbers count, and every byte they do not yet cover, is in
[docs/mapping/status.md](docs/mapping/status.md).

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
