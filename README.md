# saga-pc

<!-- matching-badge -->
<img src="docs/badges/fuzzy-code-match.svg" alt="fuzzy match: 100.000%" width="202" height="28"> <img src="docs/badges/exact.svg" alt="exact match: 100.000%" width="202" height="28"> <img src="docs/badges/executable.svg" alt="whole exe match: 81.475%" width="226" height="28"><!-- /matching-badge --> [![build](https://img.shields.io/github/actions/workflow/status/opensagadev/saga-pc/build.yml?branch=main&style=for-the-badge&label=build)](https://github.com/opensagadev/saga-pc/actions/workflows/build.yml)

<!-- mapping-badge -->
<details>
<summary>What the numbers mean, and more detail</summary>

**The badges**

- *Fuzzy match*: the share of all code, by size, that lines up with the original. A function that differs counts for the part that matches.
- *Exact match*: the share of all code, by size, in byte-identical functions (linked libraries included). One differing instruction makes a whole function not exact.
- *Whole exe match*: the share of the whole executable file that is the same as the original, byte for byte at the same place. An address inside the code counts as different until the code or data it points to stands where the original has it. Only the time of the build is left out.

**Functions**

- **14,195 of 14,195** game functions are byte-identical (100.00%)
- 1,611 library functions are not counted

**Identified in the executable**

- Code: **100.00%** (99.79% by size under real names, 416 small functions still `fun_XXXXXXXX`)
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

## Quick start

```sh
make setup                                   # pinned compilers, SDK libraries and objdiff (no game files needed)
make                                         # build the matching executable
mkdir -p res/orig
cp /path/to/LEGOStarWarsSaga.exe res/orig/   # your copy of the original executable (res/README.md)
make match FUNC=NuRand                       # compare one function
make proof                                   # build, comparison, scans and tests in one verdict
```

The system packages are listed in [setup and toolchain](docs/setup.md).

`make Matching` (the default) builds the matching executable. `make Debug`
builds a separate executable with diagnostics and symbols. Both share the same
game behavior; build-kind differences are strictly diagnostics only. See
[build kinds and logging](docs/build-kinds.md).

## Contributing

Read the [rules for a contribution](docs/workflow.md#rules-for-a-contribution) and the
[source rules](docs/source-rules.md) before your first change. They also apply to AI agents.
All other pages are listed in [docs/README.md](docs/README.md).

## License

Source is distributed under [GNU GPL version 3](LICENSE). This independent
project does not distribute the original game or its assets, which remain the
property of their respective owners.

Ogg/Vorbis sources are fetched into ignored `lib/ogg-vorbis/` during the build;
see [where they come from](docs/setup.md#ogg-and-vorbis).
