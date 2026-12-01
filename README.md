# saga-pc

<!-- matching-badge -->
<img src="docs/badges/fuzzy-code-match.svg" alt="fuzzy code match: 96.708%" width="232" height="28"><!-- /matching-badge --> [![build](https://img.shields.io/github/actions/workflow/status/opensagadev/saga-pc/build.yml?branch=main&style=for-the-badge&label=build)](https://github.com/opensagadev/saga-pc/actions/workflows/build.yml)

<!-- mapping-badge -->

| Metric | Coverage&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; |
| --- | --- |
| **Code** | |
| &nbsp;&nbsp;↳ **Fuzzy match**: objdiff's fuzzy match over all original code, by size ([details](docs/mapping-status.md#what-the-readme-numbers-measure)). | <img src="docs/badges/fuzzy.svg" alt="96.708%" width="84" height="28"> |
| &nbsp;&nbsp;↳ **Exact match**: byte-identical code, with the padding after it. | <img src="docs/badges/exact.svg" alt="66.775%" width="84" height="28"> |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;↳ **Functions**: 14,208 of 15,907 functions byte-identical. | <img src="docs/badges/functions-exact.svg" alt="89.319%" width="84" height="28"> |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;↳ **Instructions**: objdiff's instruction match over the compiled functions, by size. | <img src="docs/badges/instructions.svg" alt="97.200%" width="84" height="28"> |
| &nbsp;&nbsp;↳ **Mapped**: known code, with the padding between functions (3.3%). | <img src="docs/badges/mapped-code.svg" alt="100.000%" width="92" height="28"> |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;↳ **Named**: mapped functions with real names; 0.5% are `fun_XXXXXXXX`. | <img src="docs/badges/named-code.svg" alt="99.516%" width="84" height="28"> |
| **Data** | |
| &nbsp;&nbsp;↳ **Mapped file-backed**: known data in the executable, with its padding. | <img src="docs/badges/mapped-data.svg" alt="95.726%" width="84" height="28"> |
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;↳ **Reproduced**: file-backed data we define byte-exactly ([details](docs/mapping-status.md#reproduced-data)). | <img src="docs/badges/reproduced-data.svg" alt="95.203%" width="84" height="28"> |
| &nbsp;&nbsp;↳ **Mapped zero-fill/BSS**: known zero-initialized storage. | <img src="docs/badges/mapped-bss.svg" alt="97.789%" width="84" height="28"> |

<!-- /mapping-badge -->

What the mapping numbers count, and every byte they do not yet cover, is in
[docs/mapping-status.md](docs/mapping-status.md).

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
[build kinds and logging](CONTRIBUTING.md#build-kinds-and-logging).

## License

Source is distributed under [GNU GPL version 3](LICENSE). This independent
project does not distribute the original game or its assets, which remain the
property of their respective owners.

Ogg/Vorbis sources are fetched into ignored `lib/ogg-vorbis/` during the build;
see [dependency setup and provenance](DEPENDENCIES.md).
