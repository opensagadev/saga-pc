# Co-op research and triage

Reviewed 2026-12-17. This is the starting point for the multiplayer integration
spike in [milestone 0](roadmap.md#milestone-0--reference-runtime-and-feasibility).
The working approach is to evaluate and extend existing co-op work for this
exact game, using the PC decompilation to address four-player engine limits.

## Target identity

| Field | Value |
| --- | --- |
| Game | LEGO Star Wars: The Complete Saga |
| Distribution | GOG, Windows x86 (PE32) |
| Engine | Traveller's Tales LEGO/Nu2 engine, `legoapi`, `nu2api`, `gamelib` in this reconstruction |
| Executable | `LEGOStarWarsSaga.exe`, 5,111,808 bytes |
| SHA-256 | `239f6c09b73e5764ced7469f158b621ff34c9984b5b0a850fe77248add259113` |
| Image base / size | `0x00400000` / `0x02636000` |
| Reported store build / file version | `50738496078485180` / `1.0.0.0` |
| Local runtime / installed build | Unknown, retail executable and game data not present in this checkout during review |

The target fingerprint and layout come from [project.json](../../config/project.json)
and [setup.md](../setup.md). The GOG build ID and version are from the other
project's [PE inventory](https://github.com/alanaraujo-bit/lego-star-wars-online/blob/d84bfc397bce3221e49f16d50ce06bc2ca6b2bc6/research/00-executavel.md).
Their recorded SHA-256 agrees with ours. Verify the owned test install before
using those addresses. Steam and other builds require their own binding audit.

## Existing work

| Project | Relevance and reported state |
| --- | --- |
| [LEGO Star Wars Online](https://github.com/alanaraujo-bit/lego-star-wars-online/tree/d84bfc397bce3221e49f16d50ce06bc2ca6b2bc6) | Same GOG executable. Experimental v0.4, MIT-licensed mod code, last reviewed commit dated 2026-12-13. Win32 DirectInput proxy, independent camera, native remote input and UDP sessions for two players. Primary candidate for reuse. |
| [TeraCoop](https://github.com/TeraFurry/TeraCoop) | Related LEGO The Lord of the Rings Steam prototype, MIT. Useful companion launcher and Steam relay reference. Its README reports two copies on one PC, with world synchronization outstanding. Different game and executable. |
| [Ultimate Split-Screen](https://www.nexusmods.com/legostarwarsthecompletesaga/mods/221) | Same game, local two-player camera/HUD work referencing saga-pc. Investigate camera and authored sequence behavior if source and permissions permit. Runtime, source availability and license remain unverified here. |
| [Steam Remote Play Together](https://store.steampowered.com/app/32440/) | Existing way to share the PC game's two local player controls over the internet. Four independent game simulations remain outside its documented two-player game support. |

The Co-op Anything [directory](https://github.com/cranebeaker/coop-anything/blob/0d47b393a535cbc2c5ccd11dee05e7718ae11963/DIRECTORY.md)
includes TeraCoop. A search of that revision's directory and `games/`, plus
public GitHub issue/PR searches for `LEGO Star Wars` and `LEGO`, found no Complete
Saga entry or claim. Public web searches covered the full game title, TCS PC
native online co-op, four-player netplay, GitHub projects, Nexus, Steam and
community discussions. No four-player native online implementation was found
in the reviewed material. Private community discussions, archives and other
unindexed work remain unsearched.

## LEGO Star Wars Online audit

### Observations from published source and records

- The mod [source overview](https://github.com/alanaraujo-bit/lego-star-wars-online/blob/d84bfc397bce3221e49f16d50ce06bc2ca6b2bc6/src/README.md)
  describes a `dinput8.dll` proxy, image checks, reversible camera changes,
  Direct3D diagnostics, game input interception and automatic activation of P2.
- The transport has a single remote endpoint in
  [`net.c`](https://github.com/alanaraujo-bit/lego-star-wars-online/blob/d84bfc397bce3221e49f16d50ce06bc2ca6b2bc6/src/mod/net.c).
  Each installation controls P1 and maps its one remote player to P2. Its
  [protocol documentation](https://github.com/alanaraujo-bit/lego-star-wars-online/blob/d84bfc397bce3221e49f16d50ce06bc2ca6b2bc6/docs/rede.md)
  defines input edges, interpolated transforms, reliable events and a reconnect
  mechanism. Room codes encode a network address, and the documented public
  internet connection methods rely on VPN or port forwarding.
- The [roadmap](https://github.com/alanaraujo-bit/lego-star-wars-online/blob/d84bfc397bce3221e49f16d50ce06bc2ca6b2bc6/ROADMAP.md)
  reports native movement, character changes, player health, hit mirroring,
  pause and vehicle experiments. It records game-to-scripted-peer network
  tests and a pending real two-PC test. It also reports that the game refuses a
  second instance on one PC. Enemy simulation, destructibles, doors, puzzles,
  cutscenes and broader gameplay convergence need further work.
- The external [camera experiment](https://github.com/alanaraujo-bit/lego-star-wars-online/blob/d84bfc397bce3221e49f16d50ce06bc2ca6b2bc6/research/09-poc-camera.md)
  reports separation of the two native characters in the hub and Negotiations,
  with ordinary camera following. It identifies pair-trigger and special-camera
  limitations. Cross-reference those addresses with our
  [engine investigation](engine-investigation.md#existing-mod-binding-leads).
- GitHub's public releases and tags lists were empty at review time. Use the
  pinned source revision for the audit. There is no independently verified
  distributable binary or game-to-game QA result in this review. The project's
  own [two-PC checklist](https://github.com/alanaraujo-bit/lego-star-wars-online/blob/d84bfc397bce3221e49f16d50ce06bc2ca6b2bc6/docs/teste-dois-pcs.md)
  is a source for initial bot scenarios. Keep bug reports tied to the project
  revision and reproduce them before changing code.

### Implications for our design

- Reuse candidates are the loader lifecycle, executable checks, input mapping,
  character creation/switching, camera research and instrumentation. Audit their
  calling conventions, storage limits, licenses and behavior against our
  reconstruction before adopting any code.
- The peer and P2 assumptions must be removed for four participants. The existing
  two-player transport and attacker-authoritative damage model are insufficient
  for canonical shared progression. Keep the host-authoritative design and
  require stable player and world-object identities before forwarding effects.
- The upstream README's description of absent network code conflicts with the
  generic TT network classes and game-specific network branches recovered here.
  A missing concrete PC session transport and the existing replication code can
  coexist. Investigate whether the latter is usable before creating a replacement.
  Evidence is in [original network code](engine-investigation.md#original-network-code).
- Independent cameras are a promising later feature. Establish the four-human
  group camera and legal simulation range first. Reproduce the external camera
  experiment and check doors, vehicles, scripts and off-screen updates before
  allowing independently roaming players.

### Hypotheses to test

- A source-based downstream build may make the four-human resources and host
  authority easier to maintain than extending a two-player binary hook mod.
- The original PC object manager may be reusable with a host-only ID allocation
  strategy and a mod-supplied session backend.
- The mod's single-instance limitation may be resolved by isolating test profiles
  and instance resources. If a retail copy still cannot run twice, use separate
  Windows environments with owned game copies.

### Unknowns

Real two-PC and four-PC behavior, save isolation, exact gameplay coverage, the
safe bounds of all original player resources, compatibility with other mods,
source-build viability, and a supported internet relay. No local runtime tests
or third-party binaries were executed during this documentation review.

## Development workflow and upstream handoff

Use the [Co-op Anything agent instructions](https://github.com/cranebeaker/coop-anything/blob/0d47b393a535cbc2c5ccd11dee05e7718ae11963/AGENTS.md)
and its [triage](https://github.com/cranebeaker/coop-anything/blob/0d47b393a535cbc2c5ccd11dee05e7718ae11963/playbook/triage.md)
and [research](https://github.com/cranebeaker/coop-anything/blob/0d47b393a535cbc2c5ccd11dee05e7718ae11963/playbook/research.md)
workflow. Record source revision, experiment, expected outcome, actual outcome
and artifact location for each investigation as it happens. Keep private paths,
logs, dumps, fixtures and saves under ignored `build/` storage. Work on copies of
owned game installations with independent save profiles, and pin downloaded
sources and dependencies by version and hash. Inspect scripts before running them.

After a verified phase, prepare a shareable per-game write-up and directory entry
for Co-op Anything, following its game template and QA schema. Include the game
identity, source links, honest test results, known gaps and a link to the separate
mod project. The discrepancy about native TT network infrastructure is a useful
research note for that write-up. Prepare claim and draft PR material for review
before publishing through the owner's account. No claim or contribution has
been published as part of this research.
