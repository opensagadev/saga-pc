# Engine investigation

This document records static findings from the current `saga-pc` source and the
experiments that must follow. Array capacity alone does not establish runtime
support. The executable addresses and layouts must be checked against the exact
GOG binary before using any of them as mod bindings.

## Existing player and controller infrastructure

| Source | Observation | Multiplayer investigation and change |
| --- | --- | --- |
| [gamestructure.cpp](../../src/legoapi/gamestructure.cpp), [players.h](../../src/legoapi/characters/core/players.h) | `Player[8]`, `PlayerList[8]`, and progress storage already represent up to eight party members. | Distinguish party members, active human players and network peers. Audit what `PLAYERCOUNT` counts and how indices change. |
| [creature.cpp](../../src/legogame/creature.cpp) | `Players_Init()` creates up to eight characters from a list. It returns early for a network client. Only two members receive `CoinPacket`, `GizForceLOSInfo` and `BackUpPlayers` in this function. | Reserve four controllable party members and provision every resource they use. Identify which two-entry globals are genuine limits and which are incomplete decompilation layouts. |
| [players.cpp](../../src/legoapi/players.cpp) | `Players_InitPositions()` builds eight start records, reusing spline point pairs when necessary. `RememberPlayerIDs()` and `PlayerID[2]` deal with a pair. | Ensure four safe spawn positions, preserve all claimed character identities on level changes and check authored start-door behavior. |
| [gamepads.cpp](../../src/legoapi/gamepads.cpp) | `GamePadStorage[64]` is a shared allocation pool. `GamePads_Init()` binds only ports 0 and 1. `ReadPads()` and `DoInput()` iterate twice. `GamePads_NetHost`, `GamePads_NetClient` and `GamePads_NetReset` are empty. | Provide virtual `FRAME_PAD` sources for remote users and a stable mapping from network slot to input owner. Reserve human pad resources against AI allocation and clear them on disconnect. |
| [move.h](../../src/legoapi/characters/motion/move.h) | `GAMEPAD` contains a `FRAME_PAD` pointer, held and pressed buttons, direction, magnitude, operator data and rumble. | Trace all readers including direct `bound_pad` access. Define a portable input state separate from these runtime structs. |
| [pcbatman.cpp](../../src/legogame/pcbatman.cpp) | `Game_NuPad_Store[2]` and `NUHW_PAD0` / `NUHW_PAD1` configure two hardware ports. | Each PC requires one physical input source. Additional logical inputs should bypass physical device enumeration and device rumble calls safely. |
| [dropinout.cpp](../../src/legogame/dropinout.cpp) | `GetNumLocalPlayers()` counts slots 0 and 1, drop-out chooses the other member of the pair, and eligible inactive party members start at slot 2. | Replace pair assumptions for the online mode. Distinguish disconnection, waiting to join, AI takeover and an active connected slot going offscreen. |
| [legoapi_tag.cpp](../../src/legogame/legoapi_tag.cpp) | Character tagging transfers input, health-related resources and player-slot state between objects. | Keep connection identity stable across character switches. Ensure targets cannot be claimed simultaneously by two peers. |

`Player[8]` is therefore an encouraging party capacity. The four active slots
must be demonstrated separately; merely assigning players 2 and 3 or enlarging
a loop bound risks null resources, an incorrect camera, an AI overwrite or
out-of-bounds access.

### Four-human audit checklist

- Find all `Player[0]`, `Player[1]`, `player_slot == 0/1`, `PLAYERCOUNT`,
  `APIOBJECT_FLAG_PLAYER_ACTIVE` and `GamePadStorage` readers and writers.
- Find each fixed two-element structure indexed by a human slot, including pad
  angle/speed history, coin packets, force line of sight, backup player state,
  score counters, damage attribution, rumble and menu/status arrays.
- Trace allocation in `InitCreature()` and `AddCreature()`, initialization and
  reset in `Players_Init()` and `ResetPlayer()`, and game-object destruction
  and reuse. Verify an active human survives a tag, death and respawn with the
  correct input, abilities and resources.
- Classify each two-player assumption as local device/UI, party gameplay,
  intentionally paired game design, or unrelated storage. Record the intended
  behavior for zero through four connected humans before changing it.
- Check bits packed into `u8`, `u16` and other masks for slots 2 and 3. Verify
  the engine's object ID, character ID, party index, player slot and controller
  index separately. These identifiers have different lifetimes.
- Inspect the actual retail access ranges together with the symbol map before
  redirecting storage. A DLL cannot safely enlarge a fixed native array in place.
  A source fork must also audit all accesses when changing layout or capacities.

## Simulation and camera

- [batman.cpp](../../src/batman.cpp) splits update and rendering into
  `NuMainUpdateFrame()` and `NuMainRenderWorld()`. The update calls `DoInput()`
  before object management, object update, gizmos and level logic. It supplies
  a two-pad `ThingProcessData` to the game systems. Use these boundaries to
  investigate input injection, authority, snapshots and render-only behavior.
- The main loop obtains `FRAMETIME` from `NuFrameEnd()` and clamps it. Local
  frame timing differs across PCs, and the engine uses random numbers and
  camera-dependent processing. Input-only network lockstep is unproven.
- `GameCam` logic in [legogame/camera.cpp](../../src/legogame/camera.cpp) uses
  `player_positions[2]` and a pair of player focus positions. The lower-level
  [SockSysCamera](../../src/nu2api/socksysall.c) accepts a `player_count`, but
  contains one-player and two-player branches. Audit array capacity and those
  branches before feeding it four positions.
- `PlayersDropInOut()` uses screen position and camera visibility to trigger
  drop-out for separated players. Its behavior must be changed for an online
  player while preserving legal level bounds and scripted camera constraints.
- [game_obj.cpp](../../src/legogame/game_obj.cpp) manages collisions, game-object
  updates, damage and score attribution. Determine which client-side operations
  are safe presentation updates and which can modify gameplay; gate the latter
  under host authority.

## Original network code

The PC build contains generic TT network infrastructure and game-specific
network conditionals. This is a promising starting point, though several core
pieces are absent or limited.

| Source | Observation and decision point |
| --- | --- |
| [V2SessionManager.cpp](../../src/gamelib/net/V2SessionManager.cpp), [gamelib_util_types.h](../../src/gamelib/util/gamelib_util_types.h) | `V2SessionManager` has eight `player_slots`, but retail has no concrete `NetSessionManager` implementation. `Init`, `Host`, `Join` and discovery are empty virtual methods in the base. Supply and test the PC transport or implement a mod session adapter. |
| [TTNetwork.cpp](../../src/gamelib/net/TTNetwork.cpp) | `TTNetwork::Start()` expects an initialized session singleton and calls its `Init()`. `Update()` pumps session, FTP and object system. Trace the listener lifecycle, initialization order and shutdown. |
| [NetworkObjectManager.cpp](../../src/gamelib/net/NetworkObjectManager.cpp) | Replication includes constructor, replica, release, ownership transfer and remote calls. `peer_push[8]` exists, but GUID assignment uses `guid_peers[2]` and two groups of 1024 IDs in `objects[2048]`. Demonstrate host-plus-three-client behavior. Host-only allocation may allow reuse if verified; otherwise use a mod-owned object registry. |
| [netplay.cpp](../../src/legoapi/netplay.cpp) | `SetLevelHack()` initializes two 128-byte buffers. Existing per-level packets record scripted state in episode code. Audit their lifetime, provenance, field types and update paths. Some are specifically written for a single partner or two player masks. |
| [gamepads.cpp](../../src/legoapi/gamepads.cpp) | The network input initialization functions are empty; they cannot be enabled to obtain a working controller transport. |

Existing `netclient` and `nethost` globals affect loading, creature creation,
damage, AI, tagging, and episode scripts. Audit every read and write before
setting them in a live session. For example, `Players_Init()` and
`InitAICreatures()` skip creation on a client. The mod must have a replacement
replication/creation path ready before using that behavior.

The original object manager also receives IDs and messages from peers. Before
feeding it data from the internet, trace and validate every receptor used by
the mod. Check array bounds, GUID allocations, ownership, object class IDs,
payload lengths and event timing. Keep unsupported messages inaccessible.

## Existing mod binding leads

The [same-build co-op mod](research.md#lego-star-wars-online-audit) supplies
additional experiment targets. Its reported runtime tests cover two native
players. Compare the published addresses with our symbol map and verify the
actual bytes and x86 ABI before installing any hook.

| External lead | Local cross-reference / next experiment |
| --- | --- |
| `0x00415770` screen constraint | `KeepOnScreen` in [creature.cpp](../../src/legogame/creature.cpp). It contains special gunship and movement-context handling. Reproduce the two-player camera experiment and preserve authored constraints where required. |
| `0x0040b6d3`, `0x0040b9fa` camera target loads | Both reported reads use `0x007f3b14`, mapped here as `BonusWinner`. [camera.cpp](../../src/legogame/camera.cpp) uses it in target selection. Investigate a local camera-target filter without changing this shared gameplay global. |
| `0x00416190` input hook | Trace the containing mapped function and its callers to determine where native player input is consumed. Compare with `ReadPad` and `DoInput` before designing four virtual sources. |
| `0x00438230` damage hook | Trace damage and object lifetime before selecting a host-side event boundary. Test a repeated damage effect for exactly one death and one drop. |
| `0x0057a580` level change | Our map identifies `GoToNewLevel`; `[0x00951ba0]` is `NewLData`. Use it as a loading lead and prove the native load-complete boundary before applying replicated state. |

Sources: external [camera experiment](https://github.com/alanaraujo-bit/lego-star-wars-online/blob/d84bfc397bce3221e49f16d50ce06bc2ca6b2bc6/research/09-poc-camera.md),
[gameplay research](https://github.com/alanaraujo-bit/lego-star-wars-online/blob/d84bfc397bce3221e49f16d50ce06bc2ca6b2bc6/research/10-sincronizacao-etapa7.md)
and our [symbol map](../../config/symbols.csv). The cross-references are static
observations; local runtime validation is pending.

## Binding inventory for the first experiment

The values below are retail virtual addresses recorded in
[`config/symbols.csv`](../../config/symbols.csv). Use the map and an exact
executable fingerprint to resolve them to module-relative addresses. They are
initial investigation targets; validate calling conventions and function extents.

| Function | Retail VA | Role |
| --- | --- | --- |
| `PlayersDropInOut` | `0x00427ec0` | Active-player lifecycle and two-player camera/dropout assumptions. |
| `NuMainUpdateFrame` | `0x00491d50` | Input and simulation boundary. |
| `NuMainRenderWorld` | `0x004927f0` | World rendering boundary. |
| `GamePads_NetClient` | `0x0054a660` | Empty network setup entry point. |
| `GamePads_NetHost` | `0x0054a670` | Empty network setup entry point. |
| `GamePads_NetReset` | `0x0054a680` | Empty network reset entry point. |
| `ReadPad` | `0x0054ae40` | Per-port input translation. |
| `ReadPads` | `0x0054b090` | Polling loop. |
| `DoInput` | `0x0054b0b0` | Input, pause and drop-in handling. |
| `TTNetwork::Start` | `0x0060e780` | Initialization requires concrete session transport. |
| `TTNetwork::Update` | `0x0060e8b0` | Network update. |

## Investigation output

For every subsystem above, record the verified function or global, read/write
sites, ABI or original allocation size, expected four-player invariant, and
the implementation design. Retain the original values in the binding manifest
so the loader can recognize incompatible builds. Collect host, client and
local synthetic-input logs from the real executable before selecting the final
approach described in the [roadmap](roadmap.md).
