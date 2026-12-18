# Implementation roadmap

The milestones below are ordered by technical risk and dependency. Each has a
specific playable or measurable exit gate. The plan first reproduces the
existing two-player mod, then establishes four-human engine behavior and
host-authoritative replication. Develop and review the changes in small work
packages on the mod branch.

## Milestone 0 — Reference runtime and feasibility

**Deliverable:** a repeatable native-game development environment and a verified
mod binding manifest for the target GOG executable.

- [x] Identify the exact target and audit public prior work. See [research.md](research.md).
- [ ] Obtain a local copy of the GOG executable and game data from the developer's
  owned installation. Record the executable fingerprint, PE architecture,
  image base and symbol map revision. Keep original data outside source control.
- [ ] Establish one clean retail Windows launch and one reproducible way to spawn
  into the cantina and a selected on-foot Free Play room. Capture original
  movement, tagging, health, studs, room traversal and level exit behavior.
- [ ] Build and reproduce the pinned LEGO Star Wars Online source on a test copy.
  Compare its input, camera, tagging and loading behavior in two real game
  processes, and record world divergence and licensing/compatibility decisions.
  Decide which components to extend or adapt.
- [x] Create an independent 32-bit diagnostic bootstrap scaffold in `mod/`.
- [ ] Verify bootstrap loading, version mismatch rejection and clean shutdown
  in the owned test copy. Compare its integration with the existing mod loader.
- [ ] Establish the isolated test runner and main-thread bridge described in
  [validation.md](validation.md#automated-regression-workflow). Resolve or work
  around the reported single-instance restriction with separate test environments.
- [ ] Resolve the candidate native bindings in
  [engine-investigation.md](engine-investigation.md). Validate calling
  conventions, addresses, overwritten instruction lengths, global layouts
  and callback lifetimes. Use module-relative addresses in the mod.
- [ ] Trace ownership, native pad allocation, object lifecycle, the actual
  update order, `FRAMETIME`, game RNG, the active camera, level and portal state.
- [ ] Record the same input sequence in two independent processes at equal and
  differing render rates. Compare player, RNG, object and script state at
  agreed simulation points. Evaluate whether fixed-step lockstep is feasible;
  keep host authority for the baseline unless deterministic replay is proven.
- [ ] Pin and evaluate Co-op Anything sync test tools. Implement a minimal fake
  LEGO world for input edges, character claims, stud pickups, doors and level
  epochs. Run seeded one-to-four-player cases with loss and duplication and
  verify that deliberately broken authority and deduplication tests fail.
- [ ] Evaluate a standalone session transport with four connected processes.
  Confirm x86 build compatibility, reliability, disconnect, authenticated
  connect and network impairment handling independently of the game.
- [ ] If considering a source-based mod build, demonstrate a stable game launch
  and the same selected room with existing project toolchain and owned data.
  Compare ease of development with the native-hook prototype.

**Exit gate:** documented reproducible launch, successful logging experiment,
known version/ABI, reproduced two-player baseline or documented blocker, an
isolated real-game test harness, a chosen mod integration approach for milestone
1, and transport candidates with four-peer evidence. Establish a local Windows
runtime or suitable virtual machine before interpreting static source results
as working game behavior.

## Milestone 1 — Four controllable characters in one instance

**Deliverable:** a local developer prototype that uses synthetic pads to drive
four characters in the same simulation. This is the critical engine milestone.

1. Player and input binding
   - [ ] Define four logical human slots and their mapping to the broader eight
     member party.
   - [ ] Exercise `Players_Init()` and the native add/reset paths to create or
     reserve four valid characters with models loaded. Start in a Free Play
     room with appropriate character models, not a constrained story scene.
   - [ ] Reserve four human input resources without colliding with AI allocation.
     Supply three synthetic control streams and one hardware controller.
   - [ ] Verify every required per-human resource for slots 2 and 3, including
     coin packets, force LOS, backups, pad history, health and rumble behavior.
   - [ ] Pass inputs through the native movement and character control pipeline.
     Use recorded or scripted distinct movements to verify each slot independently.
2. Gameplay lifecycle
   - [ ] Extend active-player enumeration and replace two-player pairing logic in
     drop-in/out, tagging, movement, combat, respawn and pickup handling where
     needed. Check all native array and mask consumers before extending bounds.
   - [ ] Preserve player-to-character ownership when tagging; additional AI
     companions remain eligible as appropriate. Reject swaps that take another
     human's character without an explicit supported ownership change.
   - [ ] Provide a group-safe spawn, camera framing and recovery behavior for four
     connected players. Detect when the existing pair camera cannot fit a room.
   - [ ] Add basic local debug indicators for all four slots, characters and
     health. Ensure original local pause, device detection and rumble do not
     interpret virtual controllers as physical unplug events.
3. Runtime hardening
   - [ ] Automate repeated tags, deaths, respawns, room restarts and transitions with
     all four active. Check resource bounds, leaks, dangling references and
     accidental pad reassignment.
   - [ ] Reassess integration approach against the actual number of storage
     relocations and hooks required. Adopt a source-based mod build if confirmed
     viable and substantially easier to maintain. Capture this decision with the
     native prototype evidence.

**Exit gate:** four distinguishable input sources can move, jump, attack and
use abilities independently for at least 30 minutes in the selected room. No
out-of-bounds access, crash, slot loss or cross-player control after tagging and
respawn. Restarting or loading the room repeatedly maintains the four identities.
This gate is required before claiming that the game supports four active humans.

## Milestone 2 — Session and two-PC vertical slice

**Deliverable:** host plus one remote guest can share the selected room using
the actual network transport and engine integration.

- [ ] Instrument per-peer inputs, host commits, ownership epochs, snapshots and
  semantic state digests with the flight recorder. Establish an automated
  host-plus-one-guest bot scenario and verify its failure controls.
- [ ] Implement host/join, handshake (protocol, executable, mod version, owned
  content compatibility), assigned session slots, readiness, heartbeat, error
  reporting, clean disconnection and teardown.
- [ ] Instrument the native network classes and run a bounded spike with a
  concrete session/peer adapter: verify host/guest registration, object creation,
  reliable and unreliable sends, ownership, GUID lifetime and shutdown. Exercise
  a host with three peer connections and the two-group GUID constraint. Decide
  whether to reuse the object manager, wrap parts of it, or use a mod registry.
- [ ] Implement the input command encoder and decoder and guest-to-host virtual
  pad injection, acknowledgement, duplicate suppression and input timeout.
- [ ] Add host-owned dynamic object IDs and deterministic identification of the
  minimum static world objects. Produce and apply player creation/removal,
  character identity, position, rotation, motion/animation context and health.
- [ ] Add snapshot and event application at the selected game-thread boundaries.
  Prevent independent guest simulation of replicated outcomes. Reuse safe native
  rendering and animation for replicas.
- [ ] Ensure the local input and camera are mapped correctly on guest PC. Start
  with authoritative movement and interpolation, then add prediction for the
  controlling player when the basic result agrees.
- [ ] Exercise joining, walking, jumping, attacking, tagging, death and respawn
  in the chosen room. Implement state recovery if a snapshot or baseline is lost.

**Exit gate:** two real PCs display each other's independently controlled
characters correctly. An interaction and one gameplay outcome (e.g. damage or
a pickup) have one authoritative result on both screens. Stable at ordinary LAN
conditions and a preliminary simulated internet connection. Cleanly close and
reopen the session without restarting the mod loader.

## Milestone 3 — Four-PC cooperative hub and Free Play

**Deliverable:** a host and three guests able to complete the core cooperative
loop in an allowlisted set of on-foot areas.

- [ ] Expand session capacity to four and connect three guest processes. Verify
  no player shares or overwrites another's input, resources or network IDs.
- [ ] Implement authoritative combat results, enemy creation/death, studs and
  collectible pickups, destructible objects and basic interaction events.
  Assert one host commit and one application per peer during simultaneous
  actions, duplicates and delayed events.
- [ ] Capture host-side script results, such as gizmo changes, door flags and
  rewards, with one transaction and idempotent replica application.
- [ ] Replicate gizmos and puzzle state for at least one level that requires
  complementary character abilities: switches, Force actions, building,
  grapples or other authored mechanisms applicable to the chosen level.
- [ ] Implement tag and Free Play character switching, with models loaded and
  ownership preserved for every slot. Provide AI substitutes for unowned but
  required characters as needed.
- [ ] Implement four-player camera group bounds and per-PC input basis. Add a
  local HUD and roster so users can identify their controlled character, health,
  shared progress and whether another player is waiting or disconnected.
- [ ] Coordinate level entry and exit, hub return, room loading, load epochs,
  full-state barriers and host-authorized pause/cutscene handling.
- [ ] Implement lobby rejoin and safe-point reconnect; neutralize missing remote
  input and allow the host to recover or end a session when someone leaves.
- [ ] Verify the host's save progress, guest save isolation and offline cleanup.
  Run the bot suite for every supported player count under network impairment.
  Archive first-divergence traces, minimized regressions and animation checks.

**Exit gate:** four separate PCs join, finish an allowlisted Free Play level,
return to the hub and restart a session. Shared pickups, kills, puzzles, player
ownership and progression agree with the host. Pass the first-release criteria
in [validation.md](validation.md), including impaired network and reconnect.

## Milestone 4 — Internet onboarding and public alpha

**Deliverable:** a distributable alpha mod that four players can install and
use from different networks on their own GOG installations.

- [ ] Implement a title-screen or launcher host/join flow with session address,
  lobby roster, ready states and useful version/network error messages.
- [ ] Package one Windows setup file with game discovery or `--game-dir`,
  version/hash validation, installation, update, uninstall and troubleshooting
  instructions, and required dependency notices. Keep retail executables,
  original data and assets out of the archive. Automate fresh installation,
  update, mismatch rejection and uninstall on test copies.
- [ ] Add authenticated internet connectivity and test with players on
  different routers and networks. Provide host/join invitations with a supported
  relay or private-network option that avoids manual port forwarding. Verify
  GOG compatibility, service terms, relay capacity and operation before choosing
  the implementation.
- [ ] Validate packet limits, unknown types, stale epochs, duplicate and
  reordered messages, connection churn and input from unallocated slots.
- [ ] Add crash report and consent-based debug log collection instructions.
  Record the current level allowlist in the alpha release notes.
- [ ] Run the real-game bot suite on four Windows PCs across separate networks
  at the latency and loss targets. Record known issues and prioritize blocking
  regressions. Prepare a Co-op Anything research and QA update for owner review.

**Exit gate:** a new group can install from instructions, establish an
authenticated four-person online session across separate networks, complete a
supported cooperative level and return to offline play. The alpha must state
its verified level coverage and reconnect behavior accurately.

## Milestone 5 — Full campaign compatibility

**Deliverable:** story and special modes supported across the intended campaign.

- [ ] Audit episode-specific two-player logic and `netclient`/`nethost`
  conditionals. Integrate existing scripted state packets where verified, or
  introduce explicit authoritative script state and events.
- [ ] Adapt story party composition for scenes containing fewer than four
  appropriate characters. Define additional legal characters, companion slots,
  or temporary role changes and ensure story progression stays valid.
- [ ] Adapt authored gates that expect exactly a pair: cooperative switches,
  dual-player triggers, character-role puzzles, scripted camera locks, forced
  movement, regroup points, level exits and boss state transitions.
- [ ] Implement and validate vehicle levels, mounted characters, races, timed
  sequences, bonus areas and other mode-specific control schemes. Treat any
  competitive mode separately from cooperative story progression.
- [ ] Verify every supported room transition, checkpoint, retry, cutscene,
  results screen and save/reload with two through four peers.
- [ ] Explore individual camera freedom where supported by the streaming and
  level camera systems, with a clear group tether and local presentation.
- [ ] Expand the level allowlist only after completing that level's checklist.

**Exit gate:** all levels and modes advertised as supported have recorded
four-player completion, progression persistence and reproducible compatibility
results. Remaining unsupported modes are intentionally identified in the release.

## Priority and dependencies

| Work package | Prerequisite | Earliest milestone | Risk |
| --- | --- | --- | --- |
| Native binding and launch | Supported executable and game data | 0 | High |
| Transport/session prototype | x86 toolchain or compatible DLL build | 0 | Medium |
| Four-player resources and ownership | Runtime binding, input traces | 1 | Critical |
| Four-player camera and party behavior | Four valid controlled characters | 1 | High |
| Host/client state replication | Transport, verified object lifetime | 2 | Critical |
| Full gameplay replication | Player replicas, ownership and object IDs | 3 | Critical |
| Shared level loading and persistence | Stable session and level state | 3 | High |
| Internet onboarding | Four-PC game loop, tested transport | 4 | High |
| Story/vehicle compatibility | Stable multiplayer gameplay | 5 | Critical, content-specific |

Independent protocol and transport experiments can proceed while native
player work is underway. Keep the first room small and instrumentable so failed
network experiments can be diagnosed separately from four-player engine bugs.
Use the milestone exit gates to choose the next work rather than accumulating
untested changes across all systems.

## Immediate first tasks

1. Provision an isolated Windows test environment and verify the exact GOG
   executable fingerprint. Establish a repeatable clean launch and fixture.
2. Build the pinned existing two-player mod from [research.md](research.md)
   and reproduce its native input, camera and connection behavior with bots.
   Audit the reusable code against the reconstruction and our current scaffold.
3. Add the automated game bridge, separate test profiles, runner, and initial
   state probes for `Players_Init()`, `ReadPad()`, `DoInput()`, character updates
   and `PlayersDropInOut()`. Validate the runner against a crash and false pass.
4. Build a four-character synthetic-input prototype after auditing the required
   per-human resources, and a game-independent four-peer sync test target.
5. Connect the selected transport and gameplay hooks only after the matching
   ownership, input and object-lifetime invariants are exercised by tests.

The checkout contains an initial diagnostic DLL scaffold in `mod/`. All local
runtime gates and mod QA implementation remain pending.
