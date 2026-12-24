# VC8 source idioms

A catalogue of source spellings that VC8 (`/O2 /Gy /GS /MT`) turns into recognisable code shapes. Each
`I` entry gives the shape retail shows, the source that produces it, and an example function that became
exact or closer with it. `U` entries are shapes without a known natural source change. The numbers are
stable and cited from source comments, `matching.json` tags and other notes. Why the compiler behaves
this way (registers, x87 order, statement motion, stack slots, inlining, block layout) is explained in
[the compiler notes](../README.md), which also has the working method.

"Ours" is our build before the fix; "retail" is the shipped code.

## Contents

- [Using the catalogue](#using-the-catalogue)
- Index by theme:
  - control flow, guards and returns: I1, I14, I17, I19, I20, I21, I22, I27, I29, I30, I46, I58, I62, I86
  - comparisons and tests: I3, I23, I24, I42, I70, I81
  - statement order and placement: I4, I38, I43, I44, I56, I61, I66
  - locals, caching and parameters: I2, I5, I8, I36, I41, I45, I47, I60, I63, I76, I77, I83
  - types, widths and conversions: I11, I26, I37, I49, I64, I68, I81
  - floats: I7, I10, I13, I16, I25, I31, I57, I69
  - structs, arrays and frames: I6, I12, I15, I18, I28, I34, I59, I71, I75, I84, I85
  - helpers, inlining and units: I32, I33, I35, I39, I40, I48, I50, I51, I52, I53, I54, I55, I65, I67,
    I78, I79, I80, I82
  - register and slot rules (pointers to the compiler notes): I71, I72, I73, I74
- [Explained idioms](#explained-idioms)
- [Unexplained (U1 to U24)](#unexplained)

## Using the catalogue

`python3 tools/idiomscan.py` tags every differing function with the signatures of this catalogue (retail
against relocated rebuilt bytes, split into spots by `tools/matching/whyline.py`) and writes them to
`matching.json` as `idioms`. A tag says the idiom *may* be present; it does not prove the cause.
`--list` prints the work queue by tier: `I` (only idiom tags), `mixed`, `unexplained` (`?` spots left),
`U` (only unexplained-pattern tags); `--summary` gives the counts; `idiomscan.py Function` shows one
function's tagged spots. `C` marks a spot where only a constant, address or callee differs, which is
often a port bug rather than codegen.

`python3 tools/matching/idiomfix.py IDIOM` rewrites each tagged candidate with libclang, rebuilds the
unit and keeps a rewrite only when the function improves and no function of the unit gets worse. It has
rules for I3 (swap `==`/`!=` operands), I10, I17 (guard against wrapped body, swap guard and final
return), I20 (ternary or boolean return to if/return), I23, I25, I31 and I43. I17 and I23 paid most; I20
and I25 rarely. Results that read unnaturally are dropped by hand before committing.
`tools/matching/mutate.py` holds the same rewrites as random mutations for `tools/matching/permute2.py`
(see [Working method](README.md#working-method), on what its finds are worth).

## Explained idioms

**I1: an early return inside a loop duplicates the cleanup tail.** Retail leaves the critical section
and returns in place (`Leave(); return;`) where we `break` to the common leave after the loop; VC8 does
not tail-merge the two copies. `NuTexAnimRemoveList`.

**I2: declaration order and register choice.** Two callee-saved registers swapped. Declaration order
alone has no effect; what decides is the order of the
first assignments ([Variables: priority, then a fixed register order](registers.md#variables-priority-then-a-fixed-register-order)), so declare without initialiser and assign where retail
does (`cbmcfgCameraSpeed`: `edcam_s *cam; cam = gp_cam;`; `NuFileReldirFix`).

**I3: compare operand order follows the source.** VC8 keeps `a == b` as `cmp a, b`, the left operand in
the register. Write `object->field == GLOBAL` or `GLOBAL == object->field` as retail's `cmp` shows
(`SpecialMove_Cancel`, `edrtlDrawBurnouts`). For two variables see I42.

**I4: statement order of independent statements, local init after a guard.** Two stores to unrelated
fields in another order, or a local initialised in its declaration (`GAMEOBJECT *object = Obj;`) where
retail loads it after the guard, show as `reordered`. Move the statement to where retail does it
(`StartHold`, `StoreProgressAICharacter`, `AIScriptNameFromIx`, `cbSetAutoSpeed`). What moves and what
never does: [Instruction order (I4)](instruction-order.md).

**I5: use the global or field, not a cached local.** A local copy of a value that is also stored to a
global, or of a field read before a NULL test, gets its own register (`mov esi, eax / test esi, esi`).
Retail tests the global or field itself: `debris_keystack = key->previous; if (debris_keystack != NULL)`
and `if (scene->camera_system != NULL) { ... }` (`RemoveDebrisEffectFromStack`, `CutCameraFixPtrs`,
`CutRigidFixPtrs`).

**I6: NUVEC4 against NUVEC changes the frame layout.** `[esp+N]` offsets of a vector local off by 4 or a
multiple of 16: the original declared `NUVEC4` (16 bytes, often `__declspec(align(16))`) where we used
`NUVEC` (`NuFadeObjAngleTerrain`, `FlightSplineLegacyLength`). See also I84.

**I7: float temporaries in locals instead of chained assignment.** `near.x = far.x = expr;` stores one
field and reloads; retail computes `x = expr; y = expr;` into locals and multiplies per field
(`NuCameraCalcRay`).

**I8: reuse one variable instead of a new temporary.** Retail reuses the parameter or one handle
variable (`count = 1.0f / count;`, one `handle` for both tangents) where we declared a fresh local; the
extra local shifts stack slots (`instNuGCutSceneCalculateAverageCentre`,
`KnotHelper::DistanceToObject`). The reverse also occurs ([Stack slots and frame size](stack-frames.md)).

**I10: `x * 2.0f` is not `x + x`.** VC8 turns a multiply by 2.0 into `fadd st(0), st(1)`; a written `x +
x` gives `fadd st(1), st(0)` (`CharConfig_CalculateJumpStats`).

**I11: field signedness changes the immediate encoding.** `--` on a `u16` field is `add word [m],
0xffff` (`66 81 /0`); on an `i16` field `add word [m], -1` (`83 /0`). Byte stores of -1 through `or al,
-1` mean a signed `char` field. Examples: `NuLstFree` (`NULSTHDR.used_count` to `i16`),
`MAINFRAMECOUNTERS` to `i8` (`ResetFrameCounters`, `UpdateFrameCounters`), a signed `i32` local in
`CRC16::CRC16`. Signedness also decides whether -1 constants share a register ([Constants in registers (U8)](registers.md#constants-in-registers-u8)).

**I12: a natural `for` loop with `&array[index]`.** A decompiler-shaped `if (n > 0) { p = Obj; i = 0; do
{ ...; ++i; ++p; } while (i < n); }` compiles differently from `for (i = 0; i < HIGHGAMEOBJECT; ++i) {
object = &Obj[i]; ... }`; VC8 rotates and strength-reduces the loop itself (`Condition_EmptyTakeOver`).

**I13: explicit `(f64)` casts change negation folding.** `(f32)(-(f64)value * 0.25)` emits `fld; fchs;
fmul`; `-value * 0.25` folds the sign into the constant (`fmul [-0.25]`) (`ConfigureComplexShadow`).
A negated `(f64)` quotient moves the sign after the divide: `-(f64)n / x` gives `fild; fdiv; fchs`,
while `-(f32)n / x` keeps `fild; fchs; fdiv` (`NuVpUpdate` offset Y). Retail `fidivr [int]` (no `fild`)
for an int divided by a constant = a float divisor: `(i32)(w * 10.0 + 0.5) / 10.0f`; with `/ 10.0`
VC8 loads the int with `fild` and uses `fdivrp` (`TerrainSkin`).
Inside one expression VC8 folds negated product terms into subtractions: `-a * x + -b * y + c * z` becomes
`c * z - a * x - b * y` with no `fchs`. Retail `fld a; fchs; fmul x` per term means the negated values were
locals (`const f32 start_x = -v.x;` and then `start_x * x + ...`) (`CheckCylinder`). A NaN-aware test
`!(a >= n)` gives `test ah, 0x41; jnp` for the first operand and `test ah, 1; je` after `fcompp`, where
`a < n` gives `jne` and `test ah, 5; jp` (`CheckCylinder` start-overlap rejects, Android form). The
same holds for other tests: where retail has `test ah, 1` or `test ah, 0x41; jnp` and ours `test ah, 5`
or `test ah, 0x41; jne` at the same compare, try the negated or the reversed operator (`!(t >= 0.5f)`,
`!((f64)w < 0.1)`, `d * d <= m`, `!(d < r)`) and keep the one that gives retail's mask and jump
(`LoadAreaCharacters`, `HitWallSpline`); only the constant-first spelling is ruled out.

**I14: a NULL guard that retail does not have.** An extra `test/je` pair and a shifted block layout.
Remove the guard only when the callers show the pointer cannot be NULL (`Plugs_AddGizmos`).

**I15: direct indexed access instead of a pointer temporary.** `PULSE *pulse = &system->pulses[i];
pulse->a = ...` against `system->pulses[i].a = ...`: a separate `lea` against `[eax+ecx*8+N]`
(`Pulses_Reset`). See also I76.

**I16: NuFabs as a masked copy into a second variable.** Retail `fstp [a] / mov eax, [a] / and eax,
0x7fffffff / mov [b], eax`: the SDK's `NuFabs` macro copies the masked bits into another float (`*(i32
*)&out = *(i32 *)&in & 0x7fffffff`). A union with `bits &= mask` masks in place. A `static inline`
helper is no option in C++ units: its COMDAT copy fails `check-objects` (`BuildItAxisWobbleFactor`). See
I57.

**I17: an early-return guard shares one epilogue.** `if (!x) return; body;` against `if (x) { body; }`
with a second return path: the guard form jumps to the common epilogue (`Action_CanSeeBehind` and eight
siblings in `aisysall.c`). Which form retail has follows from its return blocks and push positions
([Returns, guards and loops](control-flow.md)).

**I18: struct assignment instead of word copy loops.** Retail's `mov ecx, 0x23 / rep movsd` is a struct
assignment (`saved = *curr; *curr = undo; ...`); explicit word loops compile to counted loops
(`cbCancelLightProperties`). A matrix copy done with `mov eax, src; lea ecx, dst; call` is a call of the
unit's register-argument copy helper instead (`NuCameraSetEx`, I82).

**I19: switch `default:` instead of an initialiser.** `u16 priority = 20000; switch (...) { ... }`
stores the default before the jump table; retail has a `default:` case block
(`AddVariableShotDebrisEffectMtx3`).

**I20: if/return instead of a ternary or a boolean expression.** A ternary or `return a <= b;` goes
branchless (`sbb/neg/and`, `setcc`) and widens to `eax`; retail's `cmp / je / mov eax, 2 / ret` is `if
(...) return 2; return 0;`. In an `i16` function the constants then become `mov ax, 1` / `xor ax, ax`
(`NuStrToL`, `Collection_Got`). The same holds for `index = K; if (c) index = K2;` (`mov eax, K; je; mov
eax, K2`) against `c ? K2 : K` (`setne/add`; `PcInput_EnableKeyboards`). The cast decides it too:
`(i16)(v < 0 ? v : 0)` goes branchless (`setge / sub 1 / and`), `v < 0 ? (i16)v : 0` branches
(`TranslateBindings`).

**I21: if/else assignment instead of init plus conditional update.** `u32 n = K; if (s) n += strlen(s);`
against the original `if (s) n = strlen(s) + K; else n = K;` (`eduiMenuCreate`).

**I22: one conditional jump with the opposite sense.** VC8 lays out the `if` body as the fall-through,
so an inverted jump with the blocks swapped means the original wrote the branches the other way round
(`if (!c) B else A`). Signature only.

**I23: comparison spelling (`> 0` against `!= 0`, `<= N` against `< N + 1`).** On an unsigned operand
`x > 0` gives `jbe`, `x != 0` gives `je`; `cmp x, 0x10; ja` is `x > 16`, `cmp x, 0x11; jae` is `x >= 17`
(`Ledges_ReserveBufferSpace`). Rule in `idiomfix.py I23`.

**I24: x87 comparison flags.** The mask after `fnstsw ax` (`test ah, 0x41` against `test ah, 5`) encodes
which of `<`, `<=`, `>`, `>=` the source wrote and which operand was loaded first. Signature only.

**I25: float operand order.** Operand order is a sort by an internal key ([x87 code](x87.md)): the written order matters only
between equal keys. Rule in `idiomfix.py I25`.

**I26: field width (byte against dword access, bitfield store).** `xor r8, [m]; and r8, 1; xor [m], r8`
is a 1-bit bitfield store; `mov byte`/`or byte [m+1], 4` where we use `or dword [m], 0x400` means a byte
field or a bitfield of a smaller unit. Signature only; more in I81.

**I27: store the result inside the search loop before `break`.** `for (...) { if (match) { x = i; break;
} } if (i == N) {...}`, not `x = i` in an `else` after the loop (`Ledge_Reset`).

**I28: one loop clearing two arrays instead of two `memset`s.** Interleaved `mov [a+4k], eax` / `mov
[b+4k], eax` is one unrolled loop `for (i = 0; i < 8; ++i) { a[i] = 0; b[i] = 0; }` (`ParticleReset`).
A copy loop `for (i = 0; i < 3; i++) { d[i].x = s[i].x; ... }` with float element expressions is NOT
unrolled: fingerprint "field +0x18 write retail 4 ours 1" for each element field means retail wrote the
elements out one by one (`ScanTerrain` scan-shape macro, 82.4 -> 88.7, Android form).
Do not unroll by hand what VC8 unrolls: four copies of a body with `i`, `i + 1`, `i + 2`, `i + 3` and `i += 4`
give nearly the same code as the plain `for (i = 0; i < 8; i++)`, but the hand-made copies are numbered before
the operand sort, so one x87 test of a later copy is planned differently (`NuCameraClipTestExtents`, 98.68 -> exact).
The reverse: ours unrolls a constant-count loop (x4) where retail keeps it rolled when the loop body
stores a ternary (`x = k ? v : 0;`, a branch-free select); an `if (k) x = v; else x = 0;` keeps the
branches and the loop stays rolled (`AssignBinding` remap loop, 34.0 -> 68.9).
An inner loop also keeps the outer one rolled: a long constant-count loop (`i < 512`) that VC8 unrolls when its
body copies four elements one by one stays rolled, with the array walked by a pointer against a constant end and
a signed `jl`, when the source copies them with `for (k = 0; k < 4; ++k)`. The inner loop itself is fully unrolled
and leaves no trace (`edppFindAllSounds`, 84.7 -> exact).
The index decides too. A seven-element loop with a division in its body is unrolled when its index is used by
constant-count loops only, also when an `i32` is declared per loop; it stays rolled when the index variable is
also the index of a variable-count loop without calls in the same function. A register the original does not
use as a scratch register in the straight code in front of such a loop (here `EAX` in the unrolled copies)
means the index was set to 0 before that code: `i = 0; for (i32 j = 0; j < 7; ++j) {copy} for (; i < 7; ++i)
{ids}`. This also decided the registers from the function entry on (`InitShop`, 95.30 -> 99.86).
An unrolled 4-float copy loop where the offset-0 field goes through the plain stepping pointers and the
other fields through a second pointer pair set up before the loop (`lea eax, [edx+0x18]; lea ecx,
[esi+0x18]`) is a copy through element pointer locals: `NUVEC4 *target = out++; const NUVEC4 *source =
in++; target->x = source->x; ...` in a `while (in < end)` loop (`PostShadowCopyVectors`), or `const
NUVEC4 *source = &other.planes[i]; NUVEC4 *target = &planes[i];` in an index loop, source declared first
(`nurndrlightrecord_s::operator=`; target first swaps the two pointer increments). Field copies straight
through `out->x` / `planes[i].x` give one pointer per side. NUVEC4 cannot take a user `operator=`
(it is a member of unions such as `numtx_s::rows`), so `*out++ = *in++` is not the source.
A rolled count-down loop over a run-time count with `test r, r; jle` before it and `sub r, 1; ...;
test r, r; jg` at its bottom (32-bit register, decrement after the body's stores) is `if (count > 0) {
do { ...; ++p; } while (--count > 0); }`. VC8 unrolls `while (count > 0) { ...; --count; }` and every
`for (; count > 0; --count)` form x4 (`shr r, 2` trip count set-up); `while (count-- > 0)` stays rolled but
moves the `sub` to the loop top; an `i16` counter stays rolled with `test di, di` (`NewScanHandelFull`,
`NewScanRot` polygon and scan-word loops).
A step written in every arm of an if/else chain (`curve_types += 3;` in each skip arm) is hoisted by VC8
into one add before the chain. Retail `add [slot], 6` at the end of each arm is the step written once after
the chain; VC8 copies it back into each arm when it duplicates the join. With two steps, their order
after the chain also counts (`out += 4; curve_types += 3;` in `ANI_SimpleAni3PlayerV4Joint_Blend_EulerQuat`,
C -> D, and `_Blend_Quat3`).
An identical call at the head of both if/else arms is hoisted whole (pushes and call) above the branch.
Retail pushes hoisted above the `je` with a separate `call` in each arm means the arms differed for that
pass: the result is used in one arm (`if (Sfx(...)) ...`), or one arm has a store before its call; an unused
result, a dead `r = Sfx(...)` local, `(void *)0` against `0`, a `return` in one arm or a /GS frame still
hoist the call (micro tests). `HubUpdateSelectMode` keeps two `GameAudio_PlaySfx(0x30, ...)` calls; which
of these differences it had is not known.
Store-then-overwrite vs if/else: retail `mov [x], K1; jg skip; mov [x], K2` is `x = K1; if (c) x = K2;`, while
`jle else; mov [x], K1; jmp; else: mov [x], K2` is an if/else with the K1 arm first (`NuGetVertexDeclaration`
hardware tests: each site read from the retail branch, 87.7 -> 97.4).
A pointer tested in each arm of a pick and again after the join (`cmp dword [table+slot*4], 0; je skip`
in one arm, `test eax, eax; je skip; test eax, eax; je skip` in the other) is `p = NULL; if (a) { if
(table[slot] != NULL) p = table[slot]; } else if (forced != NULL) { p = forced; } if (p != NULL) ...`:
the NULL sides thread to the skip, the stored sides keep the test after the join. A plain
`p = a ? table[slot] : forced;` gives one test (`NuDisplayListRndrSpecial`, A7 -> A3).

**I29: two guards instead of one `||` guard.** `if (a == NULL || a->x == 0) return 0;` jumps both tests
to one return at the end; two guards keep the first return inline and send the second test back to it.
The reverse occurs too (`Teleport_UpdateHints`, `ShinyMetal_UpdateHint`). In a loop, a call test
that ends in `jmp` into a sibling arm's `add esp` / `test eax` / `je continue` tail was a guard of its own,
`if (!active) continue; if (f() == 0) continue;`; inside one `||` it keeps its own inverted tail
(`Player_ToggleCharacter`, exact). Examples:
`SoundQueue::SetStreamFlags`, `Teleport_ActivateRev`, `createGizRandom`, `CoinsGoToMainTotal`,
`AddMSituExtraTerrRot`. The block rule is in [Returns, guards and loops](control-flow.md).

**I30: `switch` instead of an if chain.** `sub eax, 0; je; sub eax, 1; je` is a small `switch` lowered
as a decrement chain; an if chain gives `test`/`cmp` pairs. A jump table over `0..3` whose entry 0 is
the `default` block means `case 0:` with its own identical statements beside `default:`; `case 0:
default:` or no `case 0` gives a decrement chain (`GizSpecial_GetOutputName`, `PcInputAspectRatio`). A
case that returns (`case 0: return;`) where the others break also gives the `sub eax, 0; je` step
(`EdFileFillBuffer`).

Large tables, measured: VC8 picks the table form from the case targets that exist when it lowers
the switch, before identical case bodies are merged. Labels stacked on one body (`case A: case B:
va_arg(args, i32); break;`) count as one target and give a byte index table (`movzx edx, byte ptr
[eax + T]` then `jmp [edx*4 + J]`); the same labels each with their own copy of the body give a direct
`jmp [eax*4 + J]` table, and the copies are merged later, so the table entries still share targets.
The table starts at the lowest case value (`lea eax, [ecx - 4]`) unless a case 0 survives to the
lowering: `case 0: break;` is dropped as a default, `case END: continue;` in a `do { } while (tag !=
END)` loop is kept and makes a table from 0 with no subtraction (`NuInitHardware`).

A retail table whose entries for some cases point straight at the code after the switch (table from
-1 in `BuildDefaultPoolResources`: -1 and 2 go to the `textures[i]` test) means those labels had a body
at lowering that left no code: a call to the unit's empty hook (`case -1: case 2: fun_006e2160();
break;`). VC8 deletes the call to the visible empty function after the switch is lowered, so the
labels stay in the table, and the hook keeps its uncalled one-byte copy. A `break`-only label is
dropped and the remaining three cases give a compare chain.

A table in which one label of a shared case body has its own entry that sets a value and jumps
into the body: the source set that value in the label and fell through, with the other value
assigned before the switch (`i32 required = condition->threshold;` ... `case 1: required = 1; /* fall
through */ case 3: case 5:`); `required = op == 1 ? 1 : threshold` inside the shared body keeps one
entry and a compare. The block after the switch follows the case written last: retail placing it
right after the first case's code means that case came last in the source (`ProcessConditionFlowBox`
A3 -> B1).

**I31: parentheses steer x87 operand order.** A parenthesised sub-expression is evaluated as written:
`det = (a * A) - (b * B) + (c * C);` made `NuMtxInvRSSH` exact. Redundant parentheses around casts also
move code, but nothing in the source would explain them, so they were not kept. Rule in `idiomfix.py
I31`.
Each grouped product adds one entry to the operand table, so grouping every product of a formula alike
(`(v.x * m00) + (v.y * m10) + (v.z * m20)`) shifts the later pairs step by step: solve the wanted
residues from `c2trace.py operands` first, then write the whole helper that way (`VuMtxRotateVec`, inlined
in `EdManipulator::SelectAxis` and `GetAxisLocators`). When the pairs of a transform or plane distance are
swapped in our build, first write its sums in the natural order x, y, z, constant, with every product
grouped and nothing else: `NuPortalClipTestBox`, `NuVecMtxTransformBlock` and
`NuCameraClipTestExtentsAxisAligned` are exact so, while nested or reordered sums (`d + (z + (y + x))`) only
repaired some of the pairs. A group around the whole sum adds an entry of its own. A dot of two local `NUVEC4` values is
the member `NUVEC4::Dot`, not the grouped pointer helper: with the helper grouped `rawClip` is exact, and the member
in `PostShadowComputePlanes` moved the later pairs by the one entry it still needed (exact). Vector operators written as members instead of free
functions shift the pairs of inlined sums as well (`GetAxisLocators`, `EdManMove::Process`).

**I32: a file-static global lets VC8 move loads above its store.** `ed_curr = module; if
(module->reserved == NULL)`: retail tests through `module` before the store to `ed_curr`, which VC8 does
only for a `static` global whose address is never taken. The rule and how to decide per global are in
[Instruction order (I4)](instruction-order.md). Globals a `data.cpp` table takes the address of cannot be static.
`FixUpLevels` shows the converse: retail reloads its level globals after every store through the
pointer, so they have external linkage.

**I33: a function compiled in another unit is called, not inlined.** A call that retail keeps to a small
function (even an empty one) where ours inlines it means the caller's unit had only a declaration; the
caller's retail neighbours name its unit (`PCDevicePostEffectBarrier` to `nuwin32/d3dApiCalls.cpp`,
`ShaderCompilerBufferAllocator::operator<<` to `shader_dictionary.cpp`). `tools/matching/callset.py`
lists such mismatches. Register evidence for the same question: [Registers that survive a call, and the empty hooks](calls-and-hooks.md).

**I34: indexed loop instead of a pointer walk.** `for (record = Records; record->id != -1; ++record)`
loads the start address before the first test; `for (i = 0; Records[i].id != -1; ++i)` tests first and
materialises the pointer in the preheader (`PCGraphicsPrepareVendor`, `Technos_FindControllingTechno`).
`while (count-- != 0)` instead of a trailing `--count` moved the decrement before the call in
`NuMtxMulArrayVU0`.

**I35: empty hooks and their unit.** An ordinary empty function visible in the caller's unit loses its
calls, often with the test that guarded them. Retail keeping the calls means either the variadic
report-function form in the same unit (callers keep `EAX`/`ECX`/`EDX` across the call; [Registers that survive a call, and the empty hooks](calls-and-hooks.md)) or a hook in another unit (callers reload). Moved by the second reading: `PCSoundFailure` (to
`nusound.c`), `MoviesListNoOp` (to `movies.cpp`), `FileDirectoryError` (to `nuvideo.c`),
`SaveCreateDirectory` (to `nufile_pc.c`). The same holds for x87 values: `StateAnimEvaluate` keeps the
frame value on the x87 stack across its hook call because it is defined in `nu3d_includes.cpp` with
`AnimationDiagnosticNoOp` (0x5c12e0).

**I36: a local object pointer instead of repeated casts.** `((TUBE *)gizmo->object)->a && ((TUBE
*)gizmo->object)->b` loads the object into a fresh register; with `TUBE *tube = (TUBE *)gizmo->object;`
VC8 reuses it. The same holds for a field copied into a local first (`u32 flags = panel->flags;`):
`Tube_GetOutput`, `GizPanel_GetOutput`, `Plug_GetOutput`. The reverse for parameters is I45.

**I37: return width.** `xor eax, eax`/`mov eax, 1` with `test al, al` in a same-unit caller is a C++
`bool` return (`MenuCanChangeShadows`); `xor al, al` where retail has `xor eax, eax` and no caller
narrows is an `int` return (`HasAnisoFlip`, which also changes the mangled name). A `char` return of a
`u8` field needs `if`/`return`, or the ternary promotes and gives `movzx` (`NuKeyToAscii`). Float pushes
`fldz; fst [esp+4]; fstp [esp]` mean both arguments are `f32` (`NuSound3AddRumble`'s fourth parameter,
which made seven rumble helpers exact).

**I38: initialised declaration against a later assignment.** Retail `mov ecx, [esp+4]; mov ecx, [ecx+X];
xor eax, eax` against our `mov eax, ...; mov ecx, [eax+X]`: the pointer is declared first and assigned
after the other initialisers (`u32 total = 0; ... system = world->giz_force_sys;`). The four
`*_TotalScore` gizmo helpers.

**I39: D3D, DirectInput, DirectSound and XInput calls go through thunks.** Retail calls these APIs with
`call rel32` into `jmp [__imp_]` thunks, not `call [__imp_]`: the SDK headers of that era declare them
without `dllimport`, and our declarations in `externals.h` must match
(`PCDeviceCreateTextureFromMemory`).

**I40: AI action prologues.** Retail clears the object before the `first_time` guard (`object = NULL; if
(!first_time) return 1;`), tests the argument count before a parameter loop (`if (count != 0) for
(...)`), and reads `param_5` only after the object guard. `Action_ResetContext`, `Action_CanBeCarried`,
`Action_AlertCreatures`, `Action_TagCharacter`, `Action_RegisterTakeOverObject`,
`Action_SetControlSystem`.

**I41: a named local for a value read before a test or a call.** A field or global read inside a compare
or argument list gets another register than the same value held in a local. Retail sometimes has the
local (`ForceGroupPop`, `GoingForwardsAlongNarrowSock`, `edbriDetermineNearest`, `Detonators_Update`
re-reading `timer` after a call) and sometimes not (`CalcSplinePointFromDist` reads
`cumulative_distances[index]` twice). Try both forms; a parameter copied into a local is allowed too
([source rules](../source-rules.md)). Retail `fld [global]; fst [slot]` with the value kept on x87 for a
following select means the select read the global again, not the saved copy (`NuQFntPrintJustifiedRSW`
space width: the copy-local select stores and reloads).

**I42: operand order of an integer compare between two variables.** `a != b` and `b != a` swap the `cmp`
operands and the register of the loaded global (`ObjLandReady`: `context != ZipUpLandCombatRollContext`,
a constant still on the right; `PC_INPUT_RUNTIME::PromoteConfig`).

**I43: order of initialised declarations.** Initialised declarations are statements, so their order sets
the load order and the stack packing: `Lever_FindNearest` (`lever = world->levers` before
`nearest_distance = 1.0e9f`), `RenderPostViewportReset` (`height` before `width`: the `fild` order),
`CutSceneRebindPlayerCharactersPrivate` (`&a[j]`, `&b[j]`: the registers of the strength-reduced
pointers). Rule in `idiomfix.py I43`. The order of plain initialisations at the top also decides `mov r,
0` against `xor r, r` when a flag-setting statement sits between (`DecryptData`).

**I44: post-increment index store.** `token[n++] = ']'; token[n] = '\0';` keeps `n` in step; `token[n] =
']'; token[n + 1] = '\0';` adds a `lea` (`Hint_ExpandButtons`).

**I45: a cast local of a parameter against the cast at each use.** `T *view = (T *)param;` and `((T
*)param)->field` at each use give another register (U3) or base/index order (U1). A cast used once reads
naturally inline (`DisplayListCreateSkinTransformPS`); a cast repeated at several uses is also plain source
when it changes the code (`DestroyRippleMtls`, `Customiser_Set100PercentPieces`, `Animate_BEAST`;
[source rules](../source-rules.md)). The cast
local at the top also decides whether a parameter lends its home slot ([Stack slots and frame size](stack-frames.md)).
`mutate.py` rule `inline_cast`.

**I46: a second `if` after the block instead of `else if`.** `if (busy || delay > 0.0f) { result_delay =
1.5f; ... } else if (result_delay <= 0.0f) BackupMenu();` places the `else` block first. The original
tests `result_delay` in a separate `if` after the busy block; VC8 knows the stored 1.5 and skips the
test on the busy path. `MenuUpdateLoading`, `MenuUpdateSaving`, `MenuUpdateDeleting`,
`MenuUpdateFormatting` (U19).

**I47: `va_arg` instead of a walked parameter pointer.** `i32 *argument = &first; ... *++argument` keeps
the pointer in a register; `va_list` keeps the cursor in a stack slot (`bgPostRequestV`, `NuFmvPlayV`).
Read a float argument with `va_arg(args, f32)` where retail reads 4 bytes.

**I48: an unreferenced standalone copy is a helper the unit called.** Every inline function VC8 expands
leaves a COMDAT copy in each unit whose source calls it, and the retail link keeps it; a function
nothing references is not emitted. So a short unreferenced `fun_` in retail is usually an accessor or
constructor the unit called: `mov eax, [ecx]; ret` after a `CSListLink<T>` constructor is `T::Next()`, a
13-byte `first = last = count = 0` the list's constructor. Writing the walk with the accessor emits the
copy without changing the inlined callers. An empty `ret` heading a unit or a named debug routine with
external linkage is emitted unreferenced; a `static` copy needs a real call. Before writing one, check
whether our build already emits it under a name `config/symbols.csv` lacks
(`??0ReplicatorList@NetworkObjectManager@@QAE@XZ` only needed its row). The `NUVEC4` members in
`nu3d_includes.cpp` show it well: `operator/=`, `Set` and unary `operator-` copies appeared once
`PostShadowComputeClippingPlanes`, `PostShadowComputeFrustumCube` and `PostShadowComputePlanes` used them,
`NUVEC4::Cross` (0x5c1c50) once the clipping planes called `left->Cross(near_up, depth_left)`, and
`operator-=` once `OcclusionManager::AddOccluder(center, radius)` wrote its corner offsets as
`corners[0] -= right;`, and `operator*(i32)` once `ComputeShadowMatrix` scaled the light direction by an
integer literal (`light_direction4 * 200`; the inlined code is the same as with `200.0f`).
A new member changes the class's symbol count, which can cost fragile functions in other units.
Two runs of byte-identical uncalled member copies in one unit are two instantiations of a class
template: the post data ports (`PC_POST_DATA_PORT<PC_FRAMEBUFFER *>` and
`PC_POST_DATA_PORT<PC_POST_BUFFER_PROXY *>`, Android `NuDataPort<T>`) each leave a constructor, `Set`,
`Get`, `Release`, destructor and `Attach`. An inline constructor that only stores constants does not
make a global dynamic: VC8 still initialises the object in `.data` and its `??__E` only registers the
destructor, so `{-1, NULL}` aggregate initialisers in place of a constructor hide the copy. Keep such a
template in a header that only its users include (`nucore/NuDataPortManager.h`, as in Android), so
other units do not see its extra types. An array of such objects is different: it gets a dynamic
initialiser, so retail's statically initialised `PostProxyBuffers` were five separate objects
(Android's `proxyColorBuffer`, ...), and their constructor is the uncalled copy. A cursor bump followed
by `object ? new (object) T : NULL` is `new (allocator) T` through an `operator new(size,
VirtualStackAllocator &)` that calls the allocator's inline `Alloc`; the NULL test is the one VC8 adds
after every operator new, and both helpers leave copies. An uncalled `std::vector` iterator copy that
copies `*this` to a hidden result, checks the container and steps the pointer (`ret 8`) is the postfix
`operator++(int)`: the loop was written `it++`, which inlines to the same loop code as `++it`. A register-argument copy that pushes
`(n + 3) / 4` (signed `cdq; and edx,3`) as the count of `PCDeviceSet*ShaderConstantsF` is a static
counterpart of Android's `NuShaderProgramSetVertexParamfv`/`SetFragmentParamfv`: callers pass the count
in floats (16 for a matrix, 4 for a vector) and the call inlines to the register count. Tiny eax-argument
copies `add [eax+4],-1` and `mov eax,[eax]` in a unit that handles `NuShaderObject`s are static
reference-count and marker helpers on it. A 16-byte copy with eax and ecx arguments that pushes a
stack argument, ecx and eax for `NuVecMtxTransform` is the unit's own static transform wrapper
(`Nu3dIncludesVecMtxTransform`, `RtlVecMtxTransform`, `EdtoolsallVecMtxTransform`), used by the line-draw
helper that transforms both end points. An uncalled `AllocPool(size, 1)` copy among a unit's editor
classes is a class-scope `operator new` of a class the unit allocates (`EdRefRTL`, `EdRefFog`), even
when its base already has one. `mov eax, ANI3_EVAL_IDENTITY_MATRIX; jmp <unit matrix copy>` is a
unit-static set-identity wrapper over that unit's register-argument matrix copy (`PcGeometrySetIdentity`,
`NuAnimMtxSetIdentityPrivate`, `DebrisMtxSetIdentityPrivate`); its users are the copies from the identity
matrix. An uncalled scalar deleting destructor around a single store, next to an uncalled copy of that
store, is a destructor that a `delete p` in the unit inlined (`PC_INPUT_RUNTIME`: `delete nu_input_state`
in `NuKeyboardOwner::Shutdown`). A hand-written `p->field = 0; operator delete(p);` gives the same caller
code but leaves neither copy. An explicit destructor call (`this->~FtpFile();`) also leaves the scalar
deleting destructor: with no inlined `operator delete` call anywhere near, that is the source
(`FtpFile::Close` destroys its message that way). A 25-byte one around an empty body is an empty
destructor called that way (VC8 emits nothing for a pseudo-destructor call on a class with no declared
destructor): retail lays it out just before its first user, so `TPool::Allocate` destroys the old
`MessageData` before reusing the slot, and the light pool frees through `light->~PC_SPECIAL_SHADOW_LIGHT()`.

**I49: `fabs` on a float in a C++ unit is the float overload.** Under C++ `<math.h>` adds inline `float
fabs(float)` and `fabsf`, which leave COMDATs (`?fabs@@YAMM@Z`, `_fabsf`). Retail's uncalled `NuFabs`
copies (`fld; fabs; fstp; fld`) come from a C unit, where `fabs` is the double intrinsic and the
narrowing to `f32` needs no cast (`PCNativeDebugFabs`).

**I50: an inline default constructor of a local is emitted as a COMDAT.** An empty `D3DXMATRIX() {}`
added so a local can be declared leaves `??0D3DXMATRIX@@QAE@XZ` in the object. Write such a function in
C, where the SDK names are plain structs (`NuCameraLookAt` in `nucamera.c`).

**I51: `add esp, 4` after a final call returns its result.** After the last call VC8 drops one pushed
argument with `pop ecx` when the result is discarded and with `add esp, 4` when the function returns it
(`LightingSetAmbientLight`: `return NuRndrSetAmbientLightPS(ambient);`).

**I52: nested guard blocks are inlined guarded wrappers.** `if (g == 0) { A(); if (g == 0) { B(); ... }
}` is several calls of small `static void X(...) { if (g == 0) Y(...); }` wrappers after inlining.
Retail keeps each wrapper's copy (I48), so write the calls (the edui renderers: `EduiRndrRect2di`,
`EduiQFntSet`, `EduiDrawLine`).

**I53: placement new from a pool is an inlined class `operator new`.** `new
(theMemoryManager.AllocPool(sizeof(X), 1)) X(...)` compiles like `new X(...)` with a class `static void
*operator new(size_t size) { return theMemoryManager.AllocPool(size, 1); }`, but only the latter emits
the `??2X@@SAPAXI@Z` copy retail keeps.

**I54: a helper's `switch` keeps the case order of its source.** An emitted copy of a static helper with
a `switch` lays out the case blocks in source order. Retail's display-list `SetOp` lists `case CALL`
first. Callers that pass a constant fold the switch, so only the copy shows it.
`NuDisplayListCreateMtlDlist` became exact once its items were written with the `Init` helper instead of
three stores. The same holds in any function: the order of the bodies a retail jump table points at is
the case order of the source (`rtlApplySetScaleLoop`: `case RTL_LIGHT_ANTILIGHT` before `case
RTL_LIGHT_CAMDIR`). Comparing the sorted table targets of retail and ours finds such swaps.

**I55: a static helper's parameter order picks its argument registers.** `SockAngleDifference(u16 to,
u16 from)` zero-extended `ax` before `cx`; declaring `(u16 from, u16 to)` and swapping the call sites
made it exact with both callers unchanged (U5; [Variables: priority, then a fixed register order](registers.md#variables-priority-then-a-fixed-register-order)).

**I56: `memset` of a one-word array keeps its store in place.** An expanded `memset(a, 0, sizeof(a))`
store stays where it is; a plain element store may sink below later loads (`Levers_StoreProgress`,
`GizPanels_StoreProgress`, `Attractos_StoreProgress`). More memset marks in I75.

**I57: the SDK `NuFabs` form of a unit's float helper.** A unit's `static f32 XxxFabs(f32 f)` is `f32
rv; *(i32 *)&rv = *(i32 *)&f & 0x7fffffff; return rv;`. An `i32 bits` body compiles to the same copy but
gives inlined callers other stack slots (`CutScene_PreUpdateFn_LSW`). Float abs written with a union and
comma expressions costs a slot; retail keeping the value in one slot (often a dead parameter's home) is
the unit's abs helper inlined (`Slide_SetTargetMom`: `MoveFabs(x) > K`).

**I58: which identical return tail a guard jumps to.** With several byte-identical `return` tails, a
guard's target shows which one VC8 merged it into, which follows the source around the returns: a `do {
} while (i < 8)` search loop instead of `for` (`edbriLoadPage`), one `return 0` at the end of an `if
(first_time) ... else if` chain (`Action_Idle`), a search helper with its own `return NULL`
(`FogHelper::CreateObject`). Rules: [Returns, guards and loops](control-flow.md).

**I59: a vector local keeps its own stack slots.** Scalar `f32` locals of disjoint scopes share slots;
struct members do not. A frame 12 bytes larger with three slots no other value uses is a `NUVEC` filled
field by field (`NuRainProcess`: `NUVEC delta`, not `f32 dx, dy, dz`).

**I60: an inlined call of a counting helper instead of the loop written out.** `while (path[path_len] !=
'\0') ++path_len;` counts in the parameter's register; the unit's inlined `NuStrLen(path)` counts in a
fresh register and copies back (`mov edi, eax`). `NuFileExtGetInfoPC` and its three callers.

**I61: the terminator at the loop index.** After `for (i = 0; i < info->len; ++i) dest[i] = ...;` retail
writes `dest[i] = '\0'`, not `dest[info->len]` (`NuFileExtGetExt`).

**I62: a clamp written as two `if`s, not `if`/`else if`.** After a `switch`, `if (a < 0) a = 0; else if
(a > 1) a = 1;` lets a case that stores the same constant jump into the clamp's store; two separate
`if`s keep the case block (`MiniKit_LSW_Draw`).

**I63: the first field a loop reads sets the base of its strength-reduced pointer.** A loop over records
keeps one pointer to a field and addresses the others from it, picking the field the source reads most.
Caching one field in a local moves the base and every displacement (`MenuUpdateMissions`,
`UpdateStatusScreen`, `AITriggerSetSysProcess`).
A field offset that retail keeps in the address (`[base + reg + 4]`) while ours adds it to the start value of the
offset: the index variable is one that an earlier loop of the function also uses. In `Episodes_ConfigureList` one
`i` runs over the area slots and then over the prior episodes (exact).

- Retail recomputing a 2D index each iteration (`shl`/`add` of row and index, then `[reg*8+array]`)
  where ours walks a pointer: the read before the loop uses the literal `[row][0]`, not the index
  variable. With `[row][index]` before the loop VC8 strength-reduces the in-loop read
  (`oneAtOnce_GetHoldRange`).
- A loop that only stores fields of `array[i]` (micro test, four- and five-field records): the base is the
  field of the second store in source order (`force, anim, dist` gives `anim`; `anim, force` gives
  `force`; `InitShop` became exact with `type` stored before `item_id`). Writing the stores in another order
  moves the base, but it also moves the registers
  (`GizForce_FindBestForceTarget`: base right, distance worse). An element pointer local, an
  `++element` cursor and a direct `array[i].field` give the same object (`edgraCalculatePage`).

**I64: conversion targets are visible in the code.**

- Float to `u16`/`i16` converts inline (`fnstcw`, `fistp`, `movzx`); float to `i32` calls `_ftol2_sse`.
  A retail inline conversion means a cast straight to the 16-bit type (`LoadAreaCharacters`,
  `Minicam_Update`).
- `u32` to float adds the 2^32 correction from `__real@4f800000` for an `f32` target and from
  `__real@41f0000000000000` for `f64`: retail's f32 constant means `u * f` with an `f32` operand
  (`Coins_LSW_Update`).
- VC8 drops that correction when the `u32` was zero-extended from a byte (`v & 0xff`, `(u8)v`) in the
  same block as the conversion, and keeps it when the conversion sits in a later block (an `if` arm). A
  retail correction where ours has none means a block boundary between the two in the original
  (`ANI_SimpleAni3PlayerV4Joint_Quat3`, group 1 byte-blend case; its group 2 arms keep it in both builds).
- An integer passed as its low byte: `x & 255` keeps an `and`, `(u8)x` gives `movzx` (a byte load
  when `x` is a wider field in memory). Retail `movzx` where ours has `and` means the cast
  (`NuQFntWrite`, the `%c` arguments).
- `(u32)(i32)x << 24` converts through `fistp qword`; retail's `_ftol2` and a signed shift is `(i32)x <<
  24` (`LoadPerm`).
- `tools/matching/refscan.py` lists functions whose two sides use different conversion constants.

**I65: an unreferenced static copy names the helper its unit wrote out.** A not-implemented function
nothing calls, with register arguments, is the copy of a `static` helper whose every call was inlined
(I48). Compare it with mapped functions of other units (relocations masked); a twin names the helper,
then replace the written-out copies with calls (`SnakeMtxSetRotationXY`, `TorpedoMtxCopy`,
`VuMtxSetIdentity`, `AiEditorSetCameraPos`, `GuideLine_Init`). If the written-out form compiles
differently from the copy, the sites did not use that helper.

**I66: a flag another thread sets is volatile.** VC8 never folds a `volatile` load into a memory compare
and reads it again at every use: `mov edx, [AreaDataLoaded] / test edx, edx` against our `cmp
[AreaDataLoaded], ebx`; `return g != 0;` gives `mov eax, [g] / neg / sbb / neg`. Only for flags set by a
background job (`LoadAreaCharacters`, `bgproc_frozen`); a global retail compares in memory elsewhere is
not volatile. Fields of a structure shared with a worker thread were volatile as well (`bgProcWorker`).
A volatile byte returned as an `int` is `mov al, [g] / movzx eax, al` against `movzx eax, byte [g]`; a
`bool` or `u8` type alone, a local copy or an inline accessor all give the folded load
(`PCFrameLoadingYieldEnabledPC`, set by the main thread and polled by the loader thread).
A volatile read also ends the reuse of globals: a global pointer loaded again in just the arm that read a field
through it, although its register still holds it, means the field is volatile (`PCSoundSampleWorker`, exact with
`valid_byte` of the sample volatile). Such a byte is still compared in memory when it comes back from an inlined
`u8` predicate, so a caller that tests memory used the predicate (`PCSoundPlayUnpositioned`, `IsSampleValid`).
For volatile stores before a call see [Instruction order (I4)](instruction-order.md).

**I67: a helper inlined in retail but called in ours lives in another unit here.** A retail function
with no calls where ours calls a small helper means the helper was visible in the original unit. If the
helper's address sits among another unit of ours, move the caller next to it (`NewCast` into
`terrain_collision.cpp` with `InsideLineF`; the `HasLayerFlag*` accessors belong to
`shader_compiler.cpp`). Check the other callers: moving `InsideLineF` the other way broke
`InsidePolLines`.

**I68: an implicit declaration in a C unit converts as `int`.** A C unit that calls a function without a
prototype treats the result as `int`: retail's unsigned conversion (`test eax, eax; jge; fadd [2^32]`)
against our plain `fild` was a missing prototype (`NuFrameEnd` calling `PcGetRefreshRate`). `/w14013`
lists undeclared calls; only callees with results or parameters narrower than `int` or floating point
change code.

**I69: clamp macros evaluate their arguments twice.** A clamp far longer than ours, that compares the
clamped value again and stores the intermediate in both branches, is the `common.h` macros nested:
`MIN(MAX(x, lo), hi)` (`NuVpSetClipRect`), `MAX(0.0f, MIN(1.0f, volume))` with float literals
(`PCSoundSetMasterVolume`; with `0.0` the zero compare becomes `fldz / fcom`). An integer clamp built in
a scratch register and moved into the variable with the last step is `n = a + b < size ? a + b : size;`
(`NuFileRead`). Separate `if` clamps give the short form.

**I70: one test per flag and per value, not the folded mask.** `(flags & (A | B)) == (A | B)`, `(context
& 0xfd) == 57` and `count <= 1` are what clang made of two flag tests, of `context == 59 || context ==
57` and of `count < 2`; VC8 compiles each source test as written. Write the tests one by one
(`LightSabreStreakCode`, `UpdateGameObjects`). The mask form is right where retail has the `and`/`cmp`
pair (`TightRope_InRange`). Retail `test al, al; je; cmp al, 1; je` on one byte where ours has `cmp [m], 1; jbe` is
`x == 0 || x == 1`, not `(u8)x <= 1` (`MoveGameCamera` sock index).

**I71: stack slots name variables.** Replaced by the stack-slot algorithm in [Stack slots and frame size](stack-frames.md)
(the old wording, slots ordered by reference count, was incomplete). Its examples still hold:
`CutScene_DrawSubtitles` reuses one `fade` local for both fade bounds, which then outweighs `alpha`;
three adjacent slots in x, y, z order are one `NUVEC` (`Tag_DrawIcon_Batman` sums its locators into one
vector).

**I72: scratch registers rotate per temporary.** Rule and examples (`Arcade_CoinCollected`,
`SetDrawGoldBrick`): [Temporaries: the rotation EAX, ECX, EDX](registers.md#temporaries-the-rotation-eax-ecx-edx).

**I73: callee-saved registers follow priority and overlap.** Rule and example (`GizBuildItMul`):
[Variables: priority, then a fixed register order](registers.md#variables-priority-then-a-fixed-register-order).

**I74: base and index of an address follow the operands' identity.** The first operand of the sorted
addition is the base. Rules and examples (`GizAction_SetAIMessage`, `SecurityDoors_AddGizmos`; a member of
a local structure that only inlined helpers name, `LoadSourceLines`; a sum of a pointer and a call result
in a local of its own, `Action_FaceLocator`; an expression more in front of the pointer, `BackFlipCode`):
[Base and index order in an address (U1)](registers.md#base-and-index-order-in-an-address-u1).

**I75: memset and runs of stores.**

- A zero held in a register for a run of adjacent clears, with later `= 0` stores reusing it, is a small
  `memset` (`SpeederChaseA_Init`: `memset(LevSfxFlag.playing, 0, 9)` for two dword and one byte store).
- Dead-looking zero stores before a pair of globals is filled are a `memset` of an array or struct
  (inline memset stores are not removed), not `a = b = NULL` (`PCGraphicsInitializeFramebuffers`).
- Runs of stores at ascending addresses from one register, float fields included as integer zero, are a
  `memset` of the struct; descending stores are a chained assignment `a = b = c = 0` (floats from
  `fldz`); an ascending run of -1 through a copied register is a small loop or a memset with -1
  (`PC_DEVICE_BACKEND` constructor).
- A dead zero store into an otherwise unused slot is a small struct built in a local: `SYS sys;
  memset(&sys, 0, sizeof(sys)); sys.first = ...; *world->sys = sys;` (`Plugs_ReserveBufferSpace`; `SYS
  sys = {0};` loses the slot).
- A `memset` call whose destination is formed in `eax`, where `memset` in the source takes another register,
  is a byte loop VC8 turned into the call: `i32 n = 0; do { bytes[n] = 0; } while (++n < size);`
  (`PC_INPUT_RUNTIME` constructor exact). The `for` form of the same loop stopped the inlining of the member
  function called after it.
- A sum of shifted parts stored to a global: the last step went through an `i32` local (`i32 packed = (swapped
  << 8) + ...; global = packed;`, `NuRndrFxSet`, 83.33 -> exact). A `u32` local for an earlier part did nothing.
- `memset` before a base-class pointer adjustment keeps its null test ([Marks of an inlined helper or a second variable](inlining.md#marks-of-an-inlined-helper-or-a-second-variable)).

**I76: a pointer chain written out at each use (memory operand folding).**

- Retail tests a field in memory (`cmp dword [ecx], 0`) and loads the same field again a few
  instructions later, where ours loads it once: the source wrote the chain out at every use
  (`object->ai_packet.opponent->owner`) and had no pointer local for the middle step. VC8 commons the
  first step but not the one behind it. Delete the local (`Condition_ShouldAttackOpponent`,
  `Condition_IsAlive`, `GizTurrets_BoltHitPlat`). A repeated NULL test of the same pointer next to such
  a re-read is the same mark.
- Retail loading a global table base into a register (`mov eax, [LDataList]` then `imul / add`) where
  ours folds `add eax, [LDataList]`: the full indexing expression was written at each use, with no
  element, pointer or index local (`CutScenePlayer_GetText`).
- `cmp byte [index*256 + table + N], 0` with the table address in every operand is direct indexing
  (`pages[page * 256 + N]`), not a row pointer local (`PC_INPUT_RUNTIME::CombineUiButtons`).
- Retail re-testing a pointer it has just proven non-null: the guard tested the field chain and the
  local was assigned inside the branch (`if (p->cable != NULL && p->cable->target != NULL && ...) { bomb
  = p->cable->target; }`), not `(bomb = p->cable->target) != NULL` in the condition
  (`Action_ProbeDroid`).
- An index read twice through the expression instead of a pointer local (`CurrentStart`:
  `socks[index].current_speed`).
- A sum with a global has a form of its own (micro-tests, and `WorldInfo_ReArrangeBuffers`): `a = b + size;`
  loads `size` into a register of its own (`mov edx, [size] / add eax, edx`), also when written as `b += size;`
  if the next statements in the same block move `b` on to `a`. `add eax, [size]` needs the `+=` in one block and
  the use behind a join: a common tail of two arms, or a flag set in both arms and tested behind them.

**I77: result variables and flags.**

- A zero held in a callee-saved register and returned with `mov eax, ebx` on two fail paths: a result
  initialised to NULL and returned (`T *object = NULL; ... if (memory != NULL) object = new (memory)
  T(); return object;`), not `return expr;` (`CreateObject<EdRegistry>`).
- Retail returning a register zeroed for the result at entry: the search loop sets `result = 1; break;`
  and falls to one `return result;` (`NuSpecialClipTestShadowLights`).
- A `return result;` read from the stack slot inside a switch or loop: the branch set a flag (`lost =
  true; break;`), the rest sits under `if (!lost)`, and there is one `return result;`
  (`NuNetEmu::SendTo`).
- A search loop whose `break` jumps straight into the found arm, where ours re-tests the loop bound
  after the loop (`cmp eax, ebx; jae`): a flag set before the `break` (`shared = 1; break;` then
  `if (shared)`), not `if (other < end)`. VC8 threads the constant flag but not the bound
  (`instNuGCutSceneCleanUp`).
- `f(...)->field = value;` evaluates `value` before the call (the float goes through a stack slot);
  retail loading it after the call is a result local and a second statement (`instance = f(...);
  instance->field = value;`, `instNuGCutSceneCleanUp`).
- Exit-block shapes of result variables: [Returns, guards and loops](control-flow.md).

**I78: inline string and memory intrinsics.**

- `mov cl, [eax] / mov [edx+eax], cl / add eax, 1 / test cl, cl / jne` with `edx = dest - src` is an
  inline `strcpy`, not a byte loop; `strlen(file) + size + K` repeated in every branch means no size
  local (`NuAlloc`).
- `if (memcmp(a, b, n) != 0)` builds the -1/0/1 value and tests it; retail's direct `jne` needs the
  result in a local first: `different = memcmp(...); if (different != 0)` (`NuFree`,
  `NuAllocCheckRecords`).
- An inline `memcmp(..) != 0` in an `if` loads the second buffer's byte first; inside an assignment the
  first buffer's (`MenuUpdateCustomiser`).

**I79: by-value parameters.**

- Three float parameters in a row may be one vector passed by value: its fields load higher offset first
  whatever the expression order, and an inlined float value lands in another dead parameter's home
  because a struct parameter never lends its slot (`edbitsVector2YZRot(i16 *ry, i16 *rz, NUVEC vector)`;
  callers push the same way, so only the definition and prototype change).
- A constant used once as a call argument but held in a callee-saved register from early on is a
  one-word struct or union local passed by value (`VARIPTR end; end.addr = 0x7fffffff; f(.., end);`);
  the position of `end.addr = K;` decides where the load lands (`cbLoad`, `rtlLoadSet`).

**I80: statements written in both arms.**

- A store repeated in both arms (`lea; mov [m], r; jmp` plus a second store) where ours has one store
  after the join: `if (c) x = a; else x = b;`, not `x = c ? a : b` (`CutCharacterFixPtrs`).
- A call written in both arms is merged by VC8 but leaves its stack cleanup apart; a reversed struct
  copy is two identical assignments ([Marks of an inlined helper or a second variable](inlining.md#marks-of-an-inlined-helper-or-a-second-variable) and [Returns, guards and loops](control-flow.md)).
- `v < 7 ? 3 : v - 3` against `v >= 7 ? v - 3 : 3` decides which arm is computed before the branch
  (`ImplodeReadOffsetLengthsPrivate`).
- An `if`/`else` storing one of two values to a global, with retail loading the second value into a dead
  register: a local set from the first source and replaced in the `if` (`i32 aspect = a; if (aspect ==
  AUTO) aspect = b; global = aspect;`, `PC_DEVICE_BACKEND::ApplyAspectMode`).
- A `?:` that selects a variable or 0 (`cond ? rotation : 0`) was `if (!cond) rotation = 0;`
  (`DrawSubItems`).
- A byte compared and widened at once (`cmp cl, 5 / movzx ecx, cl / mov edx, 8 / jbe / mov edx, 9 /
  sub edx, ecx`) where ours widens after the branch: the arithmetic on the byte is written in each arm,
  the fall-through constant's arm first (`if (d <= 5) { n += 8 - d; } else { n += 9 - d; }`, not `base =
  8; if (d > 5) base = 9; n += base - d;`, `ReleaseHearts`).

**I81: flags, bitfields and member types at one site.**

- `test byte [p+N+k], 1` in retail against our `test dword [p+N], mask` is a bitfield read at that site,
  the reverse a mask. Both occur on the same flag words (gameobject 0xe20/0xef4, shader filter 0x1b8),
  so the original mixed both views through a union.
- `shr reg, N / and reg, 1` kept as a value and tested twice is `(flags >> N) & 1`, an unsigned bitfield
  read in both conditions (`GizObstacles_Update`).
- `x->bit = !x->bit` on a signed 1-bit bitfield extracts and re-inserts the value (`not / and / shr /
  add / xor / and / xor`); the unsigned form is `not / xor / and / xor` (`eduimenu_s.pinned` is signed).
- A one-bit store of a computed 0/1 value tells the base type of the bitfield. For `p->bit1 = (w & 0x40)
  != 0` an `unsigned` field folds the two shifts (`shr reg, 5 / xor / and reg, 2 / xor`), an `int` field
  keeps them apart (`shr reg, 6 / add reg, reg / xor / and reg, 2 / xor`, `shl reg, k` above bit 1), and a
  `u8` field does the insert in byte registers (`shr ecx, 6 / add cl, cl / xor cl, [m] / and cl, 2`). No
  spelling of the right-hand side changes which of the three comes out; a `bool` local or an inline `bool`
  helper adds a `movzx`, an `if`/`else` of 1 and 0 adds `and reg, 1` (`eduicbInteractColourPick`: the
  colour picker's `dragging_colour` and `dragging_saturation` are `int` fields, like `eduimenu_s.pinned`).
- A signed field that is compared and then changed in place has no shift down: `if (p->count > 0) {
  p->count--; }` on `i32 count : 5` at bit 13 is `and reg, 0xffffe000 / shl reg, 14 / test / jle`, then
  `and / shl reg, 14 / sar reg, 14 / sub reg, 1 / xor / and reg, 0x3e000 / xor`. Read into an `i32` local
  first it is `shl reg, 14 / sar reg, 27 / test`, then `shl reg, 13 / sub reg, 1`. An array indexed by a
  signed one-bit field, `buffers[p->bit & 1]`, is `add reg, reg` (or `shl`) up to bit 31, `sar reg, 31 /
  and reg, 1`; a mask test with `?:` is `and reg, mask / shr` (`instNuGCutSceneUpdate`).
- `movzx reg32, reg8` in front of `shr reg, N / and reg, 1` (or `and reg, K` for a returned power of two),
  where the byte was already in a register from earlier tests of the same flag byte, is a **branch**
  turned into a value: `if (p->bit) { return 1; } return 0;`, the same with `if`/`else`, or an `if`/`else`
  assigning 1 and 0. The value forms `return p->bit;`, `(p->flags >> N) & 1`, `(p->flags & M) != 0` and
  `p->bit ? 1 : 0` are narrowed before the byte is shared and lose the `movzx`. With the flag byte loaded
  from memory at that spot both forms give `movzx reg, byte [m]`, so the mark needs the earlier tests
  (`Techno_GetOutput`, `CheckOutputConditionFlowBox`). In the second the low byte of a `u16` flag word
  is widened: the tested bit was a member of the `u16` bitfield, not of a separate byte view.
- Bitfield tests of one word in one condition merge: `test cl, cl / jns / test cl, 3 / jne` is `p->enabled
  && !p->interacting && !p->being_pulled` (bit 7, then bits 0 and 1 of a `u16` bitfield); the mask form
  `(flags & (A | B | C)) == C` gives `and cl, 0x83 / cmp cl, 0x80` (`Levers_Draw`). A one-bit copy
  `d->bit = s->bit` is `mov r, [s]; xor r, [d]; and r, mask; xor [d], r` (`GameCreatureInteraction2D`,
  `antinode_clockwise`); an `int` stored into bit 0, `p->rotating = group->platform_flags`, is the same
  with no shift (`TerrainInitEx`).
- `movzx eax, word [p+N]; test al, 1; ...; test al, 8` where ours reads `mov al, byte [p+N]` is two
  members of one `u16` bitfield in one condition (`path_info->on_path && !path_info->narrow_path`); the
  mask tests of a `u8` view (`(flags & 1) != 0 && (flags & 8) == 0`) load the byte (`TerrainPlayer`).
- `mov eax, [m]; shr eax, N; and eax, 1; je` (or `shr eax, 0x1f; test al, al`) where ours has
  `test [m], mask` is a flag read as a value: `(u8)(filter->variant == 0 ? (flags >> N) & 1 : 0)`
  (`PC_SHADER_FILTER_LAYER_BIT`), not `filter->variant == 0 && (flags & mask)`; a 1-bit bitfield member
  still gives the mask test. The ternary also has no `&&`, so calls after it keep a higher inline site
  weight (`ShaderBuilderGen::Configure`: the last `HasLayerFlag4` site inlines only with the value form).
- `fld`/`fstp` against our `mov` for a float member is member-wise float assignment against a struct or
  integer copy, and the reverse.
- `mov r, [m]; mov [esp+N], r; fild [esp+N]` against our `fild [m]`: the integer was read into a local
  first, or the member is volatile; no plain member type gives it.
- Retail's unsigned conversion (`test r, r; jge; fadd [2^32]`) of a `u32` that only holds a byte
  (`(u8)v`, `v & 0xff`) against our plain `fild`: retail writes the `(f32)value` conversion inline at
  every use. With `f32 next = (f32)value1;` in the same block VC8 sees the zero extension and drops the
  test (the five `ANI_SimpleAni3PlayerV4Joint_*` group-1 key pairs, as exact `Blend_EulerQuat`).
- An integer store (`xor esi, esi`, `movzx esi, word [global]`) that retail places after the `ftol` call
  of a float expression, where ours has it before: the scheduler does not move integer stores across
  that call, so in source the integer assignment comes after the float statement. In a
  switch over steps, put each arm's angle assignments after its blend expression (`RedBrick_Alt_Draw`).
  A value copied to several floats with no `blend` local is assigned to the first target and the others
  copy that target (`title_alpha = ...; cheat_alpha = title_alpha; ...`).
- A constant vector global (`v000`) whose components retail keeps in ESI/EDI/EBP for several by-value
  calls, in the reverse order to ours (z in ESI): the global is passed directly at each call, with no
  local copy (`GameCameraMakeMiniCut3`).
- `movzx eax, byte; and eax, 1; je; ... mov eax, 1` is an int-returning helper expanded in place (`which
  == 0 ? descriptor->shadow_set & 1 : 0`), not `(x & 1) != 0` (`test byte, 1`).
- A byte field stored from `mov eax, 1 / xor eax, eax` then `mov byte [field], al` (ours `mov al, 1`) is
  written `(cond) ? 1 : 0`.

**I82: inlined helpers seen from the caller.**

- A 0/1 value with one `xor eax, eax; jmp` per failed condition and one `mov eax, 1` is an inlined small
  function with early `return 0;` lines; a `&&` chain, nested `?:` or nested `if`s give one shared zero
  block (`InitSurfaceInfo`: the existing `IntersectWater` and `UnderWater`).
- The same float stored twice to one address (`fst m; fst m`) is an inline setter's store followed by an
  explicit store in the caller; written by hand the second store is removed
  (`PC_SPECIAL_SHADOW_LIGHT::SetupCustomCameraFrustum`, the unit's vec4 setter at 0x5c1680).
- Two guards sharing one return block inline after the second test, the first test jumping forward into
  it: a small accessor defined earlier in the unit (`if (!IsSampleValid(id)) return -1;`,
  `AllocateVoice`). Look for an existing accessor before combining tests by hand.
- A matrix assignment done as `mov eax, src; lea ecx, dst; call` is a call of the unit's
  register-argument copy helper (`NuAnimMtxCopyPrivate` in `NuCameraSetEx`).
- Every such helper has an out-of-line copy in retail (I48); find it before writing one ([Working method](README.md#working-method)).

**I83: small spellings of locals and values.**

- A global pointer loaded once and used for store, increment and compare, where ours reloads it after
  each store, is a local copy of the pointer (`i32 *count = NuPortalFrustumCount;`, `allocateFrustrum`,
  which also made `copyFrustrum` exact).
- A global float stored to a stack slot before an `if` and read there in both branches is a local copy
  (`f32 aspect = global_camera.aspect;`, `NuCameraSetEx`).
- Retail sign-extending the register it just stored and storing late, where ours stores first and
  reloads the global: the later use read the field just assigned (`o->context_animation = X; t =
  AnimDuration(id, o->context_animation, ..)`, `Buck_Start`).
- A call argument read from the parameter's stack slot after a loop that changed the value in a
  register: the loop worked on a copy (`i32 search_key = key;`) and the call passes the parameter
  (`PC_INPUT_RUNTIME::SelectConfiguration`).
- `test ecx, eax` against `test eax, ecx` where one operand is a local computed just before: the test
  used the expression itself and the local was declared inside the branch
  (`PC_INPUT_RUNTIME::ServicePendingCapture`).
- `row = index / columns; index = row * columns + column; if (index >= count) index = row * columns;`
  keeps quotient and product in two registers; a local holding the product multiplies in place
  (`HubMoveFreePlayCursor`).
- A pointer fixup on the parameter register itself (`test esi, esi; je; add esi, delta`) is `data = data
  != NULL ? data + delta : NULL;` on the parameter before the typed copy (`NuAnimData2FixPtrs`).
- Float sums stored and reloaded as `f32` after every term, starting with `+ 0.0`, were accumulated in
  place (`r.x = 0.0; r.x += a; r.x += b;`), with double terms computed row by row (`VecRotateAxis`,
  closer but not exact).
- A loop-invariant sum computed before the loop's entry test (`lea ecx, [eax+0x10]` above the first `je`),
  where ours adds it after that test, is a named local assigned before the loop (`needed = size + 16;`
  then `GetSize(block) > needed`); the same sum written in the loop condition is hoisted only into the
  guarded preheader (`NuAllocManagerAllocate`).

**I84: vector and array locals.** Several same-typed vector locals in ascending address order (first at
the lowest slot) were one array (`NUVEC4 corners[4]`); separate locals come out descending. Three
12-byte vectors spaced 16 apart are 4-vectors with only x, y, z assigned
(`OcclusionManager::AddOccluder`). A 16-byte unused gap after three 4-vector rows is a whole `NUMTX`
with rows 0 to 2 used, and a float temporary sharing its slot with an earlier scratch float is that
variable reused (`NuDisplayListUpdateSpecial`).

**I85: a release at the end of every scope is a destructor.** A class whose locals and by-value
parameters all end with the same cleanup call (`message.Release();` before each `}` and `return`) had a
destructor. Retail shows it three ways: a temporary passed by reference straight from its constructor
(`push eax` after `call ??0`, then the cleanup inline behind the call: `message = NETMESSAGE(0xc);` in
`FtpFile::Update`), an uncalled scalar deleting destructor (`test byte ptr [esp+8], 1` /
`call operator delete` / `ret 4`) where the source has `p->Release(); delete p;`, and an uncalled copy
of the cleanup under the destructor's name. The out-of-line copy rule then also says which helpers the
destructor used: retail keeps `MessageData::DropReference` next to `~NETMESSAGE` and no copy of
`Release`, so the destructor called `data->DropReference()` itself.

**I86: shape differences that show in the call, branch and access counts.** Each of these was found
from `fingerprint.py` before any register work, on a function of 2 KB or more.

- Retail compares with the register of a tested value (`cmp byte [p+1], bl`) where ours compares with the
  literal: VC8 propagates a tested constant only into the variable that was tested. Retail tested another
  expression of the same value (`*p == '&'`) and compared the variable (`p[1] == token`)
  (`ShaderLexicalReader::Next`; the arms then become identical and merge, so it is not landed there).
- Retail forms an element address with its own `lea r, [base + index*4]` and reads `[r + disp]` where ours
  folds it into one operand: the element went through a pointer or reference local, even one used once
  (micro test). VC8 computes it where the local is assigned, so the place of the assignment shows in the
  schedule (`LoadGizmoSys`: retail forms it after the guard tests, not landed).
- Retail stores a field, stores it again and re-reads the source of the second store where ours forwards
  the value and drops the first store: the second store's source is read through another pointer that may
  alias. In `DogfightResetCrosses` (exact) that pointer is the reference parameter of an inlined vector
  helper: the matrix rows are filled with `ChrisVuVecSet` and `ChrisVuVecSetOrigin`, and only then
  `rows[1].z = rows[0].z`. Look for the unit's small vector helpers behind any run of component stores;
  they also move the base of the loop pointer and the x87 operand keys (`DogfightResetSpace` exact with
  `ChrisVuVecSub`, `Scale`, `Add` and `Length` in place of the written-out components).
  The same helpers with the matrix rows passed directly (`ChrisVuVecDot(fighter->matrix.rows[2], offset)`),
  and no row pointer locals, made `ProcessFlightGroup`, `CollideBoltStarFighter` and `StarFighterFire` exact.
- Two twin loops that split a register differently from retail, together with `mask & global_mask` tests whose
  operands stand the other way round: the pointer locals of a global array (`player = Player[i]`) leave the
  function over a hundred temporaries short, and the sort key of a temporary wraps. The full expression at each
  use (`Player[i]->`, `LevGameObject[0]->`) turned the tests, the split and the later scratch registers
  (`EmperorFightA_Update`, still open in two places).
- Declare vector locals in the block that uses them when retail schedules stores freely around them and
  gives them shared slots (`ProcessStarFighter`: `direction` per block); declare them at function scope
  when retail holds a load back until after the store before it (`ChrisAnakinCUpdate`: `position` copied
  to a matrix row). A scalar that is used once goes straight into the helper's argument: every extra
  `f32` local shifts the x87 operand keys (`CalcSplinePoint`, `fraction * fraction` passed to the scale
  helper; `ChrisVuVecAdd(d, v, v)` gives the `fadd st, st` of a doubled vector).
- The end of a scope decides slot sharing for address-taken locals: they block the slot until their scope
  ends. Retail keeps the slots of `&red, &green, &blue` out of reach of a later arm's locals: declare them
  in the block that holds both arms (`else { i32 red; ...; if (...) {...} else if (...) {...} }`,
  `Attracto_MoveCode` exact), not in the arm that uses them.
- Two registers swapped between a pointer or index local and a parameter: assign the pointer inside the
  guard, `if (world == NULL || (attracto = world->attractos) == NULL)` (`Attractos_Reset` exact).
- A run of zero stores that retail keeps as one unit, with other constant stores (`or edx, -1`) placed in
  front of it: a `memset` over adjacent members, not single assignments (`ResetPlayerAI` exact).
- `return` guard or enclosing `if`: the condition compiles to the same branch, but the blocks count
  differently for register priority, shared constants and the order of the return blocks. Try the other form
  when only registers, a constant in a register or the epilogue copies differ (all exact):
  `Action_SetDoomedEscapeLocator` (`if (first_time) { ... } return 1;` gives `name` its register),
  `Action_SnapToLocator` (`if (object == NULL) return 1;` stops a register for the constant 1),
  `Action_MoveForward` (one `&&` chain around the body, no early return 0), `Action_SetRunSpeed`
  (`return 1;` inside the arm and `return 0;` behind it).
- Retail forms a pointer and jumps on the flags of that very `add` (`add eax, 0x30; lea edx, [esi+0x60];
  jne`), with one arm's code behind the jump: the arms only set the pointer, one of them to NULL, and
  one `if (target_position == NULL)` after the chain holds that arm's code. VC8 threads the arms with a
  known value past the test (`StarFighterFire`: also the order of the blocks).
- One shared `return 0` block at the very end of a function that ours places between the arms: the arms
  set a flag and the common code sits in `if (hit != 0) { ...; return 1; } return 0;`, not behind early
  `return 0;` guards (`CollideBoltStarFighter`; the threaded flag leaves no trace).
- The bodies of a nest of inside tests come in the order test, set, next, with every failure going to the loop
  end, where ours, written with `continue` guards, has other x87 pairs and block ends: the tests are positive
  and set a flag, tested once per shape (`if (facing == 0) { continue; }`). Two alternatives chosen by a side
  value are one condition, `(side != 0 && ...) || (side == 0 && ...)`, with one store of the flag; a store in
  each arm lets VC8 thread the later test of `side` (`NewCast` 96.6 -> 98.9, not exact).
- Retail `add [field], -1; cmp [field], 0; je` where ours branches on the flags of the `add`: the
  decrement goes through a second pointer (`i32 *remaining = &spline->remaining; --*remaining;`) and the
  test reads the member (`ProcessFlightSpline` exact; micro test: both through the same pointer, a `u32`,
  a `switch` or an inlined helper all use the flags).
- A compare that retail schedules above a run of stores while its branch stays behind them, with an
  if/else of two stores that ours turns into `sbb; and`: the whole run is written in both arms and VC8
  hoists it above the branch (`DogfightResetWorldRecords` exact). Float stores that retail keeps behind
  integer stores of another member: the integer stores go through a pointer local (same function,
  `formation = &space->formation`), which stops the scheduler from moving them past each other.

- One more `cmp reg, -1` in retail after a chain of validity or index tests: the value was selected into
  an `int` by `if / else if / else x = -1` (or a copy set to -1 inside nested ifs) and tested against -1
  once (`Bolt_Shoot`, `Grapple_MoveCode`).
- One more `lea base+index` in retail before a branch: no cached pointer local, the full member chain is
  written at each read (`Bolt_Shoot`).
- A count that runs in the parameter's home slot (`mov [esp+x], n` / `sub [esp+x], 1`) next to a byte
  offset that steps by the element pair: the loop had a second index (`for (i = 0, component = 0; i < count;
  ++i, component += 2)`, `NuRndrLineStrip2di`, `NuRndrTriStrip2di`).
- An `fld` / `fmul` in retail above a `rep movsd` whose product is only converted below it: the product was
  assigned to an `f64` local before the struct copy (`NuHGobjEval`).
- Retail tests again a value our build threads through, and reloads it after a call inside a branch: the
  field was read at every test, not copied into a local first (`JumpCode`).
- A missing dword read where ours has a byte read a few bytes higher: the test is on the dword member with
  the shifted mask (`GameAIProcess`).
- `xor r, [m]; and r, mask; xor [m], r` in retail against load, compute, store in ours: a real bitfield
  member; no mask spelling gives it (`UpdateGameObjects`).
- The same call in each arm (`push A; jmp` / `push B; call`): the call is written per arm, here through
  the unit's small inlined helper (`PC_CONTROL_SCREEN::Update`). `add esp, N; push` between two calls, or
  a shared tail that ours duplicates: the call is written once after the if/else
  (`Hub_DrawFreePlaySelect`). Count retail's call sites to tell the two apart.
- A missing compare with a dead load left over: both arms assign the same value explicitly; there is no
  default before the chain (`DrawSubItems`).
- A `cmp [esp+N], const` on a slot never written before it: a local reached by an existing `goto` past
  its assignment (`DrawPanel`, as the Android source has it).
- A unit-private global float read once and kept across float stores through pointers: the global is
  `static` and used directly, not through a local (`EmperorFightA_Update`).
- A constant kept on the x87 stack across the whole function where ours reloads it: fix `break` against
  if/else, early returns against a wrapping `if`, and the switch case order first
  (`ProcessStarFighter`).
- A reload and retest laid out of line behind the return block: the check is written in both arms of an
  if/else (`CharacterTestPathCnx`).
- `jbe` after `cmp [mem], 0`: an unsigned count compared as `> 0`, not a truth test (`ObjHitObj`).
- Call or store tails that retail keeps apart and ours shares: an if/else-if chain over the states where
  we wrote `if` plus `continue` per block (`DebrisProcessControlChunks`). One block that every arm jumps
  to, the reject arms too: written once after the chain, with the pointer it advances assigned in each
  arm (`NewScanHandelSubset`).
- Sign tests and a bias add on conversions of zero-extended bytes to float: the cast is written at each
  use, not once into a float local (`ANI_SimpleAni3PlayerV4Joint_Blend_EulerQuat`).
- `index * stride + absolute displacement` at each access where ours adds the base into a register once:
  an index local and the full array expression at each use, no cached element pointer
  (`InitStatusScreen`). A separate `lea base+disp+4` for a write cursor: the cursor is its own full
  chain (`&x->words[1]`), not the header pointer plus one (`NewScan`).
- A down-counter with stepping pointers and no branch on the index: array indexing on the loop variable,
  not swapped pointers; a frame smaller than ours: one local reused across unrelated blocks
  (`GameObjectStuffAfterAnimation`).
- `cmp a, b; jge; sub b, a; je; mov r, b-a` then a loop ending in `sub r, 1; jne`, where ours steps the
  index and compares with a bound reloaded from the stack: the bound is its own local, not an
  address-taken one (`&section_size` passed to a read keeps it in memory), and the loop counts up to
  the difference inside a range test: `total = size + 4; if (read < total) for (n = 0; n != total - read;
  ++n)` (`NuGScnUploadGfxDataFromFilePS`, the Android form). A zero stored to a slot before a loop and
  passed by address inside it: the out-parameter local is set once before the loop.
- A merged or unmerged return tail can be the effect of a register shift earlier in the function, since
  tail merging runs after register allocation (`SuperCarry_MoveCode`).
- Retail tests a value again right after testing it: a condition that our source repeats in several arms
  is one check after the if/else chain (`UpdateGameMenu`).
- `mov [mem], 1` followed by `cmp [mem], 0`: the flag is set in one arm of an if/else and tested once
  after it, not returned early in that arm (`Action_HelpWithTriggers`).
- Retail's return block inline and the tail not copied: several separate `if (...) { cleanup; return x; }`
  guards, not one `||` guard (`PlatformChecks`).
- A guard that reads the global directly, with the local copy of that global assigned after the guard,
  keeps a field address out of a saved register (`PlatformChecks`).
- The same element address computed again (field and index re-read, even back to back) for groups of
  one call's arguments, where ours computes it once: some arguments are small structs passed by value
  (Android's `RGBA` colour union), and each by-value copy ends the address reuse (`AddSurfaceRipples`).
- A colour store in each arm of the overbright test instead of one store after it: this caller inlines a
  helper that stores in each arm (Android `NuRndrPrimSetColour`), not the converted-local form
  (`NuRndrSphereMtx`, not landed: the shared helper is right for the other callers).
- `movzx r32, byte [field]` for an argument where ours reads the whole field and masks it with `and 0xff`:
  the argument is a `(u8)` cast, not `& 255`; a `movzx` of a byte register after a ternary is the cast
  of the whole ternary (`(u8)(i < 32 ? 1 : i)`) (`NuQFntWrite`).
- `lea r, [items - 0x10]` after the cursor step where ours keeps the old cursor (`lea r, [items]`): the
  step comes first and the element is taken back from it, `list->items++; first = list->items - 1;`, not
  `first = list->items++;` (`NuDisplayListBurstRndrSpecial`, as its sibling `DisplayListProcessGeomPC`).
- `fst [slot]; fld [slot]` of the same x87 value before each inlined operator call, where ours keeps it
  on the stack: the argument of the inlined by-value `f32` parameter is an expression, written again at
  each call (`v * (1.0f - t)`; VC8 computes it once but stores each copy to the parameter's slot), not a
  local computed once (`f32 complement = 1.0f - t;`); a plain variable argument such as `t` is not stored
  (`BezierLineLength` with t 75 -> 94, `BezierLinePos` 80 -> 97; `VuVecMake(s0 * scale, ...)` rather than
  `top_s` locals in `EdDrawPolyCylinder`, 88 -> 94).
- Two `if (type == 7)` / `if (type == 8)` tests on one register without the jump from the first arm past
  the second test (ours threads that jump): the type is the field read twice (`item->type`), which VC8
  loads once but does not thread, not an `i32 type` local. A register copy of a pointer (`mov edx, ecx`)
  in one arm can be that arm reading the pointer field again (`picker->selected_stage->hue`) instead of
  the local that holds it (`cbgpcfgCopy` exact, the same form as its exact sibling `cbgpcfgPaste`).
- `fmul [0.25]; fmul [-65536.0]` where ours has `fmul [-0.25]; fmul [65536.0]`: VC8 moves the sign of a
  negative constant factor onto the first constant of a product chain, in every one-expression form
  (`x * 0.25 * -65536.0`, `-(x * 0.25 * 65536.0)`, `x / 4.0 * -65536.0` all give the same code). Retail's
  order comes from the first product held in a local, `f64 turn = NuFmod(t, 4.0f) * 0.25;` then
  `turn * -65536.0`; the local takes no slot (`DrawPlayerHud` group B 4 -> D 0).
- `test byte [field + 1], 1` where ours has `test word [field], 0x100`: the flag is a bitfield member of
  the u16 (`lever->hide_base == 0`), not a mask test on the whole word; VC8 narrows a member test to its
  byte, a mask test it keeps at the field's width (`Levers_Draw` exact; GIZMO_LEVER has both forms).
- `mov eax, [field]; cmp eax, imm` where ours compares memory directly and eax is dead after the jump:
  the value was tested a second time in source and the arms of that test were identical, so VC8 merged
  them after it had given the value a register. Write the second test with its two copied arms, as the
  sibling that needs different arms does (`MenuUpdateFormatConfirm` exact: `id == MENU_SAVE` with both
  arms `BackupMenuNoFn(); NewMenu(MENU_FORMAT_CANCEL, 1, -1);`, like `MenuUpdateFileCorrupt`).
- `neg / sbb / and reg, K` followed by `test reg, reg` where ours has `test reg, K`: the value comes from
  an if/else that assigns two constants, not from a `c ? K : 0` ternary. VC8 folds a ternary into the
  later `> 0` test but turns the if/else into the select only after that. A literal at a later use
  (retail `push 0xa`) means the source passed the constant, not the variable (`Hub_LoadAndFixUpMiniKits`
  exact: `if (flags & AREAFLAG_MINIKIT) piece_count = 10; else piece_count = 0;` and
  `MiniKit_InitPieces(..., 10, ...)` as in Android).
- `movzx eax, ax` twice in a row on a call result before it is passed on: the result was stored to a
  u16 local and the local passed (`u16 angle = qrand(); NuVecRotateY(..., angle);`); a `(u16)` cast at
  the argument gives one `movzx` (`GizForces_Update` B 3 -> 2; `Text_LoadAndFixUpStrings` C -> D with
  `u16 character = *word;` for a u8 byte passed to a u16 parameter: `movzx ax, al; movzx eax, ax`).
- A 16-bit load into a register (`mov dx, word ptr [...]`) that is then tested (`test dx, di`) where ours
  tests memory (`test word ptr [...], di`) or zero-extends (`movzx edx, word ptr`): a volatile u16 read.
  VC8 never folds a volatile load into the test; `& (u16)mask` makes the test 16-bit
  (`PCSoundSampleWorker`, the bit array shared with the worker thread, exact with
  `((volatile u16 *)PCSoundMixDestination)[i / 16] & (u16)(1 << (i & 15))` and the volatile sample flags of I66).
- Retail `fcomp qword ptr [zero constant]` + `test ah, 0x41` where ours has `fldz; fcompp` +
  `test ah, 5`: the comparison was written with the constant first (`0.0 < x`). `x > 0.0`, `x > 0` and
  `x > 0.0f` all load the zero with `fldz` (`SmartTextEx` B 2 -> 1 with `if (0.0 < limit)`). Products on
  both sides do not follow source order alone: `GameAnimSet_JumpToAnimPos` got worse when swapped and is exact
  with the swap plus one moved table entry ([x87.md](x87.md#the-key)).
- Retail walks a buffer with a pointer register (`mov edi, [buffer]` in the loop preheader, `add edi, size`)
  where ours reloads the base each iteration (`mov eax, [esp+x]; fld [edi + eax]`): the buffer pointer had
  its address taken (a lock or alloc out-parameter) and the source copied it to a plain local before the
  loop (`fun_005f9740` C -> D with `vertex = vertices;` after `PCDeviceLockVertexBuffer(..., &vertices, ...)`).
- Retail `movzx eax, word ptr [...]; cmp eax, 0xffff` and the index taken from `eax` where ours has
  `cmp ax, 0xffff` and a second `movzx`: the u16 field was read into an `i32` local first
  (`NuGScnUpdate`, `i32 special_index = instance->instance_index;`).
- Retail `fstp dword ptr [slot]; fld dword ptr [slot]` on a sum right before `fmul [scale global]` and
  the `ftol` call, where ours multiplies the sum on the stack: the sum went through an inlined helper's
  f32 parameter (`eduicbRenderProp`, `points[0] = EduiScaledX(button_x + button_size * 0.1f)` through
  the unit's existing `i32 EduiScaledX(f32 x)`, whose retail copy is at 0x617fe0: 91.2 -> 95.8). Look
  for the helper's out-of-line copy first; a new helper with no retail copy fails `make check-objects`.
- Retail `movzx eax, word ptr [p]; movzx eax, ax; cmp eax, K` (two `movzx` in a row, then a 32-bit
  compare) where ours has `cmp ax, K`: the u16 value was the operand of a `switch`, which promotes it
  to int (micro test: `switch (type) { case 6: ... default: ... }` gives exactly this; an `if`, an
  `(i32)` cast, an i32/u32 local or an inlined helper parameter do not). The ANI players were
  `switch (type) { case ANI3_KEY_BYTE_BLEND: ... default: ... }` like the exact sibling
  `ANI_SimpleAni3PlayerV4Joint_Blend` (`EulerQuat` 86.8 -> 95.7, `Quat3`, `Quat3W` up).
- Retail `movzx eax, byte ptr [field]; sub eax, 1; je` where ours has `cmp byte ptr [field], 1`: a
  `switch` on the byte with a `case 1:` (micro test: an `if (x != 1)` gives the byte compare, a switch
  with one case and a default gives `movzx; sub; je`). `TerrainComputeScanBounds` switches on
  `TerI->scan_result` (ScanWallSplineTerrain, ScanTerrain).
- `fstp [slot]; fld [slot]; fst [vertex.z]` and the value kept on the x87 stack for the next products,
  where retail stores straight to the vertex and reads it back (`fstp [esi+0x18]` ... `fmul [esi+0x18]`):
  the products read the edge vectors through pointers. Written on the array (`vertices[1].z`) VC8
  forwards the stored value; through `const NUVEC4 *edge_b = &vertices[1];` it reloads it
  (`NewScanRot` A 16 -> 12, as in its sibling `TerrainPlatformEmbedded`).
- Retail falls from the first true `&&` pair of an `a || b` test into a short block that pops the x87
  stack and jumps to the body, and tests the second pair after it: the source had two `if`s with copied
  bodies, which VC8 tail-merged (`LevelComplete_Alt_Update` exact: two `if (previous < T && time >= T)`
  blocks, each ending in `return;`). Ternaries: retail `test ah, 0x44; jnp` with the division arm falling
  through is `length != 0.0f ...`; `== 0.0f ? 0.0f : ...` gives `jp` (`NewScanRot`,
  `TerrainPlatformEmbedded`). When retail loads the zero twice (`fldz; fld st(0)`) before the compare
  and the zero arm only pops the length (`fstp st(0)`, no second `fldz`), the source was `if (length !=
  0.0f) { inverse = 1.0f / length; } else { inverse = 0.0f; }`: the ternary reloads the zero in its else
  arm (`fstp st(0); fldz`). Same terrain normal blocks in `NewScanHandelFull`, `ScanTerrainPlatform`,
  `ScanTerrain`, `TerrainSkinPrepareGroup` (92.1 -> 96.4).
- Nested float tests whose failed arms all run the same release code: retail chains them into one copy,
  each failure entering after the pops of the deeper ones (`fstp st(0)` x2, then x1, then the code),
  where ours keeps two copies. The outer failure was written as the first arm with the test the other
  way round: `if (MAX(first, second) >= lifetime) { release } else { ... if (interval > K) ... else
  { release } }` (`DebrisProcessControlChunks` B1 -> C0).
- Retail storing the same float constant from two places in a loop body (`fld1` kept on the x87 stack
  across the loop, two `fst`s) where ours has one store after an `a && b` test: the source tested `!a`
  first with its own copy of the store, `if (!a) x = K; else if (b) x = f(); else x = K;`
  (`HothBattleE_Panel` 93.5 -> 98.4). The same for a float set from an `a && b ? 1.0 : 0.0` test:
  retail's `fldz` before the first test with an `fst` for its arm is `if (!a) x = 0.0f; else if (b)
  x = 1.0f; else x = 0.0f;` (`LightGameObject` exact).
- Retail `mov [esp+N], -1` or `or reg, -1` right before a search loop means the source set the
  sentinel there (`index = -1;` before each loop), not in the declaration: `i32 index = -1, insert = -1;`
  at the top gives -1 a register for the whole block (`DisplayListLinkDynamicMtls` 84.5 -> 94.3).
  Retail reloading a union field after a store to another field of the same struct means the union was
  written through a pointer local (`VARIPTR *buffer = &world->giz_buffer;`, micro-tested;
  `GizmoPushBlockInitAndReset`).
- Retail reloads a global at the end of each round of a loop where ours loads it once before the loop, or copies
  one global array into the next one word by word where ours calls `memcpy`: several globals that lie next to
  each other are one struct, and the function reads it through a pointer local
  (`NUDISPLAYLISTMANAGER *manager = &display_list_manager;`). With the direct name VC8 knows the members do not
  overlap (`NuDisplayListSwapBuffersEndFrame` exact, `DisplayListLinkDynamicMtls` gets retail's size).
- Retail `fstp dword [esp+N]; fld dword [esp+N]` on a call result right before the epilogue means the
  returned float is one variable assigned in both arms of an `if`/`else` and returned once after the
  join; an early `return length;` in the first arm keeps the result in st(0) (`BezierLineLength` exact).
- `add reg, -1` against `sub reg, 1` (micro-tested): a decrement of a field through a pointer
  (`s->n--`, `if (d->references > 1) d->references--;`, even when kept in a register) or of a stack
  parameter (`return x - 1;` with `x` a parameter) gives `add reg, -1`; `local - 1`, `--local`,
  `local -= 1`, `field - 1` into a local, a global decrement and an inlined helper all give `sub reg, 1`.
- Retail compares against `st(n)` (`fcomp st(5)`) through several loops where ours reads `[esp+N]`, and the
  six values lie apart in retail's frame: they are plain `f32` locals. A struct local reached through a
  pointer (`Bounds *const scan = &bounds;`) is address-taken and never goes onto the x87 stack
  (`NewScanHandelFull`, 65.2 -> 98.0 together with the next two).
- A tested flag laid out as `mov eax, [p]; and eax, 2; test eax, eax; je` in one arm and `test byte [p], 1;
  jne` in the other is a flag local set in both arms and tested once: `i32 visible = 1; if (p != NULL) { if
  (backed) visible = *p & 2; else if ((*p & 1) == 0) visible = 0; } if (visible) {...}`. A `?:` of the two
  masks in the condition gives `and; jmp; and; test`. With the flag form the guarded loop body moved behind
  the function's `ret`, as in retail (`NewScanHandelFull`, the same test as in `NewScan`).
- The six `local_*` values of two sibling loops that use the same six slots in retail, and an index and
  pointer that keep their slot from one loop to the next, are one function-scope variable each
  (`NewScanHandelFull`: frame 0x70 with retail's sharing for all but two values).
- A rolled count-down loop `sub r, 1; jne` behind `cmp first, end; jge; sub end, first` is a plain
  `for (i = first; i < end; ++i)` when the pointer set-up stands before the copy of the count
  (`NewScanHandelFull` wall loop). In `ScanTerrain` the plain `for` over the same points is unrolled x4 where
  the original is rolled, so its `do {} while (--count != 0)` stays; what decides it is not known.
- A rolled count-down that tests a 32-bit register (`sub r,1; test r,r; jg`) where ours tests 16 bits
  (`movzx`, `test dx,dx`) has no `i16` counter: the loop counts the batch `count` itself down, `if (count > 0)
  { do {...; ++shape; } while (--count > 0); }`; the same loop as a `for` unrolls x4 (`NewScanRot` last
  platform loop). A loop entry that tests the carried count (`movzx edx, word [eax]; test dx,dx`) is
  `count = entry->count; while (count > 0) {...; count = entry->count; }` (`NewScanRot` entry loops).
- A pointer stored through `[cursor-4]` after the increment, with the store sunk below the float stores,
  where ours stores through `[cursor]` early: the block has no pointer local for the scaled shape. Every
  access is `ScaleTerrain[count].field` and the last statement is `(cursor++)->shape = &ScaleTerrain[count];`
  (`NewScanRot` rotating-platform block; the global is then also re-read after each call as in retail).
- The order in which float locals are loaded onto the x87 stack before a loop follows their first
  reference in source order. `ScanTerrain` loads `max_x, max_z, min_x, min_z` because the general case,
  which assigns the maxima first, is written before `case 1` (`switch` with `default:` first; retail
  `movzx; sub eax,1; je`).
- A global stored only at the exit of a call-free loop, and not at all when the loop is skipped, is
  used directly in the loop (`if (WallSplCount < 64) {...; ++WallSplCount; }`): VC8 keeps it in a register
  there. A local copy written back after the loop stores on every path (`ScanTerrain` wall loop). Two
  `add r,1` instead of `add r,2` are two indexed stores `List[n]...; ++n;`, not a walking pointer.
- `fld a; fld st(1); fmulp st(2); fcompp` after the store of `a`: the compare has `a` on the left,
  `a < b * b`, so the product is evaluated after `a` is read (`ScanTerrain`, `NewScanRot` reach test).
- The base of the pointer VC8 walks through an unrolled loop follows how the elements are named: `a = &p[i]`,
  `b = &p[i + 1]` pointer locals base it on the last member read, `p[i].x` / `p[i + 1].x` written directly
  base it on `p[i]` (`ScanWallSplineTerrain`, 98.85 -> 99.90).
- A pointer local that is dereferenced at offset 0 (`edge_b->x`) sorts by its own symbol number, which
  follows its first reference, while every other member sorts as an address temporary. Retail loading
  `b.x` first in every product of several cross products means one pair of function-scope pointers,
  assigned `edge_b` first (`TerrainPlatformEmbedded`, 97.7 -> 99.4). Block-local pointers get a new
  number per block, so only some products agree.
- All normalisations of a function sharing one retail slot, with the factor reloaded after the first
  member (`fld [x]; fld [inverse]`), are one function-scope `length` and `inverse`, not block locals
  (`TerrainPlatformEmbedded`). Two 12-byte temporaries used alternately in retail are two vectors.
- A block repeated at the end of every arm of a loop body, where retail has one copy that the skip
  paths also jump into, was written once after the arms (`if (shape_count != 0) { ... }` before
  `handle = ...` in `ScanTerrainHandel`). Three written copies merge to the same code only later, and
  their extra references give the counter a register that retail leaves in memory.
- A float constant that retail loads at the top of every loop iteration although only one arm uses it
  is a literal (`* 0.5`); a named `extern const` is loaded where it is used (`ScanTerrainHandel`).
- A pointer that retail keeps in a slot and never updates, with the walk done in a register and the
  skip computed from the base (`lea ebx, [edi + ecx*4 + 4]`), wants the skip written from the base
  (`shapes = (T *)handle + handle[0] + 1`), not `shapes += n` (`ScanTerrainHandel`).
- A second loop that walks retail's parameter register in place (`add edi, 4`) uses the parameter
  itself with a cast per access; a typed copy takes another register (`ScanTerrainHandel` wall loop).
  The same for a stream header and the records behind it: one record pointer, the header read through
  a cast, gives `movsx count; add edi, 0x14` where a header pointer plus a record pointer gives `lea`
  and a copy back (`ScanTerrainPlatform`).
- A pointer to an element that retail spills as a temporary (`mov [esp+N], eax` once, one later read)
  was not a local: the element is indexed again by a kept index (`platforms[scene_index].flags`), and
  a pointer local takes the scratch register the hoisted global wants (`ScanTerrainHandel`).
- A search loop whose hit path uses the walking pointer at several offsets (`[ebx+0xc0]`, `[ebx+0xc4]`,
  `ebx+0x40`) and later reloads the array through its owner has a pointer local set in the loop, the
  work on the hit inside the loop, and a found flag tested after it; what follows the loop indexes the
  array again. A zeroed stack slot between global resets is a local initialised there
  (`TerrainInitEx`: 83.2 to 94.2 with these and pointer walks in its group loops).
- `char text[N] = "";` stores an immediate 0 when a function is the first user of `""` in the unit, and loads
  the byte from the literal (`mov cl, [""]`) when the first user is a data initialiser
  (`char *apiGameSubTitle = "";`). A load in retail therefore proves that a table naming `""` stood above in
  the same source file and that no header before it had an inline function returning `""`: the key name
  tables belong to PCInput.cpp (`PC_INPUT_RUNTIME::ButtonName`), and `EdTool::GetName` and
  `BaseEditor::GetName` are defined in edlevelall.cpp (`TextButtonString`).
- `cmp [mem], 0; mov [p], K; je`, where our store comes first: the tested value was read into a local
  before the store (`callback = TextInputNameCallback; *destination = 0; if (callback != NULL)` in
  `PC_INPUT_RUNTIME::ButtonName`). One value kept both in a register and in a slot, and stored to the slot
  again in only one arm, was assigned the same expression again in that arm.
- A field compared in memory and loaded again for the next use (`cmp [esi+0x100], ebx; je; mov edx,
  [esi+0x100]`), where ours loads it once, was reached through an inline getter written at each use
  (`filter->GetMaterial()->shader.normal_map_tid` in `NuShaderObjectKeyGenerate3`). An inlined predicate
  that ends in `mov eax, 1 / xor eax, eax` and is then compared as a byte returns `u8` through `? 1 : 0`; a
  plain `u8` return of the condition gives `mov al, 1`.

## Unexplained

Shapes where no natural source change was found, or only an unnatural one. Entries marked *closed* or
*explained* keep their number for citations.

- U1 base/index order with the same registers. Explained by [Base and index order in an address (U1)](registers.md#base-and-index-order-in-an-address-u1);
  `Customiser_FindPieceByName` still open.
- U2 a copy-propagated equal value stored from another register (`ResetStreaks`).
- U3 register choice with identical instruction shape. Explained by the allocator rules ([Variables: priority, then a fixed register order](registers.md#variables-priority-then-a-fixed-register-order) and [Temporaries: the rotation EAX, ECX, EDX](registers.md#temporaries-the-rotation-eax-ecx-edx)) for the functions tried since; still open: `TextureAnimationCrossReferencePrivate`,
  `NuTexAnimEnvCreate`, `antinodeEditor_UpdateAntiNodesOnPlatforms`, `NuPadRecordSave`,
  `IconScenes_Dump`. Declaration order, block scope, dead initialisers, loop form, signedness and no-op
  casts have no effect; parameter copies and statement order do.
- U4 a store sunk past a load that may alias (`MaulF_Init`).
- U5 register parameters of a static callee: explained by [Variables: priority, then a fixed register order](registers.md#variables-priority-then-a-fixed-register-order), and I55;
  `GetBladeJoints` open.
- U6 the register of an outgoing argument: closed (`GoingForwardsAlongNarrowSock`, I41).
- U7 stack-slot assignment and packing into a dead parameter slot: explained by [Stack slots and frame size](stack-frames.md); open: `SplinePointAngles`, `NuRndrLine2di`, `FindIncomingBolt`, `AiEditorRespawnMinCount`.
- U8 an immediate replaced by a register known to hold it: explained as a lifetime or use-count
  difference ([Constants in registers (U8)](registers.md#constants-in-registers-u8)); open: `GizForces_ClearProgress`, `DrawShopPrompts`,
  `LoadAnimFromPAK`, `Ledges_StoreProgress`, `RecomputeHighGameObject`, `CutScenes_BGLoadManager`.
- U9 operand order of a commutative `fadd`/`fmul`: explained ([x87 code](x87.md)); open:
  `EduiExpanderOverButton`, `MiniTrooperMove`, `Attracto_MoveCode`.
- U10 argument evaluation order (`GizObstacle_PlayForwards`).
- U11 scheduling of a global store (`InitStillRender`).
- U12 a call to an empty function kept although the caller relies on `EAX` surviving it: solved, the
  variadic report function of the caller's own unit ([Registers that survive a call, and the empty hooks](calls-and-hooks.md)).
- U13 hoisting of a return constant or epilogue sharing (`Action_ReleaseLocator`,
  `Action_SetInvulnerable`).
- U14 jump threading of a `break` into the post-loop test: retail re-tests `distance <= 0` after the
  loop where ours jumps to `return 0` (`PortalPointInRoom`; `GizPush_GetOutput` is similar).
- U15 placement of a tail-merged return block shared by two cases
  (`TextureAnimationReadComparisonPrivate`, `BoltType_FindIDByCreature`).
- U16 which dead x87 value is popped with `fstp st(0)` and which with `fstp st(1)`: explained by the pop
  order ([x87 code](x87.md)); `LevelComplete_LSW_Update` open.
- U17 a loop over a known-range `u32` compiled with `jl` in ours and `jb` in retail; signedness of
  counter and bound did not move it (`SfxBuildCRCTable`).
- U18 the last `if (c) return 1; return 0;` pair if-converted in ours: explained ([Returns, guards and loops](control-flow.md)); open: `CanWearHatsInFreePlay` (needs one merged mask test that still branches),
  `PcInputSetDeadzone`, `Grapple_GetOutput`.
- U19 the `else` block of a float `||` test placed first: closed for the memory card menus by I46;
  `MenuUpdateExtras` not tried.
- U20 exact only with a change found by `tools/matching/permute2.py`. A parameter copied into a local
  (`Customiser_FindPieceByName`, `NuRndrLine2di`, `EduiExpanderOverButton`, `StatusPacketReset`,
  `DisplayListCreateSkinTransformPS`, `GetBladeJoints`), a cast repeated at each use (`DestroyRippleMtls`)
  and a temporary for one operand of an x87 pair are allowed source ([source rules](../source-rules.md));
  give the local a real name and keep the smallest form. Open: a duplicated store (`PushSeekComplete`),
  and `GizMiniCut_Load` and `LineToPlaneIntersecion`, which need a dozen temporaries.
- U21 a range test `x >= 0 && x < N` on a small signed value folded into one unsigned compare in ours,
  two signed tests in retail; `> -1`, `<= N-1`, the type and the test order did not change it
  (`TrafficAnimSys_Configure`, `PartImpact_ThermalDetonator`).
- U22 a parameter loaded into a register and never used (`mov eax, [esp + 0xc]` / `fldz` / `ret` in
  `Condition_NumForceObjects`). Two tests of the parameter whose arms all return the same value leave
  exactly that (`if (packet == NULL || packet->owner == NULL) return 0.0f; return 0.0f;`), so the
  original probably had a guard in front of code that the PC build compiled out; the body is not known.
- U23 `~FtpFileArray` destroys no elements in retail although `FtpFile` has a destructor there (0x6176d0
  releases the message at +0x9c, 0x617700 is its scalar deleting destructor, left by the explicit
  destructor call in `Close`), and `~NetFtpManager`
  destroys nothing after calling it. With `FtpFile items[32]` VC8 adds a second, backward loop over the
  element destructors. How the original held the 32 transfers is not known.
- U24 `DrawMessageBox` ends in `jmp NuRndrEndScene` in retail, so its `colours[4]` was out of scope at that
  call ([tail calls](calls-and-hooks.md#a-tail-call-jmp-callee-against-call-callee--ret)). An inlined static
  helper with its own array is exact but leaves an out-of-line copy that retail lacks; a unit macro with
  its own `do { } while (0)` block is exact and leaves nothing, so that is the source form now.
