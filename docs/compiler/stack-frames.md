# Stack slots and frame size

Read from c2.dll (`StkStackAlloc`, `CollectStackElements`, `ColorStackElements`) and confirmed by
micro-tests. This replaces the earlier rule I71.

- Every stack value (local, parameter, compiler temporary) is counted once per operand occurrence in
  the final code. Loops do **not** weigh more here. Counts are taken **before** equal code is merged.
- Values are sorted by size ascending, then count descending. Between equal size and count the one
  whose **last** reference comes earlier is first, in source operand order (the operand sort of
  [x87 code](x87.md) may reorder the emitted loads afterwards). First use and declaration order play no part.
- Slots are made in that order. A value joins the newest slot whose users it does not overlap in
  lifetime and whose size is at least half its own, else it opens a new one. Lifetimes are the
  compiler's liveness, not source scopes. A local whose address is taken overlaps everything.
- The slots are re-sorted (count per byte, descending, ties permuted) only when the frame exceeds 0x80
  bytes or the function has a `/GS` cookie. Below that the creation order stays: integers below a
  12-byte vector whatever the counts, then by count. The first slot lies at the lowest address.
- Locals may be packed into a parameter's home slot when the function has no cookie: the parameter
  must be referenced at all, and every read of it from the stack must lie in the function's **first
  basic block**. If the frame is still 0x70 bytes or more afterwards, the packing is undone. A struct
  parameter never lends its slot. A one-byte local may land in a dead parameter's home, so a byte
  local at a parameter offset is not an assignment to the parameter.

Read our slots from the `/FAsc` listing (`_end$ = -12`, block locals as `_alpha$106101`, temporaries as
`tvNNN`; `whyline.py` writes one) and name each retail access with them. What the frame says about the
source:

- **Another frame size** is another number or size of stack values or another overlap of lifetimes: one
  local reused for two purposes against two locals, an inline helper's by-value parameter or result, a
  value that got a register on one side.
- **A slot permutation** in a frame under 0x80 names two locals whose operand counts or last uses are
  the other way round. Count the stack operands per slot in retail first. Usually one local against
  two: a value stored back into an existing variable (`radius = radius * k; f(-radius)`) where the
  original used a fresh local, or the reverse (`ClassEditor::FocusSelected`). With equal counts swap the
  operands of the last expression that uses both (`Action_RaceOpponent`). Where retail's order cannot
  come from the counts visible in its code, the source repeated a test of that local on several paths
  that VC8 merged (`GizTurrets_OpponentSelection`: the distance test written in each branch instead of
  one shared test behind a `goto`). Values that share a retail slot are one variable (`Signals_Draw`,
  `KaminoE_UpdateSlave1`); roles swapped between two slots mean the source used the variables the
  other way round (`SlowWeaponIn`: clamp `finish` to `end`, not the reverse).
- **A parameter's home slot.** Retail without a frame, writing a local into `[esp+4+4k]` where ours has
  `push ecx` and a slot of its own: the original read parameter `k` before any branch, typically
  `T *typed = (T *)param;` at the top (`edpartChangeDebrisPerSec`, `cbPtlChangeCutOff`). A frame 4 bytes
  larger in ours with float temporaries of an inlined helper, where retail uses the home slot of a
  parameter that lives in a register for the whole function: the parameter was copied into a local at
  the top (`i32 packed = colour;`) and so died in the first block (`OccluderDrawTriangle`). A local
  that takes a parameter's slot in ours while retail gives it its own: the local was declared before the
  declaration that reads the parameter (`NetworkObjectManager::SendPushMessage`).
- **Space nobody uses.** A frame larger by `4n` next to a loop of calls whose results ours discards: the
  results went into a local array that VC8 kept after removing the dead stores
  (`PC_INPUT_RUNTIME::SelectConfiguration`). A dead zero store into an otherwise unused slot: a small
  struct built in a local with `memset` and then copied (I75). A 16-byte gap after three 4-vector rows:
  a whole matrix with rows 0 to 2 used (I84).
- **A `/GS` cookie** appears for a local array of 1 or 2 byte elements longer than 4 bytes, or a struct
  that holds one. A cookie in ours only is an invented byte array; in retail only, a missing character
  buffer.
- **Initialisation position.** `i32 n = 0;` at the declaration can give a stack slot and a store at
  entry where `n = 0;` right before the first use gives a register (`GameObjectRotation`). Where a loop
  counter is initialised (`index = 0;` before the guarding `if`, or in the `for`) can move other
  variables between register and stack (`Action_SetMaxMovementRange`).
- **Block scope of an address-taken local.** An address-taken local declared inside the block that
  uses it only conflicts with other values while that block runs; at function scope it conflicts with
  everything. When retail lets a temporary share its slot, declare it in the block
  (`CutSceneLocatorDebrisUpdate`).
- **Ternary against if/else.** `x = c ? a : b;` and the if/else that assigns `x` on both arms give
  different slot sharing. When the slots are wrong around a `?:`, try the if/else form
  (`FindNearestGameObject`).
- **Merged assignments still count.** Slot order can need one more reference than the final code
  shows: an assignment the source wrote on two paths, which VC8 merged into one store
  (`GizmoBlowupCheckProximity`).
- **Entry store order.** In small frames the declaration order of initialised locals sets the order of
  their stores at entry, even when the slots already match (`GizmoBlowupCheckProximity`).
- **A separate local per case.** A frame larger than ours by one vector can be a case that used its
  own local instead of reusing another (`CutTriggerEntryTestMtx`, `NUVEC base`).
