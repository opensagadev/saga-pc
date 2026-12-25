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
- **A frame 4 bytes larger and one scalar in a slot of its own next to the first slot**, although its lifetime is
  over before or starts after the others: it is element 1 of a two-element array whose element 0 got a
  register. The array (size 8) is coloured last and joins the first slot, so the scalars that come before it
  spread over the other slots (`ScanWallSplineTerrain`: `i32 material[2]` for the two material bytes).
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
- **Two hoisted conversions with their slots swapped.** `(f32)a` and `(f32)b` used twice each in a loop and
  moved to its preheader: the temporary of the one that occurs FIRST in the loop body gets the lower number
  (the lower slot, and the earlier reload behind a call at the loop's start), while the preheader converts
  first the one whose SECOND occurrence comes first. Retail with the slots and the reload order of `b, a`
  and the conversions in the order `a, b` had both values named once more ahead of the visible uses, in
  code that leaves nothing: the arguments of a deleted call are evaluated from the right, so
  `Trace("...", a_f, b_f)` in front of `a, b, a, b` gives the sequence `b, a, a, b, a, b`
  (`PostBlur7x7Low`, with `COMPILED_OUT_DEBUG_PRINT` from `src/decomp.h`, an empty variadic function; an unused local, an empty
  two-parameter inline function and a dead statement under a zero flag do not act).
  Such a call does not move register priorities: integer variables, fields and sums as its arguments
  leave every candidate where it was (`HothBattleE_Panel`, `CustomiserDrawNameEditor`,
  `NuDisplayListRndrSpecial`). With a pointer or an array as an argument the call is no longer deleted.
- **A parameter's home slot.** Retail without a frame, writing a local into `[esp+4+4k]` where ours has
  `push ecx` and a slot of its own: the original read parameter `k` before any branch, typically
  `T *typed = (T *)param;` at the top (`edpartChangeDebrisPerSec`, `cbPtlChangeCutOff`). A frame 4 bytes
  larger in ours with float temporaries of an inlined helper, where retail uses the home slot of a
  parameter that lives in a register for the whole function: the parameter was copied into a local at
  the top (`i32 packed = colour;`) and so died in the first block (`OccluderDrawTriangle`). A local
  that takes a parameter's slot in ours while retail gives it its own: the local was declared before the
  declaration that reads the parameter (`NetworkObjectManager::SendPushMessage`).
- **A value with a slot of its own that sorts like a parameter.** The original adds `x` before the value (key below
  the parameter `x`), yet the value has a local's slot and no parameter home is used for it: a dead parameter was
  reused for a field, and the field is read a second time in the next statements (`width = picker->width;
  graph_width = picker->width - 60;`). The two loads become one compiler temporary, which gets its own slot, while
  the sums keep the order of the parameter's number (`eduicbRenderGraph`).
- **A local loaded from a slot before any store to it.** Retail reading a pointer local from a slot
  that holds a parameter or an earlier temporary (`mov ebx, [esp+0x24]` where ours has `xor ebx, ebx`)
  and a frame 4 bytes smaller: the original left the local uninitialised (`void *previous;` assigned
  only inside the loop), so it shares the slot and starts with whatever is there
  (`ClassEditor::UpdateSelectedObjects`).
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
  Behind an early `return` there is no such block. If retail lets such a local share a parameter's home
  with a temporary from before the guard, the source had an enclosing `if` with the locals inside
  (`KillParts_SpeederBike`: `pitch` in the home of `params`).
  Two address-taken locals used in each of several sibling arms, whose slots retail swaps from one arm
  to the next, were declared in each arm's block: the copies share the two slots in the order of their
  last references (`edanimDoInput`: `special` and `position` per mode).
- **An address-taken local that shares a slot with a later scalar: the callee is in the same unit.** VC8
  sees in the callee's body that the address does not outlive the call, so the slot is free afterwards.
  With the callee in another file of ours the frame is 4 bytes larger. Move the callee into the caller's
  unit (`NuGetVertexDeclaration` and its slot search `PCVertexDeclarationFindSlot`).
- **Ternary against if/else.** `x = c ? a : b;` and the if/else that assigns `x` on both arms give
  different slot sharing. When the slots are wrong around a `?:`, try the if/else form
  (`FindNearestGameObject`).
- **Merged assignments still count.** Slot order can need one more reference than the final code
  shows: an assignment the source wrote on two paths, which VC8 merged into one store
  (`GizmoBlowupCheckProximity`).
- **One body behind an odd negated condition.** `if (!(a > k) || b <= a) { A } else { B }` can be two
  levels in the original, with `A` written twice: `if (a > k) { if (b > a) { B } else { A } } else { A }`. VC8
  merges the two copies of `A`, but each of its stores counts twice, which orders the four tied slots and
  the entry stores of the result (`NewCast`, the last water branch: 69 -> 33 differing lines).
- **Entry store order.** In small frames the declaration order of initialised locals sets the order of
  their stores at entry, even when the slots already match (`GizmoBlowupCheckProximity`).
- **A one-byte parameter.** Two locals packed into two parameter home slots the other way round, in a
  function that reads one of those parameters as a byte (`cmp byte ptr [esp+14h], 0`): that parameter
  is `bool` (or `u8`), not `i32`. Its home is a one-byte value for the slot sort, and the locals go to
  the homes in another order. `SoundVoiceManagerPC::SetVoice(i32, bool spatial, f32, i32)`; the callers
  push the same constants.
- **Entry stores in another order with the slots right.** The stores follow the assignments: write the
  first assignments in retail's store order (`GizObstacles_GetBestBoltTarget`: `best`, `previous`,
  `previous_position`, `best_position`). A struct copy counts as one assignment at its place, though its
  member stores are spread among the others: retail's `previous = NULL` store in front of the last
  member store of `aim = *direction` means `previous` was initialised first (`TargetGameObject`). A
  constant whose load stands before two other stores but whose own store comes after them is the same
  case: move those two assignments in front, not the constant's behind them
  (`Action_DynamicCameraCut`: `have_camera_position`, `use_current_position`, then `borders = 1`).
- **`?:` against `if`/`else`, counted.** Each assignment statement is one reference of the variable,
  so `x = c ? a : b;` is one where `if (c) x = a; else x = b;` is two, even when VC8 emits the same
  code for both. That moves `x` in the slot order (`GizmoPickups_CollideList`: `radius_x` and
  `radius_y` change places).
- **A slot permutation after a change elsewhere.** Two spill slots that swap when a loop gets its own
  index, with no stack value touched, are a tie in the sort broken by variable numbers: try the other
  loops ([Base and index order in an address (U1)](registers.md#base-and-index-order-in-an-address-u1)).
- **A separate local per case.** A frame larger than ours by one vector can be a case that used its
  own local instead of reusing another (`CutTriggerEntryTestMtx`, `NUVEC base`).

## A cookie only retail has: an array that is never read

`/GS` protects a function when it declares an array with elements of one or two bytes and more than four
bytes in all (`char[5]`, `u8[12]`, `i16[6]`); the front end decides this before any optimisation. If every
store to the array is dead, the optimiser removes the stores and the array's bytes are never touched, but
three things stay: the frame (array size rounded up, plus four bytes for the cookie), the cookie code at
entry and at every return, and the strength-reduced pointer of whatever the dead store read
(`mov edi, offset table` before the loop, `add edi, 0x28` in it, never dereferenced). A store with a
constant index does not keep the array (it is split into scalars and no cookie is made); the index has to
be a variable.

- **A dead vector that retail stores to** (`fstp [A]; fld [A]; fstp [B]` per component, `A` never read, frame 16
  bytes larger): `A` is the second element of the array whose first element is passed on by address.
  `NUVEC4 points[2]; points[0].x = points[1].x = position->x; ... NuVec4MtxTransformVU0(points, points, &matrix);`
  keeps the stores to `points[1]`; two separate locals lose them, also through a pointer (`TerrainSkin`, 90.6 -> exact).

`HothBattle_StartNewWave`: retail has `sub esp, 0x10`, the cookie, and in the spawn loop a pointer that
walks `melee.waves` (start `&melee.waves[0]`, step 0x28) and is never used. Our source had no local array.
`u8 is_atat[12]; ... is_atat[type] = melee.waves[type].character_id == id_ATAT;` in the loop gives all of
it. What the marks fix and what they leave open:

- the array: 9 to 12 bytes of one-byte elements, or 5 or 6 two-byte elements (frame 12 + 4);
- the start of the dead pointer is the lowest member offset the dead statement read (offset 0,
  `character_id`; a statement reading `remaining_count` and `active_count` starts it at +0x14);
- the scratch register of the next temporary tells how many temporaries the removed statement took
  (the rotation is not rewound): the loop bound is loaded into `EDX`, two turns after the call. One
  load of `character_id` stored as it is takes one turn (`ECX`), a compare against a global id takes two.

The stored expression itself is a reconstruction; several two-temporary expressions on `character_id`
give the same bytes. The sibling `HothBattleE_UpdateWave` has a `char state[16]` that is used.

## The element list, traced

`python3 tools/matching/c2trace.py slots <unit> <function>` (needs gdb) prints the slot colouring
value by value in the order it runs: source lines, size, the reference count the sort uses, each slot
the value tried and why it was refused (too large, or a lifetime overlap with a named user), and the
slot it joined or opened. Then every value grouped by the slot the listing gives it and sorted by
offset: name (`tvNNN` for a compiler temporary, `name$NNN` for a block local), size, count, the
position in the sorted list (size ascending, then count descending), the slot number after the sort
and whether its address is taken (it then overlaps everything), with the permutation of a sorted
frame. `--retail` adds retail's stack operands of the same function by offset next to ours, with
access counts and marks where they differ; retail's esp is tracked through the code, so after a
branch with different depths or a callee that pops without saying so in its name the offsets are
unreliable (the check line counts the named operands that land on their slot). Reading it: name each
retail access with our slots; a permutation in a small frame is a count or last-use question between
the two values with the swapped positions, a permutation in a sorted frame (over 0x80 bytes or with a
cookie) a density question. What the list showed beyond the rules above:

- **References are collected from the instruction stream as it stands at stack packing**, block after
  block, the sources of an instruction before its destination. Later tail merging does not take
  references back: three copies of one tail give three times the count
  (`GizmoBlowupCreateStuff`, `direction` 24 for 8 visible operands). An element moves ahead of its
  equals the moment its count passes theirs, so between equal counts the one that **reached** the
  count first is first.
- **Sorted frames** (over 0x80 bytes or with a cookie) go through `QSortColors`: the middle colour is
  swapped to the front as pivot, colours with a strictly higher `count * 1000 / size` (integer
  division) are swapped forward, the pivot is put behind them, the left part recurses and the right
  part loops. Colours of equal density therefore come out in a fixed permutation of their creation
  order, not in that order. Cookie frames compare the buffer level first (buffers highest). So in a
  sorted frame **equal-density scalars are placed by the order of their last references, which
  follows the statement order**: `DeflectPart` has four locals with two references each (read from
  the part, stored into `params`); created `special, radius, type, flags` they come out `type,
  radius, special, flags`, and retail's `special, type, radius, flags` needs the stores written in
  the order `start_radius, part_id, special, flags`. When only slots of equal density are permuted
  in a frame over 0x80, reorder the independent statements that hold their last references; the
  same reorder fixes the order of the loads that feed those stores.
- **A vector at a 16-byte multiple with a gap above it.** In a function with `and esp, -16`, retail's
  frame is larger by 4 to 16 bytes, one 16-byte vector lies at a multiple of 16 from the frame top
  where ours does not, and unused bytes sit above it and at the frame bottom: that vector is
  `__declspec(align(16))`. One aligned vector moves all the 16-byte ones below it
  (`RTLHelper::Process`: `difference`). An aligned local without a stack slot does not align the frame,
  and an aligned pointer takes 16 bytes. For `VuVec` and `VuMtx` the alignment belongs to the type, not
  to the variable: it also gives the padding of a class that holds them behind its vtable pointer
  (`EdManipulator`) and aligns the unnamed results of the by-value operators (`EdManipulator::DrawAxis`).
- **An aligned frame that no local explains.** Retail has `and esp, -16` but no local at a multiple of
  16, and the unused bytes at the frame bottom fill the saved registers up to 16: an inlined callee of
  the same unit declares an aligned local in an arm that folds away at this call site, and the frame
  keeps the alignment. `ClassObject::Set` calls `member.GetAttributeValue(EDREF_ATTR_NAME, ...)`,
  which inlines `EdRef::GetAttributeData`; its `NUMTX` arm needs attribute bit 8, so only the
  alignment stays. An aligned `member` instead put the whole frame 16 bytes higher.
  The other cause is an aligned vector initialised with constants whose uses all fold away:
  `PostGaussianKernel` is the DirectX SDK sample's Gaussian kernel, whose `white` vector (all 1.0)
  multiplies the weight. The `(f32)i` conversions written at each use, as in the sample, also give its
  store and reload of both arguments before the inlined weight function.
- **Two scalars that never share and a hole next to them.** In a sorted frame two 4-byte values with
  disjoint lifetimes (one shared slot in ours) lie side by side behind a much larger colour, with
  4 unused bytes after them: they are members of one 12-byte local, which is one element with the
  density of all its references over 12 bytes (`DrawRipple`: `size` and `minus` are `extent.y` and
  `extent.x` of a `NUVEC`, 4 references over 12 bytes, sorted behind `corners`). Check the density
  arithmetic: the pair must fit between its neighbours as one element and not as two.
- **Locals in two parameter homes the other way round** (`PlayerOpponent`): the parameter colours
  come first in list order, and each local takes the first home it does not conflict with. The swap
  needs one more reference of the other parameter than the final code shows: the entry reference
  every parameter of a `static` function has
  ([where a parameter is loaded](registers.md#where-a-parameter-is-loaded-round-75)). Exact with
  `static`.
- **Orders that the visible operands cannot give.** Where retail's creation order needs a variable
  with fewer final operands in front of one with more (`GameDisplaySettings`: `alpha` with 3 in front
  of `bottom_g` with 4; `FireCode`; `GizmoPickups_CollideList`: `radius_y` needs 4 against 3), the
  source had more copies of a statement than the final code shows (if/else per arm, a tail written
  twice). The rewrite then often moves an x87 pair
  (`GizmoPickups_CollideList` with both `radius_y` ternaries as if/else has retail's slots and one
  swapped `fld`/`fadd` pair).
- **A loop step written in the `for` header.** In a sorted frame two loop variables with equal counts
  come out in the order in which they reached their last count. `HubDrawArcadeMenu` has `i` and `y`
  with four references each; with `y = y - 0.175` as the last statement of the body `y` reaches four
  first, and retail's order needs `i` first: the step was `for (...; ++i, y = ...)`, which puts the
  increment of `i` ahead of the update of `y` in the stream at stack packing although the final code
  stores both in the same order.
- The aligned-vector rule applied to `AiRndrLine3d` (`first`, `second`: exact) and
  `OcclusionManager::AddOccluder` (`normal`: 40 to 2 differing; the two left are the return-value
  temporaries of `NUVEC4::operator-`, which retail keeps at 16-byte multiples 16 bytes apart; an aligned
  typedef as return type and named aligned locals for the differences did not reproduce it).
- Open: `Attracto_MoveCode` reaches retail's layout when
  `radius`, `distance` and the temporary of the deposit block come before `red`, `green` and `blue` in
  the element list (all count 2, so their references must come first in the stream), which no source
  order tried gives.
- **A result vector that shares a low slot.** `*F(&out, ...)` where retail passes a compiler temporary that
  shares the slot of a finished vector: `F` returns the structure by value (`NuMtxGetScale`); a named
  `out` local conflicts with every address-taken local and gets a slot of its own (`NuGCutCharAnimProcess`).
- **One 4-byte value behind an 8-byte slot, frame 4 bytes larger.** It is the last member of a 12-byte
  vector that joined and widened the slot (`SarlaccPitB_Update`: `position.z`).
- **Locals that share a slot in retail and not in ours are one variable.** Map every retail slot to our
  names, then merge: loop counters used by all loops (`pathEditorCreateSpecialRouteData`,
  `pathEditorCreateData`), one distance variable (`AIMoveToDestination`). Two elements of our array in
  slots that are not adjacent are two scalars.
- Declaration order was tried again on a real case (11 positions of one vector in
  `EdDrawPolyArrow`): no change in slots or x87 order.

Census of the non-exact functions with `[esp+N]`/`[ebp-N]`, `sub esp` and `and esp` hidden: 29 have
no other difference, 16 one more differing instruction, 53 two. Of the 29:
2 are no stack cases (branch encodings), 3 are x87 or operand order seen through two slots of one
variable (`Shop_GetInput`, `EdClassInterface::DistanceToObject`, the rest of `EdDrawPolyArrow`),
9 have another frame size (the aligned-vector and aggregate cases above, `CubeImpact` +16 and
`NuRndrArenaAddEllipsoidVolume` +32 with an unused block of 16 and 36 bytes, `FireCode` +4, two
editor functions 16 bytes too large in ours), and the rest are permutations or other sharing in an equal frame (sorted frames: tie order; small frames: counts before merging).

## A zeroed 8-byte local in a parser: the cleared temporary

Retail zeroing two adjacent stack slots with one `xor` (`mov [esp+0x14], eax / mov [esp+0x18], eax`)
in a `*_Configure` parser, one slot then counted in memory (`add dword [esp+0x14], 1`) and the other never
read, while the item pointer stays in a register and both are stored to the buffer at the end = the system
structure was built in a local: `memset(&temporary, 0, sizeof(temporary)); temporary.items = buffer;
cursor = temporary.items; ... ++temporary.count; ... *system = temporary;`, the sibling form of
`Missions_Configure` (`SpecialMiniKits_Configure` exact; the `memset` written behind the buffer
alignment).
