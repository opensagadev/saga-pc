# Four-player online co-op

**Status:** Research and development plan. A same-build two-player mod has been
identified, and our four-player runtime feasibility remains unverified.

## Goal

Extend *LEGO Star Wars: The Complete Saga* for Windows so four friends on four
PCs can play together over the internet. Every participant runs their own game,
controls one character with their own keyboard or controller, sees the other
three players in the same world, and participates in combat, puzzles, character
switching and progression.

One of the four players hosts the session. The host owns the shared game state
and selects levels and save progress. Guests join the host and see the same
results on their own PCs. All participants own a copy of the game and supply
their own game files.

## Design goals

- Support one to four participants, including the host; one human per PC.
- Start with the GOG x86 executable documented by this repository.
- Support the original authored level camera on each PC. Initially keep players
  in the same area and within a distance that its camera and loading system can
  support. Explore individual player framing after the shared view is stable.
- Use the actual gameplay systems for player control, interactions and character
  abilities. Extra players must have the same opportunity to affect the world.
- Preserve shared progress in the host's save. Guests can leave without changing
  their campaign saves.
- Make connection failures, incompatible versions and unsupported levels visible
  to players, and provide a clean way back to the title screen.

## First playable release

The first release targets an allowlist of verified hub and on-foot Free Play
areas. It must support a complete four-person session from host and join, through
combat and puzzle interactions, to returning to the hub. A direct connection by
IP address or private network is sufficient for the initial playable release.
The public alpha must offer a straightforward host/join flow across home
networks without manual router configuration. Evaluate relay and private-network
options during development.

Story, vehicle levels, bosses and bonus modes require a compatibility pass.
Some story scenes may supply fewer than four characters or assign mandatory
roles to exactly two characters. The eventual goal is a four-player campaign,
with explicit per-level adaptations where required. Host migration, public
matchmaking, voice chat, local split-screen and cross-platform play are outside
the initial scope.

## Development approach

Develop the mod as its own artifact and repository or dedicated downstream
branch. Begin with the [research and triage findings](research.md). LEGO Star
Wars Online targets the same executable fingerprint and provides source for an
experimental two-player DLL. Reproduce its documented baseline and evaluate
which loader, input, camera and lifecycle code can be reused. Use our
decompilation and symbol map to verify x86 ABI and engine behavior.

Follow the [automated QA workflow](validation.md#automated-regression-workflow)
from the beginning, with game-independent sync tests and scripted real-game
clients. Keep every verified fix as a regression test.

Four-player support may require extensive storage and control-flow changes in
the engine. If the local prototype demonstrates that binary patches are too
invasive, switch the mod to a dedicated source-based build derived from
`saga-pc`. Prove that build can run the chosen retail levels before relying on it
as the baseline. Favor source changes for systems with many interacting
two-player assumptions if that baseline is viable. This decision is made in
milestones 0–1 with evidence from both approaches as needed.

The existing [Matching and Debug builds](../build-kinds.md) have identical game
behavior and serve decompilation work. Any mod-specific build, implementation,
patch table or test fixture belongs outside those build inputs. Follow the
upstream [contribution workflow](../../CONTRIBUTING.md) for independently valid
decompilation fixes. The mod does not ship proprietary game files or a patched
retail executable.

The first standalone artifact is in [`mod/`](../../mod/README.md). It currently
checks the local executable fingerprint and writes diagnostics; it has not yet
been loaded in the supported Windows runtime.

## Architecture at a glance

```mermaid
flowchart LR
    B[Guest PC 2] <-->|Input / game state| H[Host PC 1]
    C[Guest PC 3] <-->|Input / game state| H
    D[Guest PC 4] <-->|Input / game state| H
    H --> W[Authoritative game simulation]
    W --> S[Host campaign save]
```

The host simulates the world and four player input streams. Guests render the
shared world, predict local movement where possible, and receive authoritative
state and events from the host. Each session participant has a stable identity
separate from the character they currently control. The actual engine camera,
rendering and animation remain responsible for presentation on every PC.

## Planning documents

| Document | Purpose |
| --- | --- |
| [Research and triage](research.md) | Game identity, prior co-op work, source audit and upstream handoff. |
| [Engine investigation](engine-investigation.md) | Existing symbols, data limits, gameplay assumptions and investigation tasks. |
| [Architecture and protocol](architecture.md) | Host authority, input flow, replication, lifecycle, camera and persistence. |
| [Implementation roadmap](roadmap.md) | Sequenced work packages, dependencies, deliverables and acceptance gates. |
| [Validation and compatibility](validation.md) | Runtime setup, four-player test matrix, network targets and campaign compatibility criteria. |

## Definition of done

Four players on four different PCs can join a session, independently move and
fight, use complementary character abilities to complete a supported level,
switch characters without stealing another player's control, successfully
transition to the next area or hub, and disconnect or reconnect at a safe point.
An automated multi-client suite demonstrates agreement in character ownership,
studs, enemies, puzzle progress and level state at matching host ticks. The host
can save and resume the supported campaign progress. Expanded campaign coverage is tracked explicitly instead of inferring
playability from the decompilation's matching percentage.
