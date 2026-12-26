# saga-pc

<!-- matching-badge -->
<img src="docs/badges/fuzzy-code-match.svg" alt="fuzzy match: 100.000%" width="202" height="28"> <img src="docs/badges/exact.svg" alt="exact match: 100.000%" width="202" height="28"> <img src="docs/badges/layout.svg" alt="layout match: 96.058%" width="202" height="28"><!-- /matching-badge --> [![build](https://img.shields.io/github/actions/workflow/status/opensagadev/saga-pc/build.yml?branch=main&style=for-the-badge&label=build)](https://github.com/opensagadev/saga-pc/actions/workflows/build.yml)

<!-- mapping-badge -->
<details>
<summary>What the numbers mean, and more detail</summary>

**The badges**

- *Fuzzy match*: the share of all code, by size, that lines up with the original. A function that differs counts for the part that matches.
- *Exact match*: the share of all code, by size, in byte-identical functions (linked libraries included). One differing instruction makes a whole function not exact.
- *Layout match*: the share of all functions, by count, that are followed by the same function, at the same distance, as in the original. At 100% all code stands where the original has it.

**Functions**

- **14,196 of 14,196** game functions are byte-identical (100.00%)
- 1,611 library functions are not counted

**Identified in the executable**

- Code: **100.00%** (99.78% by size under real names, 433 small functions still `fun_XXXXXXXX`)
- Data in the file: **99.99%** (99.99% byte for byte)
- Zero-filled storage: **99.99%**

How each number is counted, and every byte not yet covered: [docs/mapping/status.md](docs/mapping/status.md).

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
