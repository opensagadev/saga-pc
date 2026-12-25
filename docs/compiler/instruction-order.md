# Instruction order (I4)

VC8 keeps independent statements in source order with four exceptions: a test moves up, merged
bitfield stores move down, a store to a static global floats, and a single-use value sinks to its use.

**A test moves up.** The `test` or `cmp` of an `if` is emitted directly after the last instruction that
changes the flags, ahead of the `mov`, `fld` and `fstp` of the statements between. It stays next to
the jump when one of these lies between: a loop (also one VC8 unrolls completely), a call or another
branch, or a store that may change the tested value (through another pointer, to a global, through a
local pointer; stores to other members through the same pointer, `memcpy` and struct copies into a
member do not stop it).

```c
p->g &= ~0x15;                 /* and  [eax+28], ~0x15                       */
p->a = q->a - p->d;            /* test byte ptr [eax+24], 0x80   <- moved up */
p->b = q->b + p->d;            /* fld / fsub / fstp ...                      */
if (p->fl & 0x80) k(p);        /* je                                         */
```

So a test retail has early and we have late names a barrier our source has and the original did not:
`AddPart`'s five zero stores were a loop in ours; written as five statements the test moves up.

**A calculation sinks past an early return.** Values that only the code behind `if (!p) return NULL;`
uses (sums, masks, even a call of a static helper without side effects) are calculated behind the
return. They stay in front when paths meet between the calculation and the return: retail's
`RadFmvCreateTiled` calculates everything before `malloc`, and does so with a clear that has its own test,
`if (image) { memset(...); } if (!image) { return NULL; }`; the two tests become one jump. A remainder
and its quotient were never moved.

**Order of a run of field stores.** After such a function has its registers, the emitted order of the
stores says little about the source; two other things do. Spilled values of equal count get their slots by
their last reference ([stack-frames.md](stack-frames.md)), so the slots list the source order of the stores
that read them. Loads that all go through one scratch register follow each other in the source, and a value
that stays live in it (one tested afterwards) ends the run. Both together gave the 14 stores of
`RadFmvCreateTiled`, mostly the order of the structure.

**Two bitfield stores merge late.** `p->b13 = 0; p->b15 = 0;` becomes one `and` placed after the first
instruction of the next statement (`fld [eax+12] / and [eax+16], 0xffff5fff / fadd G`); the mask form
`p->flags &= 0xffff5fff;` gives the `and` first. A multi-bit `and`/`or` behind one instruction of the
next statement marks a bitfield in the original (`PreResetCode`, player flags at 0xe24).

**A static global can be moved past anything.** VC8 has no type-based alias analysis: an ordinary global
is reloaded after every store through a pointer and its stores stay in order. A global that only its
file can see (`static`, address never taken) is neither, so its stores move past loads and calls and
its value stays in a register across stores through unrelated pointers.
- Retail storing a global one or two instructions later than ours, or keeping a global in a register
  across stores through a pointer, says the global is `static` (`EmperorFightA_Reset`,
  `CharScenes_Init`, `bgProcWorker`), also when a header carries an `extern` for it (`active_menu`).
  The reverse (reloads after every store) says external linkage.
- Decide per global with all users checked. Bulk `static` on all single-file globals lost far more
  than it gained, and removing `static` from our statics lost 190 exact functions, so the statics we
  have are right. A global that improves some users and worsens others can still be static when the
  worse users keep a local copy of it (`gp_cam`: write `gp_cam->...` directly).
- `static volatile` combines both properties (`debris_control_stack_lock`).
- Members of one global struct block each other, separate globals do not: with a variable index a
  store to `State.b[i]` may change `State.a[i]`. Retail comparing one array before storing the other
  means two globals, not one struct (`LSW_Hub_InitAI`, 0x87b49c and 0x87b4ac; not changed).

**A volatile store holds back the last argument push.** Before a call VC8 normally emits all argument
pushes and then the preceding global stores; a store to a `volatile` global keeps the last push between
the stores. Retail pushing the last argument before two or three global stores, ours between them,
means the last stored global is not volatile in retail (`LevelStreaming_Update`, `abort_load`). Reads of
a `volatile` are never folded into a memory operand (I66).

**A value used once is computed at its use, a value used twice where it is defined.**
`int x = <expr>; ...; use(x);` with one use is substituted into the use. It moves down past calls and
stores as long as its operands cannot change: parameters, locals and constants cross everything; a
memory load stops in front of the first call or store that may alias. With two or more uses the value
is computed at its definition. An expression written out twice is computed once at its first
occurrence, and its operands then have two uses and stay. So:
- retail computes early what ours computes at its use: the value had two uses in the original (the
  expression written out at each use, or the local read once more): `NuRndrLineRect2di` is exact with
  `fx + fwidth` and `fy + fheight` written at each use;
- retail computes at the use what ours computes early: the original had one use;
- `x = b->x; y = b->y; z = b->z; a->x = x; a->y = y; a->z = z;` loads y, z, x then stores x, y, z;
  `a->x = b->x; ...` gives load and store pairs in order;
- `= 0` statements that come after float conversions in the source are hoisted before them
  (`NetReplicator` constructor).

**What the order does not depend on** (not worth trying): independent stores, load and store pairs and
calls keep their order; the operands of a commutative integer operation are sorted ([x87 code](x87.md)); the
order of independent single-use definitions; where the source first names a parameter (it is loaded
one instruction after the load that precedes its first use); the order of prologue pushes and
epilogue pops, which follows the registers. Call arguments are evaluated right to left and pushed one
load late; pushes that come earlier are register pressure. Folding single-use locals or hoisting
repeated loads in bulk is not a lever either: about half of such edits change nothing and the rest go
both ways.

**Two stores of the same value.** `a = b = 0;` stores `b` first and leaves the stack slots where [Stack slots and frame size](stack-frames.md) puts them; two statements store in statement order and also mirror the slots. Use the chain when
retail stores the second variable first with unchanged slots (`AITriggerSetSysProcess`,
`ShaderCompilerDictionary::EmitAttribute`). It does not hold for a declaration initialiser next to a
`for` initialiser (`edpush_Load`).

## A member loaded again right after it was stored

VC8 forwards a stored value to the next read of the same member: after `d->material = f();` a read of
`d->material` uses the call result in `EAX`. It does **not** forward across a join. Retail loading the member
back from memory directly behind the store (`mov [esi+0x40], eax` ... `mov ecx, [esi+0x40]`, no call and no
store between) therefore says that the store stood in both arms of an `if`/`else`,

```c
if (flags & NUQFNT_3D) {
    duplicate->material = NuMtlCreate3D(1);
} else {
    duplicate->material = NuMtlCreate(1);
}
```

and not `duplicate->material = (flags & NUQFNT_3D) ? NuMtlCreate3D(1) : NuMtlCreate(1);`. The two arms are
merged afterwards (both forms end in one `call` and one store), so the reload is the only mark
(`NuQFntDuplicate`, exact by this). Separate pushes in each arm are the other mark of two calls in an
`if`/`else`; a ternary argument becomes one selected value.

## A global read before `add [global], 1`, and the old value used as the index

`mov ecx, [pos]` / `add [pos], 1` / ... / `mov [ecx*4+Stack], mode`: the store goes to the entry that was current
**before** the step, although every other copy of the helper steps first. Neither `Stack[pos++] = mode` nor a
store before the step gives it: VC8 then shares one load of `pos` and writes the sum back. The source is the
usual helper, but its `extern` for the variable stands **inside the function, before any declaration at file
scope**:

```c
static void Push(i32 system) {
    extern i32 NuPrimCSPos;          /* first declaration in the unit */
    ++NuPrimCSPos;
    NuPrimSetCoordinateSystem(system);   /* defined below: Stack[NuPrimCSPos] = system; */
}
i32 NuPrimCSPos = 0;
```

VC8 makes a second variable record for the name. Where both functions are inlined together it neither shares
their loads nor keeps the read behind the step, so the program really writes the wrong entry. The same `extern`
behind a declaration at file scope (also one from a header) joins that declaration and changes nothing. It is
the third explanation of a global that looks `volatile`, next to an aliasing store and `volatile` itself.
`NuLgtArcLaserDraw` is exact with it; the push in `NuLgtLaserDraw` is right with it too.

## A field loaded twice in one block, with no store to it in between

`movzx eax, [esi+58h]` / `movzx ecx, [esi+58h]` side by side for two reads that our build does with one load and
a `mov`: the field was the **middle of a chained assignment** earlier in the function. In `a = b = c = v;` the
member `b` is also read as a value, and after that VC8 no longer shares two later loads of `b`, although the
scheduler still moves both loads up over the stores between them. Loads of the outermost target `a` stay shared.
The chain itself compiles to the same stores as separate statements.
A compound assignment is the same mark, and it may stand behind the loads: `buffer_write_position += bytes;
buffer_write_position %= size;` at the end of `SoundQueue::FillBuffer` keeps the read for the free space apart from
the read for the clamp two blocks later, which frees `EBP` for the play cursor. Written as one plain assignment both
reads share one load.

```c
object->movement_angle = object->facing_angle = object->movement_facing_angle = (u16)starts[player_index].angle;
...
object->velocity.x = NuTrigTable[object->facing_angle >> 1] * object->player.speed_boost;   /* two loads */
```

`ResetPlayer` is exact with it; `MovePlayer_DIRECTIONAL` has the same double loads of `movement_facing_angle`
from its chain in the vehicle arm. The second load frees a register for one block, which can tip a priority tie
of two constants. A very long function (about 96 different `object + offset` addresses) also stops sharing
loads, but there the second load stays behind the first store.

The same limit decides whether a load may move up over stores: a field that is first named behind it keeps its
load behind every store before it. Two union members at one offset count as two addresses when their widths
differ. `MovePlayer_DIRECTIONAL` read the object flags as `flags_1fc` and `flags_1fc_word` and the context flags as
`context_flags` and `context_variant_flags`; with one member for each word the load of `wall_run_state` stands at
the top of its block, as in the original, and the function is exact. Either change alone is not enough. So when
the only difference in a very long function is a load that comes too late, read each word through one member.

## A pointer and one field loaded again behind a test chain, while the next field is reused

`mov edx, [esi+4868h]` / `movsx eax, word ptr [edx+30h]` / `cmp eax, ecx`: the test chain above has read the
pointer and both fields already, yet only the second field (`ecx`) is reused. The block that loads again names
the pointer **twice** in the source. VC8 then gives the pointer a temporary of that block, and a field read
through it is no longer the expression that the chain read. The compare is a block of its own (the test on top
of a `while`), names the pointer once, and finds the value of the chain. The second read of the pointer may
leave no code at all:

```c
current = aieditor->current_path->runtime_start;
end = aieditor->current_path->runtime_end;      /* not read again: no code, but the pointer is named twice */
while (current != aieditor->current_path->runtime_end) {
```

Without the second statement the `while` form reuses the pointer and both fields; an `if` around a `do` puts the
compare into the same block and loads all three again (`pathEditorDrawRoute`, exact).

## An argument read before the other arguments of an inlined helper

The arguments of an inlined helper are evaluated in the order of the source expressions. Retail reading
`freechunkcontrols[freechunkcontrolsptr]` into a register before the `lea` of the second argument
(`&debris_chunk_control_stack[panel_time]`), where ours computes the address first, means the first
argument was a local assigned in the statement before the call:

```c
control = freechunkcontrols[freechunkcontrolsptr];
AddChunkControlToStack(control, &debris_chunk_control_stack[panel_time]);
```

The stores through `freechunkcontrols[freechunkcontrolsptr]->...` above it stay written out, because
retail loads the element again for each of them (`DebFree`, `DebFreeChunksInstantly`, and
`DebFreeOrphansInstantly` with the local at function scope).

## Two adjacent words copied as one structure

`mov eax, [edi+0x40] / mov edx, [eax+0x40] / mov ecx, [esi+0x40] / mov [ecx+0x40], edx / mov eax, [eax+0x44] /
mov [ecx+0x44], eax`: both pointers are loaded once, the source first, and two adjacent words are copied
without a reload between them, although the first store could alias either pointer. Measured on
`NuQFntDuplicate`:

| source | result |
|---|---|
| `a->m->w0 = b->m->w0; a->m->w1 = b->m->w1;` | both pointers reloaded for the second word |
| `dst = a->m; src = b->m; dst->w0 = src->w0; dst->w1 = src->w1;` | destination pointer loaded first |
| `src = b->m; dst = a->m; dst->w0 = src->w0; dst->w1 = src->w1;` | retail's bytes |
| `a->m->attribs = b->m->attribs;` with both words in one structure | retail's bytes |

The last two cannot be told apart by the code. The structure was taken: every other statement of the
function is written through the full path and reloads both pointers, the second word starts exactly where
a run of bit-fields overflows the first (`alpha_test : 3`, `alpha_ref : 8`, then `alpha_fail : 2` at bit 0
of the next word). `NUMTLATTRIB` is now the 8-byte pair of attribute words of a material.

## Stores before and after a block copy stay on their side of it

Retail finishes every store to the object that stands in front of a `memcpy`, then stores the copied words, then
everything behind it; ours moves a store such as `existing->flags = ...` past the whole copy. The original gave
the copy its destination through a pointer variable of its own:

```c
f32 *event_frames = existing->event_frames;
...
memcpy(event_frames, animation.event_frames, sizeof(animation.event_frames));
```

The addresses in the code are the same (`[eax+0x28]`), but the scheduler no longer moves stores through `existing`
across the copy. With `memcpy(existing->event_frames, ...)` or a struct copy it does, whatever the order of
the statements (`CC_anim_start`, exact).

## A load or store moved together with another change

Each one is its own source shape.

- **A helper that writes two members in one chained assignment.** `ReplicatorData::SetMemory` is
  `start = cursor = memory; end = memory + size;`. Inlined, the copy of the address goes to `start` and
  the address itself to `cursor`; three separate assignments in member order give the copy to `cursor`
  and move a `push` across the stores. A local structure filled right before a call that an existing
  member function can fill is that member function (`NetworkObjectManager::CalcReplicatorDataSize`).
- **Where a dead x87 value is popped.** A float constant loaded at the top for a later call is popped
  where it stops being needed. Retail with one `fstp st(0)` inside the arm that clears two variables
  (between the two `xor`s) and another on a pad the failed tests reach, where ours has one pop at the
  top of the block both join in: the two variables were not set by one `if`/`else`. A flag set from the
  condition and a value chosen from the flag (`i32 in_arcade = cond; i32 goal = in_arcade ? table[i]
  : 0;`) gives retail (`DrawBonusScore`).
- **A count read through an inlined member and read again inside another inlined member is not merged
  when the second member has a branch of its own** (`Count()` then `Push()`, whose body tests the count
  itself: `cmp [count], 8 / jge / mov eax, [count] / cmp eax, 8`). Two reads at the same level are
  merged into one load. `EdFileInputStream::BeginBlock` (open) shows the reverse of ours in both
  places: at its top `cmp [count], 0 / jle / mov ecx, [count] / cmp ecx, 1 / jge trace`, so the
  empty-stack report sits in an inlined body together with the read for `Top`, and at its end the
  block is copied by value before a single `cmp eax, 8` whose else is the report, so the full-stack
  report sits in a by-value inlined body with the store. A wrapper class over `EdStack` with checking
  `Push`, `Pop` and `Top` that call the plain ones is exact, and it also explains why retail has
  standalone copies of exactly the plain members each stream uses. It cannot be written that way
  here: VC8 emits every referenced inline function and every template instance, also `static` ones,
  and retail has no such functions next to the plain members, so the checking layer was not a
  function of any kind we can declare. Checks at the call sites, stream members and the reversed
  order (report, then push) all give ours.
- `PooCode` is a commutative x87 pair ([x87 code](x87.md#the-key)) with the parameter load in the
  entry block; `Customiser_SetNameAndIcon` ends its side loop on the counter (`cmp edi, 2`) where ours
  ends it on the strength-reduced pointer of the saved selection, with the two spill slots exchanged
  (where the selection is read, `!=` and the order of the first test do not change it);
  `eduicbRenderSlider` and its integer twin compute `y + height` in a scratch register before the
  width is loaded, ours in the target register after it (declaration order, a named sum, the
  expressions written in the calls do not change it); `pathEditor_cbSetShareNode` advances the source
  pointer of a 12-byte copy after the second word, ours after the first.

## The final scheduler (read from c2.dll, traced)

Instruction order is decided twice. Up to the end of lowering the instructions stand in statement order
(dumped at `LoFinalStackOpt`: `sub [esi+34h], esi / sub [esi+38h], esi / mov edx, [esi+8] / push edx` for the
example below). After that `Schedule` runs per basic block: `DagBuildGraph` builds a dependence graph
(registers, flags, stack symbols and memory operands; memory against memory through `DagChkMemrefRefs` and
`DagChkMemrefDefs`, which ask the alias test `ItfPartialInterf` and treat `volatile` operands as dependent
on everything), `SchComputeStaticPriority` ranks the nodes by the length of the chain behind them, and
`SchSchedGraph` emits the ready instruction with the highest rank, the earlier one on a tie. A load that
feeds a `push` and a call has a long chain behind it and moves up over every instruction it does not depend
on; a `test` moves up the same way (first rule of this page).

The rank also counts the instructions that depend on the node: two loads with equally long chains go in the
order of their number of dependents, and the earlier one only on a tie. A load of an escaped local gets the
next call as a dependent, and `_mm_load_ps(array)` of one also the 16-byte stores behind it, while
`*pointer` through a `const __m128 *` set to the array gets neither. `_mm_load1_ps(&value)` marks `value` as
escaped, `_mm_set1_ps(value)` does not; the instructions are the same. `ANI_SimpleAni3PlayerV4Joint_Blend_Quat3W`
loads the fraction before the second quaternion only with both: the quaternions through `__m128` pointers and
the fraction by address.

So one instruction that stands later in retail than in ours, with nothing else changed, means a dependence
that our source does not create: retail's compiler could not prove that a store in between leaves the loaded
memory alone.

```c
VUFNTCHAR **glyphs = &font->glyphs;
VUCHARIDX **unicode_map = &font->unicode_map;
*glyphs = (VUFNTCHAR *)((u32)*glyphs - (u32)font);            /* sub [esi+34h], esi                    */
*unicode_map = (VUCHARIDX *)((u32)*unicode_map - (u32)font);  /* sub [esi+38h], esi                    */
NuFileWrite(file, font, font->size);                          /* mov edx, [esi+8]  <- stays behind     */
```

Written as `font->glyphs = ... - (u32)font;` the two stores are known members of `*font`, `font->size` is
independent of them and its load is scheduled first (`mov edx, [esi+8] / sub / sub`). A store through a
pointer local (the address of the member taken first, any spelling: `T **p = &s->m; *p = ...`, `u32 *fix =
(u32 *)&s->m; fix[0] -= ...`) may change any memory, so the load waits. `*(u32 *)&font->glyphs -= ...`
without a local does not do it. `NuQFntWriteUniversalFont` is exact with the pointer locals and `NuQFntWrite`
has the same two lines.

- Retail keeps a `test` or a load **behind** stores that ours moves it over: the stores went through a pointer
  local, or the statements between were a loop that VC8 unrolled completely. `LevelEditor::ProcessEvenWhenPaused`
  had ten written-out `if (scenes[N].editable) editable_scene_count++;`; as `for (i = 0; i < 10; i++)` the
  `test byte ptr [esi+350h], al` stays behind the two stores before it and the function is exact. Several
  consecutive statements that differ only in a rising index are a loop first.
- **Address-taken locals: the declaring block decides.** A store to a local whose address is passed somewhere
  is a dependence for loads through pointers only when the local is declared at function scope. Declared in the
  block that takes its address (an `if` arm, a loop body), stores to it before that point do not hold back loads
  through pointers, and the scheduler moves the loads over them. `NuAnimCurve2SetApplyToMatrix_3` is exact with
  `NUANGVEC rotation;` at function scope: the `_ftol` result goes to `rotation.x` before `fld values[4]`, while the
  in-arm declaration lets the `fld` go first (`PCCutCharacterAni3` has the same lines). `LedgeAttachPoint` is
  the reverse: with `NUVEC local;` in the loop body `ledge->y_rotation` is loaded ahead of the `local.z` store, as
  retail does. Look at where the local is declared before reordering statements around such a store.
- Bytes of a 32-bit member written through cast pointer locals (`u8 *c = (u8 *)&node->start_color; c[0] = ...`)
  keep every later member load behind each byte store. Retail loading the next byte of another member ahead of the
  store means byte members: a union of the `u32` with `u8 [4]` written as `node->start_rgba[0] = ...`
  (`UpdateRippleSet`).
- The reverse (retail moves a load or test up, ours keeps it) names a dependence we add: an alias local, a
  store through a pointer where the original named the member, a `volatile` we invented.
- **A call depends on the stores before it only if the callee is known to touch memory.** The rank is the chain
  length times 1024, plus 1024 on the longest chain of the block; `SchSelectInstrs` takes the highest-ranked
  ready node each cycle, the one that became ready first on a tie. A store in front of a call to a same-unit
  function with a clean summary has no chain behind it, so the instructions it depends on drop in rank. Retail
  issuing a pending `add esp, N` before a block copy that ours issues first was this: the hook behind the store
  was empty in the original ([The empty hooks](calls-and-hooks.md#the-empty-hooks), `fun_00602d90`).
- **A member tested in memory and loaded again in the body (`cmp dword ptr [eax+N], 0 / je / mov esi, [eax+N]`)
  where ours loads it once and tests the register.** VC8 commons the same member read twice inside one block
  first and holds the pair in a compiler temporary. A later pass joins reads of different blocks, and it only
  starts from a lone read: a test followed by exactly one read of the same path in the next block (also
  `p = w->sys;` with `p` used several times) becomes one load. A pair that already shares a temporary is not
  joined to a lone earlier test (it is added to a join that already exists, and then leaves a register copy
  `mov ecx, eax / mov ecx, [ecx+N]`). So the picture means **the block behind the test read the full path
  twice** (measured on micro-tests, one property varied at a time):
  - `if (w->sys == NULL) return 0; s = w->sys; if (w->sys->count == 0) { ... }`: the assignment and the full
    path in the next test (`GizPanel_Load`, `HatMachine_Load`, `TorpedoHitTarget`). `if (s->count ...)` gives
    one load. In `TorpedoHitTarget` the member guard also has to be its own `if`, not the third term of the
    `||` chain.
  - `if (w->g != NULL) { g = w->g; x = w->g->a; ...; z = g->b; }` or two full-path reads in one statement,
    `f(w->g->a, w->g->b)` (`PlayerCamPos`).
  - A store through a pointer or to an address-taken local between the two reads ends the pair: the second
    read is then a third load (retail holding the pointer across such a store had a local for it).

  Without effect: the guard's spelling (`!x`, `!= NULL`, nested `if`s), the member's type, a union member of
  another type at the same offset, `const`, an alias local of the base pointer, an inline accessor. Two other
  sources of the same picture: one of the two reads goes through a pointer or reference local or a pointer to
  the enclosing sub-struct (`S **slot = &w->sys;`), which costs a variable and flips later base and index pairs
  ([Base and index order in an address (U1)](registers.md#base-and-index-order-in-an-address-u1)); and a chain
  written out at each use (I76).
- **A loop whose first test reads through another pointer than the loop does** (`cmp word ptr [eax], -1 / je`,
  then `mov ebx, eax`, `movsx esi, word ptr [ebx]` in the body and `cmp word ptr [ebx], -1` at the bottom; ours
  loads the element once per trip and reuses the register). The read in the body is commoned with the loop
  test only when the same expression was computed on every way into the body. With a cursor copied from
  another variable (`list = c ? a : b; ids = list; while (*ids != -1 && n < 7)`) the first test becomes
  `*list`, the bottom test stays `*ids`, and the body reloads. Retail jumping past the copy from the first test
  means that test was written on the source pointer: `if (*list != -1) { ids = list; while (...) { } }`
  (`newCharactersCollected`).
- **`fxch` before or after an unrelated store (`mov [ecx+N], edx / fxch / fst` against `fxch / mov / fst`).** The rank
  of an instruction is the length of the chain behind it plus the number of instructions behind it that depend on it,
  inside a window of 81 instructions; a tie keeps the earlier one. A store counts every later store that may touch the
  same memory. Stores through constant offsets from one pointer (`vertex[0]`, `vertex[1]`) are known to be apart and do
  not count each other. Stores through a running index (`vertices[count++]`) are not, although the addresses in the
  code are the same constants, so each store ranks higher and goes first. `PC_NATIVE_DEBUG_STATE::UpdateGeometry` is
  exact with the running index; every form with constant indices left eight such pairs swapped. With constant indices
  on `this->vertices` the members of `this` are also no longer loaded again after each store.
- **The order of the loads and sums hoisted in front of a loop** (`movzx edi, [a] / mov ecx, ebp / shr ecx, 1 /
  lea edx, [ecx + 1] / movzx ecx, [b]` against `movzx ecx, [b] / movzx edi, [a] / mov edx, ebp / shr edx, 1 /
  add edx, 1`). The hoisted pieces arrive in the order of the loop body, block by block, and the scheduler then moves
  every load to the front that no register ties down. A sum is computed in the lowest free scratch register and
  copied out with `lea` only while that register is free: a variable that already lives in it forces the sum into
  its own register (`mov / shr / add` in place). So `lea` with the scratch register loaded again right behind it
  means that the second value was set behind the sum in the source, and in a later block. A local set at the top
  of the loop body is hoisted first. A local set right in front of its only use, in the same block, is folded
  into the use, and a 16-bit field copied to a 16-bit element is then read as a dword. Measured on
  `HothBattleE_Panel`. A local with two uses in its block is not folded: it stays a variable (word load) and is
  hoisted at its place in the body. A second store of the same value to the same element, a few statements
  earlier, is such a use and leaves no code (`id = field; targets[count] = id; ...; targets[count++] = id;` in
  both arms made the function exact). With two candidates of equal priority the one assigned first in the block
  takes the better register.
- What the scheduler does not explain (looked at, left open): `fmul st(0), st(0)` one instruction early in
  `x * x + y * y` sums (`TakeOverCode`, `NearestFacingPushBlock`), a constant register loaded in another block
  (`ParaphernaliaCommunicate`, `Episode_CountOpenAreas`), the merged bitfield `and` of `bgPostRequest` against two parameter loads (the
  `volatile` marks of `BGPROCINFO` do not move it).
