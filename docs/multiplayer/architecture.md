# Multiplayer architecture and protocol

This is the proposed design for four participants on four Windows PCs. The
[existing mod audit](research.md#lego-star-wars-online-audit) identifies reusable
ideas from a same-build two-player prototype. The [engine investigation](engine-investigation.md) identifies the runtime
assumptions that must be verified before implementing these interfaces.

## Simulation ownership

Start with a host-authoritative client/server model and a listening host. The
host plays using the same local input pipeline as everyone else. Three remote
clients exchange input and state with the host. Only the host makes lasting
changes to the shared world, including character ownership, pickups, enemies,
puzzles, doors, transitions, and campaign progress.

Host authority is preferable for this engine because simulation time, AI, random
numbers, object creation order and the camera may vary between processes. A
deterministic lockstep prototype could reduce replication work if proven, but
should not be a prerequisite. Run a bounded determinism experiment in milestone
0 and retain the authoritative design if gameplay states diverge.

```mermaid
sequenceDiagram
    participant C as Guest
    participant H as Host network
    participant G as Host game
    C->>H: Input sample and sequence
    H->>G: Validated per-player input
    G->>G: Update players, AI and world
    G->>H: State changes and events
    H-->>C: Snapshot and input acknowledgement
    C->>C: Reconcile own player, interpolate others
```

Integrate network work at stable engine boundaries. Receive packets and queue
them without mutating native game objects from a networking thread. Before the
host's gameplay update, consume one input state per active player; after all
authoritative gameplay updates complete, capture a coherent state. Clients apply
queued changes during a safe update boundary, with rendering reading only an
already applied state. Keep network pumping during loads and pause screens.

## Mod components

Use the following logical components irrespective of the eventual DLL or
source-based integration. The names describe responsibilities; they are proposed
modules and have no existing implementation.

| Component | Responsibility |
| --- | --- |
| Bootstrap and game bindings | Check executable version, resolve symbols, install and release hooks, expose native game-thread functions. |
| Session and transport | Host, join, authentication, roster, liveness, message queues, reliable delivery and disconnect. |
| Player and input | One connection per logical human slot, native controller mapping, synthetic input, AI companion reservation and control transfer. |
| World replication | Stable object identity, schema-based state serialization, host events, client reconciliation, full-state recovery. |
| Level coordination | Load epochs, content identity, ready barriers, scripted states, cuts and host-directed transitions. |
| Presentation | Per-PC camera, remote character animation, effects, local HUD and lobby/menu integration. |
| Diagnostics | Traces, input recording, state comparison and network latency/loss metrics. |

A DLL implementation keeps these modules and versioned patch manifests in a
mod project separate from upstream Matching and Debug build inputs. Shared test
code for protocol and state logic should be usable without launching the game.

## Session player identity

Allocate up to four stable session slots numbered 0–3, with the host assigned
slot 0. An unused slot can be empty, reserved for a reconnecting peer, or
controlled by an AI companion according to the level's needs. A player has a
session ID, slot, connection generation, and controlled network object ID.

The engine's `Player[]` contains a party and may include companions that no
human controls. Maintain a mapping from session slot to the native party member,
allocated input, and currently controlled character. Change this mapping
atomically during tagging, character switches, vehicle interactions, death,
respawn and level transitions. Advance an ownership epoch for each object when
control changes or a reconnect claims it. Validate the owner, epoch and connection
generation on incoming commands; reject delayed commands from previous owners.
The host is the sole simulator of enemies and shared interactive objects. Never
use a raw object address, current character ID or `GAMEPAD` pointer as a
persistent network identity.

On a guest PC, the local physical controller is bound to the guest's assigned
session slot. Synthetic pads feed the host's normal movement pipeline for three
remote slots. On guest machines the replicated player objects must have valid
local resources for rendering and interactions that are safe to predict. Route
physical device notifications, menu control and rumble only to the local user.

## Input synchronization

Use a small input command with an input sequence number, simulation tick,
button-held mask, quantized stick axes, and a bounded button-edge representation
for short presses that might otherwise be lost between transmissions. Derive
pressed/released state once per consumed simulation tick and clear it afterward.
Duplicate input commands must not repeat a tag, jump or single activation.

Map keyboard and controller input through the game's existing translation
where possible. The source has both `FRAME_PAD` and `GAMEPAD` readers; virtual
pads must populate the intended fields in both paths if necessary. Normalize
analog movement and define a coordinate convention for different cameras. For
example, send input relative to the shared authoritative level camera first;
if independent cameras are added, translate to a common movement basis before
sending the command. The host computes legal character movement and actions.

Input packets can carry recent unacknowledged samples for recovery from loss.
Discard stale samples and reject future or excessively frequent commands. If
input stops arriving temporarily, retain held input for a short bounded period,
then neutralize it. Reliable session messages carry a disconnect or explicit
release of control. Do not stall the whole game waiting for a slow peer.

## World replication and objects

Assign the host a single authoritative ID namespace. Static level objects use
stable authored identifiers when available; otherwise establish a deterministic
mapping during loading and verify it through the level handshake. Dynamic
objects use host-generated IDs and may include a generation to distinguish a
reused native allocation. Invalidate all previous level IDs when the load epoch
changes.

Investigate whether `NetworkObjectManager` can handle host-owned object creation
and replication with three clients. Its two GUID groups must never be expanded
without auditing allocation, storage capacity, all indexing and ownership
assumptions. Reuse its supported facilities only if the experiment demonstrates
safe four-peer behavior. Otherwise implement the same required concepts with a
mod-owned registry and explicit serializers. The wire protocol remains under
mod control either way.

Replicate only meaningful, validated fields, with the serialization of each
class defined and versioned. Do not send raw `GAMEOBJECT`, `GAMEPAD`, save-memory
images, native vtables, pointers or opaque padding.

| State | Data to replicate |
| --- | --- |
| Player and companion | Object ID, character/model ID, controller ownership, position, velocity, rotation, movement context, animation state, health, death/respawn and equipped ability. |
| Projectile and enemy | Created/destroyed IDs, transforms, relevant AI or animation context, damage/death outcome. Replicate or reconstruct purely visual effects. |
| Interactive object | Stable ID, state transitions, switches, buttons, force/build progress, doors, destructible status, vehicles and moving platform state. |
| Shared progression | Stud totals, individual counters where applicable, collected pickups, minikits, objective flags, unlocks and level completion. |
| Scripted level state | Required episode-specific flags and phase transitions, cutscene start/end and host-selected load target. |

Use periodic snapshots for rapidly changing values and reliable ordered events
for object lifecycle, discrete interactions, ownership, objectives and transitions.
Initial snapshots can carry complete state for the small prototype scene. Add
delta encoding only after measuring bandwidth; retain a full snapshot path to
recover from loss or a missed baseline. Include the authoritative tick and an
event watermark. State and events must agree at that watermark, and duplicate
or old messages must not reapply a pickup or spawn.

For discrete gameplay outcomes, use a host-committed transaction ID plus a
sequence of effects. For example, a destroyed enemy, its stud drops and a
progression flag are one committed outcome. Guests update those results through
replica setters that suppress native reward, spawn, save and script side effects.
Apply each transaction once per level epoch, and use the full snapshot and event
watermark to recover a missing result. Capture the effects of native LEGO level
scripts at their actual write sites and replay the resulting state on guests.
Test simultaneous hits and pickups for exactly one reward and one death, even
when delivery is duplicated. See the Co-op Anything
[story effect capture guide](https://github.com/cranebeaker/coop-anything/blob/0d47b393a535cbc2c5ccd11dee05e7718ae11963/playbook/effect-capture-story-sync.md)
and [actor ownership guide](https://github.com/cranebeaker/coop-anything/blob/0d47b393a535cbc2c5ccd11dee05e7718ae11963/playbook/actor-ownership.md).

Clients apply/interpolate authoritative remote state and display the host's
resulting animations. The first remote prototype may use authoritative movement
with interpolation for every player. Add local movement prediction and
reconciliation after that works; preserve pending inputs, replay only movement
that can be safely predicted, and correct to the host smoothly. A predicted
interaction must not commit a save or irreversible world change.

## Timing and transport

Choose a maintained Windows x86-compatible datagram transport with reliable
ordered delivery where necessary, congestion control or rate limiting, and
unreliable sequenced messages for snapshots. Prefer an existing transport
library to creating an entire reliable networking stack. Confirm license,
compiler/runtime compatibility and how protected sessions are established in
the implementation spike. A modern separately built DLL does not need to use
the VC8 toolchain for its independent network code; native call bindings still
need the verified x86 conventions and layouts.

Initial rates (tuning targets, subject to measurement):

- Host simulation: native gameplay update rate initially; investigate a fixed
  step near 30 or 60 Hz only if the engine tolerates it. Keep network tick IDs
  separate from render frames. Avoid repeated gameplay updates when a frame is
  paused or loading.
- Input: 30–60 samples/second per guest with sequence numbers.
- Snapshots: approximately 20 updates/second, adjusted for world complexity and
  host bandwidth; use interpolation between received samples.
- Remote interpolation buffer: approximately 100 ms to start, adapt within
  bounded limits using network measurements.

Use a private LAN or direct authenticated connection initially with a replaceable
transport interface. Evaluate Steam Networking Messages/relay in a companion
launcher (subject to supported AppID, SDK distribution terms and GOG ownership
requirements), GameNetworkingSockets with an appropriate connection service,
and EOS P2P or a private VPN. Keep localhost UDP available for bot tests without
account dependencies. The Co-op Anything [networking playbook](https://github.com/cranebeaker/coop-anything/blob/0d47b393a535cbc2c5ccd11dee05e7718ae11963/playbook/networking-steam-spacewar.md)
describes its Spacewar prototype; verify service authorization before adopting
that approach for this mod. An address encoded as a room code still requires a
reachable endpoint. The alpha needs a connection solution that handles NAT,
session discovery and authentication. Use an existing encrypted,
authenticated transport with reviewed key establishment. Rate-limit unauthenticated
traffic and protect join credentials. A relay forwards traffic; host simulation
responsibility remains with the player's PC. Do not send campaign saves or game
files to any relay.

## Protocol outline (version 1 proposal)

Use explicit fixed-width numeric encodings, bounded lengths, and a documented
byte order. The shared header identifies protocol version and message type;
session traffic includes connection identity/generation, sequence or tick, and
level epoch where applicable. Validate version, size, slot, sender authority,
enum ranges and referenced object existence before constructing game actions.

| Message | Direction | Delivery | Purpose |
| --- | --- | --- | --- |
| `Hello` / `Welcome` / `Reject` | Guest / host | Reliable | Compatibility, session authentication, assigned slot or failure reason. |
| `Roster` / `Ready` | Host / guest | Reliable ordered | Slot ownership, readiness and reconnect state. |
| `LoadLevel` / `LevelReady` / `BeginLevel` | Host / guest | Reliable ordered | Area ID, level ID, epoch, content compatibility and initial-state barrier. |
| `Input` | Guest → host | Unreliable sequenced | Current and recent input samples. |
| `Snapshot` | Host → guest | Unreliable sequenced | Authoritative state, acknowledged input sequence and baseline ID. |
| `Keyframe` / `RequestKeyframe` | Host / guest | Reliable | Complete level state for initial sync or recovery; bounded/chunked. |
| `WorldEvent` | Host → guest | Reliable ordered | Spawn, destroy, pickup, damage outcome, tag, interaction and script event. |
| `PauseState` / `RequestPause` | Host / guest | Reliable ordered | Shared pause or resume, with the host deciding. |
| `Ping` / `Pong` | Either | Unreliable | Liveness, clock offset and round-trip estimate. |
| `Leave` / `SessionEnd` | Guest / host | Reliable best effort | Release session ownership and return to a safe menu. |

This is a logical message catalogue. Use transport-level reliability and
authentication where available. For congestion, prioritize the four inputs,
control messages and nearby player state ahead of background state. Keep
snapshots within the transport's safe datagram size and bound any large
reassembly buffers.

## Loading, join and reconnect

Session states: `Idle → Lobby → Loading → Synchronizing → Playing → Lobby`,
with `Closing` available from every active state. Only the host orders level
changes. Each load carries a monotonically increasing epoch, level and area ID,
content fingerprint, and the chosen starting character roster. Once guests
report native load completion, apply the initial full state and confirm
readiness before starting gameplay.

During a transition, queue or discard traffic according to epoch. Never apply
packets referencing a destroyed world to the newly loaded scene. Give loads and
handshakes timeouts, and allow the host to continue on explicit failure or return
to the lobby. Do not freeze the game indefinitely on a missing guest.

Initially support joining in the lobby and reconnecting to a reserved slot at a
safe load point; then add mid-level reconnect using a full snapshot, if safe.
On unexpected disconnect, neutralize input, keep or hand the character to AI
under host control where appropriate and remove the slot from ready barriers.
Host departure ends the session in the initial release.

## Camera, UI and level scripts

Start with a common authored camera and keep all human players within supported
room and camera bounds. Establish a host-controlled group movement constraint
and visible regroup prompt or recovery behavior. Replace automatic camera-based
drop-out for connected participants. The existing two-player camera experiment provides binding leads for individual
cameras. Measure visibility, AI scheduling, streaming, collision and script
triggers with separated players. Until authoritative processing outside the
local camera is proven, keep all human players in the supported group bounds.

Use a local HUD for the controlling player's character and health plus roster
status and shared objectives. Give the host control of game-changing menus and
level selection. Guests may change local input, graphics and volume without
changing shared simulation. Cutscene skip, pause and scripted transitions must
have one host-authorized decision, with clients ignoring independent local
requests to change the world.

Adapt per-level network packet logic in episode code where useful, validating
the field values and semantics against the original local behavior. Four-player
mask expansion and mandatory roles are content-specific. Track these changes
in the compatibility matrix before marking a level supported.

## Persistence

The host selects a save and is the sole writer of its campaign progress. Back
up save files during development and use a separate online test profile. Store
any additional online roster metadata in a versioned mod sidecar, separate from
the native `GAMESAVE` layout, until a deliberate compatibility decision is made.
Guest saves and local settings are never overwritten by host state. On return to
offline play, restore the local controller and camera configuration and clear
all online session data.
