# Setup and toolchain

## Setup

Linux x86-64 with Python 3.11+, GNU Make, Git, LLVM's
`llvm-dlltool`, 7-Zip (`7zz` or `7z`) and clang-format/clang-tidy 18. On
Ubuntu 24.04:

```sh
sudo apt-get update
sudo apt-get install --no-install-recommends \
    ca-certificates git make python3 clang-format-18 clang-tidy-18 llvm llvm-18 7zip
python3 -m pip install capstone==5.0.9 pefile==2024.8.26   # the build, match, per-function tools, tests
python3 -m pip install libclang==18.1.1  # the scans of make check-core, permute
sudo apt-get install --no-install-recommends gdb  # tools/decomp.py c2trace only
make setup                              # pinned compilers, wibo, runtime update, DirectX SDK, objdiff-cli
make check-source
make -j"$(nproc)" build check-objects
```

`make setup` downloads every pinned input and verifies its SHA-256, and it
materializes the adapted Ogg/Vorbis sources in the ignored `src/lib/ogg-vorbis/`
([where they come from](#ogg-and-vorbis)).
The pins and the installer are shared with other games:
[`vc8/toolchain.json` and `vc8/setup.py`](https://github.com/opensagadev/decomp-tools/tree/main/vc8) in
`tools/decomp-tools`. `python3 tools/decomp-tools/vc8/setup.py build/tools PART...` installs single parts.

The compiler and the linker run in [wibo](https://github.com/decompals/wibo),
which `make setup` installs. Install Wine too for what wibo cannot do: PDB files,
the resource section, running the game, and the few tests that `make test` skips without it.

```sh
sudo dpkg --add-architecture i386 && sudo apt-get update
sudo apt-get install --no-install-recommends wine wine64 wine32:i386 winbind
```

Without Wine every link leaves the PDB out, as in CI: `mspdb80.dll` sends the PDB
to a server process (`mspdbsrv.exe`) by RPC, where wibo 1.3.0 crashes. In Wine 9
that server needs `ntlm_auth` (the `winbind` package).
The resource compiler `rc.exe` calls `CharNextW`, which wibo 1.3.0 does not have,
so without Wine the executable has no resource section either.

Set `SAGA_CLANG_PYTHON` to an interpreter whose libclang is the pinned 18 when
the default one has another. The libclang tools run 4 workers of about 1 GB
each by default (`SAGA_CLANG_JOBS` or `--jobs` changes it).

## Original executable

Put your own `LEGOStarWarsSaga.exe` at `res/orig/LEGOStarWarsSaga.exe` (a symlink works;
[res/README.md](../res/README.md) lists all game files and their hashes); the tools read it from there (`config/project.json`). The supported
file is 5,111,808 bytes with SHA-256
`239f6c09b73e5764ced7469f158b621ff34c9984b5b0a850fe77248add259113`.
Never commit original game files, assets, compiler binaries, SDK files or
extracted objects. Private reference material (symbol dumps of sibling
builds) stays untracked in `build/reference/`.

## Toolchain

The compiler is VC8 SP1 14.00.50727.762 with `/O2 /Gy /GS /MT`; the retail
Rich header lists no LTCG objects. Use VC8's own C++98/03 dialect; `.c` files
compile as C, `.cpp` files as C++. The one exception is the prebuilt libvorbis
the game links: it was compiled by VC8 RTM 14.00.50727.42, so those units use
the second pinned compiler, `msvc8-rtm`
(`tools/cc.py --toolchain rtm`, installed in `build/tools/msvc8-rtm`).

The game links the runtime statically from the Visual Studio 2005 SP1 security
update KB971090 (CRT 8.0.50727.4053), not the SP1 `libcmt.lib`/`libcpmt.lib`;
the update changed, among others, the size of `ioinfo`. `make setup` extracts
only those two libraries from the pinned update package. It also links
`dxerr9.lib` and the DirectInput data formats of the **August 2007** DirectX
SDK (the only release whose `d3dx9.lib` imports `d3dx9_35.dll`), fetched
unmodified into `build/tools/dxsdk/Lib/x86`. `tools/decomp.py libmatch --write`
maps the functions of both archives in retail; the `unit` column of their rows in `config/symbols.csv` names the archive and
the object. They are compared like compiled sources.

The icon, the box picture and the Games Explorer texts are not ours to publish, so the build takes them from your
executable (`tools/resources.py`, into `build/resources/`) and compiles `src/resources/saga.rc` with the SDK's resource
compiler. The finished resource section is equal to the original's byte by byte. Without the original
executable or without Wine the build works and leaves the resources out; `make SAMPLE_RESOURCES=1` puts blank files of the same
sizes in their place, so the section keeps its size and layout.

```text
config/          target, symbol map, layout and unit tables, scan limits
src/nu2api/      engine, resources, rendering and Windows platform services
src/legoapi/     characters, movement, world loading, menus and gameplay
src/legogame/    the game library of The Complete Saga
src/gameapi/     objects, AI, scripts and collision
src/gamelib/, src/gameframework/, src/editor/  shared game library, framework and level editor
src/debug/       Debug-only diagnostics
src/externals/   the native Bink ABI declarations
src/resources/   resource script and manifest
src/MechInputTouch/  the packet types of the per-frame thing processing
src/lib/ogg-vorbis/  fetched adapted Ogg/Vorbis sources (below)
tools/           build, checks and matching (docs/tools.md)
build/           objects, executables, pinned tools (ignored)
```

## Ogg and Vorbis

The Ogg and Vorbis sources are not tracked here. `tools/dependencies.py` (`make dependencies`, and part of
`make setup` and `make build`) downloads one pinned archive and writes the 48 files that `config/ogg-vorbis.json`
lists to `src/lib/ogg-vorbis/`, each checked against its hash. The archive is a commit of this project's own history: an
adapted copy, not a pristine upstream release. The Vorbis banner and revisions place it in the
[1.2.0](https://downloads.xiph.org/releases/vorbis/libvorbis-1.2.0.tar.gz) era; the exact Ogg release is not known.
COPYING and the source attributions are included.

`config/ogg-vorbis.patch` replaces three header stubs with the libogg and libvorbis declarations they stood for and
points three sources at them. It must apply exactly. `archive_files` in the JSON file holds the hashes before the patch,
`files` those after it.

The archive is cached in `build/downloads/`, so later builds need no network. Without a network:

```sh
python3 tools/dependencies.py --archive /path/to/snapshot.tar.gz   # use a file you already have
python3 tools/dependencies.py --offline                            # use only the cache, or fail
```

To repair a damaged cache, delete that file and run it again. `make clean` keeps the sources and the cache.

The Vorbis units are compiled with the RTM compiler and, except `vorbisfile.c`, with `/GS-`; the two Ogg units use the
game's compiler and flags. Only this way are all their functions exact.
