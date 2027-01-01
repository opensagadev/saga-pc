# saga-pc

<!-- progress -->
<img src="docs/badges/fuzzy.svg" alt="fuzzy match: 100.000%" width="202" height="28"> <img src="docs/badges/exact.svg" alt="exact match: 100.000%" width="202" height="28"> <img src="docs/badges/executable.svg" alt="whole exe match: 99.994%" width="226" height="28"> [![build](https://img.shields.io/github/actions/workflow/status/opensagadev/saga-pc/build.yml?branch=main&style=for-the-badge&label=build)](https://github.com/opensagadev/saga-pc/actions/workflows/build.yml)

<details>
<summary>What the numbers mean</summary>

- **Fuzzy match**: the share of the original's code and data, by size, that lines up with ours. A function or variable that differs counts for the part that is the same, one that is not written for nothing.
- **Exact match**: 4,381,320 of 4,381,320 bytes of code and data are in functions and variables that are the original's byte for byte, addresses included. One differing byte and the whole function or variable does not count. Code alone: 100.00%, data alone: 100.00%.
- **Whole exe match**: 5,111,458 of 5,111,776 bytes of the linked program are the same as the original's at the same place in the file. Only the four fields that say when it was linked are left out: the two time stamps, the checksum and the identity of the PDB file.
- **Functions**: 16,005 of 16,005 are exact. 1,455 of them are from the libraries that the original is linked with, such as the C runtime; 1,455 of those are exact.
- Not counted are the bytes that only align the next function or variable, and the tables that the linker makes.

</details>
<!-- /progress -->

**saga-pc** is a matching decompilation of the GOG PC release of
*LEGO Star Wars: The Complete Saga*: C/C++ source that compiles with the original
compiler (MSVC 2005) into the same x86 code as the retail executable. Most game
code comes from the [Android decompilation](https://github.com/opensagadev/saga)
and is adapted to the PC build.

## Quick start

```sh
git submodule update --init                  # the tools our decompilations share
make setup                                   # pinned compilers, SDK libraries, Python packages (no game files needed)
. .venv/bin/activate
make                                         # build the matching executable
mkdir -p res/orig
cp /path/to/LEGOStarWarsSaga.exe res/orig/   # your copy of the original executable (res/README.md)
make match FUNC=NuRand                       # compare one function
make proof                                   # build, comparison, scans and tests in one verdict
```

The system packages are listed in [setup](https://github.com/opensagadev/decomp-tools/blob/main/docs/setup.md) and [game.md](docs/game.md).

`make Matching` (the default) builds the matching executable. `make Debug`
builds a separate executable with diagnostics and symbols. Both share the same
game behavior; build-kind differences are strictly diagnostics only. See
[build kinds and logging](docs/build-kinds.md).

## Contributing

Read the [rules for a contribution](https://github.com/opensagadev/decomp-tools/blob/main/docs/workflow.md#rules-for-a-contribution) and the
[source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md) before your first change. They also apply to AI agents.
All other pages are listed in [docs/README.md](docs/README.md).

## License

Source is distributed under [GNU GPL version 3](LICENSE). This independent
project does not distribute the original game or its assets, which remain the
property of their respective owners.

The Ogg and Vorbis sources are fetched into the ignored `src/lib/` during the build;
see [where they come from](docs/game.md#ogg-and-vorbis).
