# Magic values: what is named, and what is still a literal

`python3 tools/scan/oddscan.py --magic` ranks the fields that are compared with,
assigned or masked by integer literals. The values of a field get names when
the game itself says what they mean: a config keyword that sets the bit, a
name table indexed by the value, an editor menu label, a Windows SDK constant,
or function names that are indexed by the value. A descriptive name follows
from the use where the use makes the meaning plain. Values whose meaning is
not known keep their literal; the list below says where to look.

`python3 tools/fix/magicnames.py FIELD --names PREFIX` writes the names at every
literal of a field once they are chosen: comparisons, assignments, `case`
labels and masks, also through locals, parameters and function results that
only carry the field (`--dry-run` lists the edits and the values left without
a name). Prove the result like any change.

Bare `type`, `state`, `mode` and `flags` locals and parameters of unrelated
functions share a name, so a ranking by name pools them. `python3
tools/fix/magicnames.py --locals type,state,mode,flags` lists their literals per
`Function:name` (the declaration keys of the carrier analysis: a local by its
declaration, a parameter by its function and position), with the fields each
one is stored from, into or compared with, also through other locals. A local
that only carries a named field is named with it already; for the others the
same `Function:name` is a field argument: `tools/fix/magicnames.py
GizmoBlowupBlowup:hit_type --names BLOWUP_HIT_` names the literals of that
parameter, the arguments passed for it and the locals and parameters that
carry it.

Before a number is named, check whether it is a size or a count:
`python3 tools/fix/sizeofnames.py --dry-run` lists the literals that equal the size
or element count of the object they act on (the length of `memset`, `memcpy`,
`NuStrNCpy` and friends, an allocator's size, a `for` bound over arrays indexed
by the counter, an offset past a record) and without `--dry-run` writes
`sizeof(x)`, `sizeof(*p)`, `sizeof(T)` or, for an unsigned loop counter,
`sizeof(a) / sizeof(a[0])` there (a signed counter keeps its literal: `sizeof`
would make the comparison unsigned). The bounds of signed loop counters
that stay literal this way are decided: they are matched code with signed
counters, so they are not rewritten and not listed as open.
`tools/scan/castscan.py` counts the sites left as `size-literal`;
`--list-multiples` shows sizes that are a multiple of an element size, whose
count still needs a name. Loop counters and sizes are not magic values:
`oddscan.py --magic` leaves out the literals of a variable that a `for` of the
same function initialises and steps (its values are indexes).

The chosen names are in the headers, next to the field they name.

## Still literal (meaning not known yet)

| Field | Values | What is known, where to look |
|---|---|---|
| `STATUS_STAGE_s.step`, other stages | 1-6 | the collect characters stage uses step as a 1-based character index; `Prompt_Alt_Draw` has a case 2 no update sets |
| `STATUS_STAGE_s.type`, 5-7, 24, 27-34 | | the LevelComplete and BonusTime stages and the Stage5/6 ones of the alternate table; their text ids are unnamed globals |
| `gameobject_s.action_movement_state`, other contexts | 1-4 | the force pushed context (2 zapped by lightning, 3 choked, 4 the push cheat) and the deactivated one (2 zapped, 1 mind trick); jump kinds 5 and 7 |
| `AIPACKET.path_connection_state`, other handlers | 0..2 | the tube, door and lift connection handlers count their own steps |
| `gameobject_s.unknown_7b3` | 0..7 | a per-context sub-state; named in the super carry and whip contexts, the others (zip-up, grapple, ledge, jump, batarang) mostly use 0 and 1 |
| `gameobject_s.flags_1fc`, other bits | 0x4, 0x10, 0x20, 0x40, 0x100, 0x400, 0x2000, 0x10000, 0x40000 | 0x4 is set by the player movement update under many conditions, 0x20 when riding a bike (with 0x400 for a cheap zip), 0x2000 when a respawn position is saved off a path; not settled |
| `gameobject_s.flags_1f8`, other bits | 0x2, 0x40, 0x80, 0x100, 0x200, 0x800, 0x1000, 0x4000, 0x20000, 0x40000 | 0x40000 is tested by the pause menu, the network camera and the game update; the sibling build's name `APIOBJECT_STATE_FLAG_IGNORE_DOORS` is unverified |
| `gameobject_s.flags_e20`, other bits | 0x20 (tested to skip an object almost everywhere, cleared by `UpdateGameObjects`; its setter is not in the source yet), 0x1000 (`GizPanel_MoveCode`), 0x1-0x8, 0x4000, 0x20000, 0x80000-0x80000000 | runtime state bits set in code; read each setter |
| `gameobject_s.context_variant_flags`, other bits | 0x8-0x1000 | the jump, punch and combo bits are named; left: 0x100 in the whip, zip-up and dying contexts (the grapple's is `APIOBJECT_GRAPPLE_CLIMB`; the teleport's 0x400 is `APIOBJECT_TELEPORT_REVERSE`), 0x20 (security door, zip-up), 0x1000 (jump, sets flags_e24 0x8000), 0x8 and 0x10 (the combo's second event frame) |
| `gameobject_s.flags_ef0`, `flags_ef4`, other bits | bit sets | runtime state bits set in code, no keywords; the sibling build's names are guesses |
| `gameobject_s.portal_flags`, other bits | 0x20, 0x400, 0x1000000, 0x20000000 | 0x20 is set by every attack and engage action and 0x400 by AttackOpponent and PressActionButton (`LightSabreComboCode` tests it); 0x1000000 by `JediBStartPhase`, 0x20000000 by UseWeapon; no reader settles them |
| `GIZMOBLOWUP.status_flags`, other bits | 0x400, 0x1000, 0x10000-0x400000, 0x1000000, 0x2000000 | 0x400 and 0x1000 are hit types 10 and 12; 0x10000 makes `GizmoBlowupEarlyUpdate` recompute the mid point; 0x20000 is the decal after the blow up; 0x80000 waits for the animation's end frame |
| `GIZMOBLOWUP.draw_flags`, other bits | 0x2000, 0x4000, 0x10000, 0x10000000 | 0x10000 lets a hit of type 0 through `GizmoBlowUp_Hit`, 0x10000000 adds explosion flag 0x8, 0x2000 with SHARED_PLATFORM chooses the platform instance, 0x4000 is passed to `GameAntinode_RegisterAntiNodeUsingData` |
| `gameobject_s.flags_e24`, other bits | 0x70000 (a 3-bit vehicle hit flicker) | `SetFlicker` clears it, the vehicle movement reads it as a value; its setter is not in the source |
| `bolt_s.flags`, other bits | 0x200, 0x1000, 0x20000, 0x100000, 0x800000, 0x4000000, ... | 0x200 makes a one-point bolt (its collision radius is the full radius); 0x1000 orients the effect along the bolt |
| cheat flags, other bits | 0x2000, 0x40000, 0x100000, 0x200, 0x400000 | 0x200 and 0x40000 turn on the two pickup detectors (`detectors` bits 1 and 2), 0x100000 a deflect for active players in `Bolt_HitGameObjects`, 0x400000 a force speed; the cheat config is not among the retail files |
| cheat indices (`Cheat_IsOn`) | 0..0x2c | come from the game's cheat config file, which is not among the retail files here |
| `AIPACKET.flags`, other bits | 0x400, 0x10000, 0x800000 | 0x400 is set at the end of the circle movement and 0x800000 by the special move hooks when they choose the destination themselves (both cleared every update, no reader in the source); 0x10000 is set once the Initialise state ran and cleared by `InitPlayerAI`, no reader |
| cut scene instance `flags_88`, other bits | 0x40000, 0x3e000 (the 5-bit repeat_count) | 0x40000 makes the camera, character and rigid systems run with the frame counted from the end; its setter is not in the source |
| `NuSound3PlayStereoV` tags 9, 11, 12 | 9, 11, 12 | tag 9 carries a track's pitch at one caller but defaults to -1 and is cleared by tag 12 for one-shot streams; 11 sets `option11` |
| `mode`, `state`, `type`, `kind`, `index` (locals and parameters) | | many unrelated locals share these names; name per function where the callee says what it takes |
| `pushblock_s.packed_state_flags`, other bits | 0x1-0x800, 0x38000 (a 3-bit snap index), 0x4000000, 0x8000000, 0x10000000-0x40000000 | 0x4000000, 0x8000000, 0x20000000 and 0x40000000 are editor booleans `edpush_Load` reads without labels; the low bits are push and snap state in `UpdatePushBlocks` |

## Fields with many literals

`python3 tools/scan/oddscan.py --magic` lists every field and bare local with its literal sites, values and
files, most used first. The largest groups of what is left are runtime state bits of `gameobject_s`
(`flags_e20`, `flags_ef0`, `flags_ef4`, `flags_1f8`) set in code without a keyword; bare `flags`, `mode`,
`type`, `result` and `index` locals of unrelated functions (`tools/fix/magicnames.py --locals` lists them per
function); and values that are not magic: colours and colour components, USB device ids, character codes,
model and debris indices of tables loaded at run time, and element counts.
