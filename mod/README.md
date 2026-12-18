# Multiplayer mod bootstrap

This is the first standalone mod artifact. It builds a 32-bit Windows DLL and
currently performs diagnostics only: it identifies the host executable,
checks the PE32 image layout and SHA-256 against a local binding manifest, and
reports whether the build is allowed to continue. It does not install hooks or
modify game state.

The manifest is deliberately local because its hash identifies a developer's
owned game executable. Copy `bindings.ini.example` to `bindings.ini` beside the
DLL, then fill in the executable's machine, image base, image size and SHA-256.
Run `tools/inspect-executable.ps1 <path-to-game-exe>` to print those fields.
The bootstrap rejects missing, incomplete or mismatching manifests. Keep the
filled manifest and game files out of source control.

## Build

Configure with a 32-bit Windows toolchain, then build the `saga_multiplayer`
target. For example, from a Windows Developer Command Prompt:

```powershell
cmake -S mod -B build/mod -A Win32
cmake --build build/mod --config Release
```

The resulting DLL is a diagnostic bootstrap for a version-specific loader.
Loading and shutdown behavior still needs to be exercised in the supported
retail runtime before the next milestone can add bindings or hooks.

## Current milestone

The [multiplayer research](../docs/multiplayer/research.md) identifies an
existing experimental two-player mod targeting our exact executable fingerprint.
Reproduce and audit that project before choosing how to extend this bootstrap.
The [roadmap](../docs/multiplayer/roadmap.md) now starts with this comparison and
automated real-game testing.

- [x] Standalone 32-bit DLL project, separate from the reconstruction inputs.
- [x] Executable architecture, layout and SHA-256 gate.
- [x] Diagnostic log with no game memory writes.
- [ ] Validate the bootstrap in an isolated copy of the Windows game runtime.
- [ ] Reproduce the existing two-player mod with an automated game-client harness.
- [ ] Decide which existing loader, input and camera components to reuse.
- [ ] Add version-checked bindings after recording the local executable.
- [ ] Trace the native two-player input path before changing player behavior.
