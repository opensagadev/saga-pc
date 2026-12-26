# Build kinds and logging

There are exactly two build kinds:

```sh
make                       # BUILD_KIND=Matching, the default: build/LEGOStarWarsSaga.exe
make Debug                 # build/LEGOStarWarsSaga_debug.exe, with its PDB and map
make BUILD_KIND=Debug run  # run the Debug executable
```

Both compile the same source with `/O2 /Gy /GS /MT` and the same link
settings. Debug adds `/Z7`, `/DEBUG`, a PDB (with Wine installed), a map, the console subsystem and
`SAGA_DEBUG`; it does not define `DEBUG` or `_DEBUG` or select a debug CRT.
`match`, `diff` and `check-objects` use Matching objects only. `make link`
links with `/FORCE:UNRESOLVED` while the decompilation is incomplete (every
reference must still be mapped, `check-objects`); `make link-strict` is the
complete link and requires none.

**Only diagnostics may differ.** Both kinds share native game behaviour,
including bugs, crashes and incomplete paths. The one exception is the save
location: Debug saves to `SavedGames` under the `res` working directory. Never
use a build-kind `#ifdef` to add guards, fallbacks or Matching-only logic, and
never replace a required native call with a diagnostic macro; the project
check rejects build-kind conditionals in game source. The private selector
lives only in `src/debug/diagnostics.h`; the logging, stream capture and
exception observer are in `src/debug/`.

Logging follows the sibling saga repository's `src/decomp.h`: `LOG(level, ...)`,
`LOG_ERR`, `LOG_WARN`, `LOG_INFO`, `LOG_DEBUG`, `LOG_INFO_IF`, `LOG_WARN_ONCE`,
`STUBBED()`, `STUBBED_NAMED(description)` and `UNIMPLEMENTED(...)`. `STUBBED`
marks a verified PC call whose callee is still missing; it emits no code and
implements nothing. Arguments and conditions of these macros must be free of
side effects: Matching removes them entirely, so do required work before
logging.

Debug writes each run's log to stdout and to a timestamped file in `log/`
beside the executable (`build/log/`), and captures raw stdout and stderr
through the adjacent `saga_debug_capture.exe` (keep it beside the executable).
A Debug-only observer records first-chance exceptions (which can include
handled ones) in the log and in a `.fault.log` file with the same stem. For
Wine's own Unix messages redirect the host output, for example
`make BUILD_KIND=Debug run >build/human-test.log 2>&1`.

## Debugging crashes

Keep the exact Debug executable, its PDB and its map together. Wine's crash
debugger reads the PDB for function names and source lines, but optimized x86
frames can be skipped and local values can be wrong, so a short backtrace is
not the full stack.

Without the PDB, `tools/crash_symbols.py` resolves a fault record offline with
the build's linker map. Capture a binding of the executable and map right after
the build (a new manifest path per build; it refuses to overwrite one):

```sh
python3 tools/crash_symbols.py capture --exe build/LEGOStarWarsSaga_debug.exe \
  --map build/Debug/LEGOStarWarsSaga_debug.map --manifest /tmp/debug-crash-binding.json
```

Then take `build=`, the main executable's `module-at-init` `base=` and `EIP=`
from one record of the `.fault.log` (hexadecimal arguments need `0x`):

```sh
python3 tools/crash_symbols.py resolve --exe build/LEGOStarWarsSaga_debug.exe \
  --map build/Debug/LEGOStarWarsSaga_debug.map --manifest /tmp/debug-crash-binding.json \
  --build-id abcdef012345-123456abcdef --module-base 0x00400000 --ip 0x0041ed70 \
  --stack 0x0041ed60 --stack 0x00000000
```

It rejects a changed executable or map and a fault from another build. It
reports the function that contains or precedes each address; an offset is not
checked against the function's extent, and the up to 16 stack words are only
candidates, not unwound frames. Faults inside a DLL need that DLL's symbols.
