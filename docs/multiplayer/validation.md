# Validation and compatibility

Use automated tests driving real game clients as the primary validation for
engine changes. The
matching report establishes the similarity of reconstructed code to retail;
multiplayer playability additionally requires original game data and the
supported executable running in a usable Windows environment.

## Reproducible development setup

- Keep the owned GOG game installation untouched. Use separate isolated test
  copies for reference and mod runs.
  Record executable fingerprint, mod revision, transport version and content
  compatibility for every playtest. Each participant supplies their own game.
- Use independent user profiles and save directories. Save a backup before
  destructive campaign tests. Record only a mod test profile when exercising
  autosave and progression.
- Start with a known hub save and one chosen Free Play area. Record the exact
  level/area IDs, entry door, character roster and steps to reproduce each test.
- Use an instrumented mod build to capture session roster, simulation tick,
  input sequence per player, character ownership, level epoch, object counts,
  authoritative events and snapshot acknowledgement. Include the executable and
  mod versions in each log header.
- Run multiple processes or isolated Windows VMs for rapid development. The
  existing mod reports a single-instance restriction; test clean copies with
  independent profiles, settings, ports and windows, then use separate Windows
  environments if required. For release gates run the automated suite on four
  separate Windows PCs. Verify local device mapping on each PC.
- Where source reconstruction fixes are upstreamed, follow the existing
  [proof workflow](../workflow.md) and commit the reports it generates with
  those fixes. The mod's own tests validate intentional behavior changes.

## Automated and instrumented checks

Implement small tests in the mod project for protocol encoding/decoding,
truncation and invalid ranges, sequencing, reliable event idempotence, input
edge recovery, slot allocation, duplicate joins, object ID generation, stale
epochs and client state reconstruction. Use a deterministic test transport
or recording/replay harness to exercise packet loss, reorder and duplication.
Run these without licensed game data.

For game integration, add developer commands to inspect all four player slots,
drive a scripted input sequence, log state at an update boundary, and capture a
snapshot plus its event watermark. Script an input stream for each of slots 0–3
with unique movement/actions so accidental slot aliasing is immediately visible.
Compare authoritative fields (character ownership, object existence, health,
pickup/objective state) at an agreed host tick. Compare transforms with tolerance
after accounting for client interpolation and prediction delay.

Use native debugger breakpoints and allocation/access instrumentation to catch
fixed-array accesses outside the original storage, use-after-destruction, stale
bound pad references, duplicate native GUIDs and invalid virtual calls. Verify
the new allocation and lifecycle invariants after repeated level loads.

## Automated regression workflow

Adopt the Co-op Anything [automated QA](https://github.com/cranebeaker/coop-anything/blob/0d47b393a535cbc2c5ccd11dee05e7718ae11963/playbook/automated-qa.md)
and [sync tools](https://github.com/cranebeaker/coop-anything/blob/0d47b393a535cbc2c5ccd11dee05e7718ae11963/tools/README.md)
from the pinned research revision. The adapters below are proposed work in the
mod project. Their upstream tools have standalone test suites, but none of the
LEGO-specific adapters or suites have been implemented or executed locally.

| Stage | Tools | LEGO-specific adapter or test |
| --- | --- | --- |
| Sync model before game launch | `fakeworld`, `fuzz`, `ownership` | Model four logical slots, native party members, character claims, enemy health, studs, gizmos, doors and load epochs. Check one owner, one application of effects, no stale IDs and eventual convergence after loss. |
| Diagnose divergence | `flight` | Record each peer's inputs, commits, message sequence, level/ownership epoch and stable object/state digests. Compare at the same epoch and committed event watermark. Shrink the first differing field into a replayable regression. |
| Real-game control | `bridge`, `inspect` | Developer-only local RPC serviced at the game update boundary. Inspect native slot, character, position, health, animation, progress and camera. Drive normal input, level load, save and game screenshot requests with bounded waits. |
| Isolated instances | `gameslot`, `gamepool` | Own and lease each process, window, port, settings and save path. Probe readiness and exit, preserve test fixtures and collect crash evidence. Use separate machines or VMs if required by native instance limits. |
| Repeatable scenarios | `scenarios`, `bots` | Start from a known cantina or Free Play fixture, assign characters, walk, jump, attack, tag, build, collect studs, activate paired switches and load a new room through gameplay. Compare each peer after every step. |
| Real network faults | `chaos` | Independently disturb each guest's UDP link in both directions. Include reorder, duplicate, loss bursts, one-way partitions and bandwidth caps. Use equivalent transport-level faults for relay tests. |
| Visible agreement | `animcheck` | Export transform, animation ID/phase, pose, facing and ground-contact probes where available. Tune thresholds for LEGO world units and interpolation delay. Catch motionless replicas, sliding, teleport loops and bad death animations. |
| Regression confidence | `mutants`, `buildlock`, `hotreload` | Restore a bug deliberately and confirm the assertion catches it. Serialize builds when sharing outputs. Evaluate a resident loader/reloadable core with versioned state and safe hook/thread draining once basic lifecycle is stable. |

From the pinned Co-op Anything checkout, run the applicable upstream tool
suites with `python -I tools/test_all.py` (or individual tool names after the
script). These validate the tools against their own fixtures. Build and run the
mod's adapters separately against the real game. Use the same scenarios for
loopback development and remote-PC validation.

### Runner and test assertions

- A launcher starts one host and up to three actual game clients with independent
  profiles. Each bot confirms the running build, level, active human count,
  distinct slot ownership and that gameplay is actually advancing before testing.
- Every scenario records its fixture, mod/retail fingerprints, seed, impairment
  profile, actual actions and per-peer state. Wait for state/acknowledgement
  conditions with a wall-clock timeout that continues during gameplay pauses.
  Verify that each action happened. Timeouts, crashed/stalled processes, missing
  reports and unexpected fallbacks fail the run.
- At a common host epoch and event watermark, compare logical player IDs,
  ownership and generation, live object IDs, health, studs and pickup/door/level
  flags. Exclude local camera, raw pointers and padding. Compare movement and
  pose with measured tolerances at the corresponding presentation time.
- Exercise every invariant with a negative control. For example, repeat a pickup
  commit, accept stale owner input after tagging, skip a door flag or freeze a
  guest. The corresponding test must detect the bug. Verify the runner itself
  rejects a missing result line, timeout and crash.
- Print `RESULT: PASS` only after all expected peers produce matching successful
  reports and shut down cleanly. Persist structured results and first-divergence
  traces under ignored `build/` storage. Rerun the regression suite after merges.
- When a test fails, retain input logs, traces and native game screenshots, locate
  the earliest mismatching committed state and reduce the repro. Keep a test case
  and its negative control with the fix. Test original gameplay with online mode
  disabled as the control.

### Evidence levels

| Evidence | Establishes |
| --- | --- |
| Static inspection | Candidate addresses, layout and expected control flow. |
| Fake world / scripted protocol peer | Sync logic under simulated traffic and seeded regressions. |
| Real game plus scripted peer | Native binding and integration with controlled messages. |
| Automated real game clients | Gameplay agreement for the exact level, player count and network profile exercised. |
| Four-PC automated completion | Release eligibility for the exercised level and mode, with progression and exit behavior verified. |

Current QA is static research only. Keep a per-test record of run date, revision,
platform, peer types/count, level, scenario, result and log location. Report
unknowns and blocked or skipped runs explicitly. A human play session can expose
usability issues, but the repeatable suite establishes gameplay correctness.

## Functional playtest matrix

| Test | Required behavior | Milestone |
| --- | --- | --- |
| Offline regression | Original one- and two-player retail-compatible behavior when online mode is inactive; existing saves load. | 1 onward |
| Four synthetic controllers | Unique movement, jump, attack and ability actions; input for one slot never changes another. | 1 |
| Four active characters | Unique input/coin/ability resources; camera and collision include every active human. | 1 |
| Tag and switch | Controller identity follows the selected character; previously controlled character is released or assigned safely. | 1, 3 |
| Death and respawn | Each slot can independently die and respawn with correct health and progress; other slots keep control. | 1, 3 |
| Host with one guest | Both PCs see movement and authoritative object creation, damage and pickup results. | 2 |
| Four real participants | Join in different orders; all four can simultaneously interact and move. | 3 |
| Ownership conflict | Two players attempt to tag the same companion or collect the same pickup; only the host-approved outcome occurs. | 3 |
| Combat and stud tracking | Enemy damage, destruction, drops, pickups, counts and score attribution agree across all peers. | 3 |
| Puzzle progress | Four humans use different abilities on interactive objects; switches, builds, doors and results remain synchronized. | 3 |
| Group movement | Cross a room, moving platforms and doors; no connected human is silently dropped because of camera visibility. | 3 |
| Level transition | Different loading speeds, repeated area changes, hub return and retry; no previous-epoch packets affect the new level. | 3 |
| Cutscene and pause | Host-authorized state reaches every client. Guest menus and local settings do not independently pause the world or skip a scene. | 3 |
| Disconnect and reconnect | Stalled input clears, the host stays in control, a reserved slot can be reclaimed at a supported safe point and gets a full state. | 3 |
| Host leaves | Guests return to an understandable lobby/title state. No hanging game process or shared save write by guests. | 3 |
| Save and return to offline | Host progress persists, guest saves remain intact, local controls and local options restore after session teardown. | 3 |
| Version mismatch | Incompatible mods, executable fingerprints and content versions are rejected before loading gameplay state. | 4 |
| Malformed traffic | Invalid lengths, object IDs, slot claims, events and replayed messages cannot crash the game or alter authoritative state. | 4 |
| Separate networks | Four peers on different networks can establish a playable session using the supported connection flow. | 4 |
| Scripted story/vehicle scene | All roles, special movement, failures and progression complete for four users in the specific scene. | 5 |

Repeat host/guest disconnect, load and reconnect cases with each position in the
four-slot roster, including when the owner of the last-created character leaves.
Test the remaining player counts (one, two and three) in supported online levels
and verify that extra AI companions are not mistaken for connected humans.

## Network acceptance targets

These are initial design and release targets for the selected on-foot areas.
Record actual results and tune tick rates, buffer sizes and bandwidth budgets
before setting a stronger guarantee. Measure guest round-trip time to the host,
not to the relay alone.

| Profile | RTT | Jitter amplitude | Loss | Expected result |
| --- | ---: | ---: | ---: | --- |
| LAN | 0–10 ms | 0–2 ms | 0% | Smooth control and all shared outcomes agree. |
| Typical nearby peers | 50 ms | ±10 ms | 0.5% | Complete a supported level with no input loss affecting critical actions. |
| Internet target | 100 ms | ±20 ms | 2% | Complete a supported level; corrections remain bounded, no permanent state divergence or lost objectives. |
| Stress | 200 ms | ±50 ms | 5% | Session degrades gracefully; no crash, indefinite hang or corrupted state; recover when the link improves. |
| Interrupted link | 3–10 s outage | Variable | 100% during outage | Stale held input neutralizes, host can continue or end the session, reconnect follows supported safe-point behavior. |

Include burst loss, reordering, duplications, guests with different latency,
limited host upstream bandwidth and oversized/split state messages. Measure
throughput per-guest and aggregate at the host, queue lengths, late inputs,
event latency, snapshot loss, corrections and load durations. A provisional
bandwidth goal for the on-foot prototype is under 128 KiB/s average host upload
per guest during steady play; measure before optimizing and account for load-time
keyframes separately.

Compare host and client frame times against offline play in the same room. A
30-minute session should show no steadily growing message queue, live object
count or memory consumption after repeated deaths and pickups. Automate a
60-minute four-PC session with transitions and reconnections before distributing
the alpha. One test must include a complete allowed level from entry to results
and back to the hub under the internet target profile.

## Level compatibility register

Keep a per-level register in the mod project as coverage expands. Level status
is one of `Uninvestigated`, `Blocked`, `In progress` or `Verified`. Only
`Verified` rows enter the public allowlist. Verification means a recorded
end-to-end four-PC test, including the relevant progression and exit behavior.

The initial investigation targets are scene types. Expand these rows into exact
area and level IDs after inspecting the installed game and its level tables.

| Level or scene type | Risk to investigate | Status |
| --- | --- | --- |
| Mos Eisley Cantina hub | Group room exit, doors, selection, character spawning, shop and shared save. | Uninvestigated |
| Simple on-foot Free Play room | Four model resources, movement, enemies, destructibles, pickups and camera bounds. | Uninvestigated |
| On-foot Free Play level with a multi-ability puzzle | Force/build progress, character swapping, authored switch/gizmo state, checkpoints and progression. | Uninvestigated |
| Story scene with fewer than four story characters | Legal spare characters, missing mandatory roles and scripted transitions. | Uninvestigated |
| Episode I podrace / sprint | Paired camera, paired vehicle slots, checkpoints, reset and race logic. | Uninvestigated |
| Episode II factory puzzle | `SetLevelHack()` packet and synchronized puzzle effects. | Uninvestigated |
| Episode III Vader encounter | Two-player assumptions, boss/platform triggers, resets and mandatory roles. | Uninvestigated |
| Episode IV Death Star escape | Scripted packet, spawning, enemy/wave and phase synchronization. | Uninvestigated |
| Episode V Hoth battle | Vehicles, cable and bomb interactions, scripted packets. | Uninvestigated |
| Episode VI Emperor fight | Player floor masks, zap/damage, phase timings and behavior for slots 2–3. | Uninvestigated |
| Bonus, timed and arcade modes | Winner/score handling, mode-specific player count assumptions and results. | Uninvestigated |

For each verified level record the following:

- Build/mod version, area/level IDs and supported mode.
- Entry roster and required character models/abilities, including AI companions.
- Game script and camera limitations, special state packets and event mapping.
- Reproduction steps from start through completion, cutscenes and each exit.
- Host and guest observations, progression/save result and network profile.
- Known issues, workaround if applicable, and the log or recording location.

## Release checklist

- [ ] One Windows setup file discovers the game or accepts its location, checks
  the supported hash, backs up mod-owned files, installs, updates and uninstalls.
  A wrong-build attempt fails before writing. Fixtures exercise each operation
  using owned test copies and pinned dependencies.
- [ ] All four players retain independent control and their local input settings.
- [ ] At least one full cooperative level and hub return pass the automated
  four-PC functional and network criteria above, with mutation checks and
  per-peer reports archived.
- [ ] Separate-network host/join works through the chosen supported connection
  method without manual router configuration.
- [ ] Version errors, connection failure and unsupported level selection are
  handled before entering a broken session.
- [ ] Disconnect, safe-point reconnect and host shutdown behavior is documented.
- [ ] The host's save can be loaded after the session and the guest saves are
  unaffected.
- [ ] Public documentation states the tested game version, install method,
  supported levels, online connection method and known limitations.

All release checkboxes and compatibility entries remain pending. The current
source inspection establishes investigation targets, and the runtime suite is
still to be built.
