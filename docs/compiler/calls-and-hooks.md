# Registers that survive a call, and the empty hooks

A caller normally loses `EAX`, `ECX` and `EDX` at a call. When the callee is defined in the **same
translation unit** (before or after the caller, `static` or not), VC8 knows which registers the callee
leaves alone and keeps values in them across the call.

```c
__declspec(noinline) void note(void) { Counter = 1; }   /* touches no register */

int f(void *owner, int value, void *items) {
    if (Owner != 0) note();        /* xor ecx, ecx / cmp Owner, ecx / je / call note  */
    Owner = owner; A = value;
    B = 0; C = 0;                  /* mov B, ecx / mov C, ecx   <- ECX still zero     */
    return 1;
}
```

- A scratch register read after a call without being written again proves that the callee's body was
  in the caller's unit; a value retail moves to `ESI` or reloads where we keep it in `ECX` says the
  callee was elsewhere. This is unit-membership evidence independent of addresses (I33, I67).
- Exception: VC8 does not use the register summary of an `inline` function (a COMDAT the linker may
  replace). Retail saving a value in `ESI`/`EDI` across a same-unit callee that leaves scratch
  registers alone means the callee was `inline` (`PC_SHADER_MATERIAL_FILTER::HasLayer` with
  `inline bool ...::UnfilteredHasLayer`).

## The empty hooks

Retail calls many one-byte functions (`ret`) and keeps registers live across those calls, so the bodies
were visible, yet the calls stay. VC8 deletes a call to any visible function with no side effect in its
intermediate code, whatever its linkage or inline marks, and a naked `ret` stub loses `EAX`. What
reproduces retail is a function that (1) cannot be inlined at the call and (2) has one side effect that
exists in the intermediate code and vanishes later: a store through a pointer to its own local.

```c
void PCGraphicsError(const char *format, ...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}
```

The body compiles to `ret`, the calls stay, and callers know that `EAX`, `ECX` and `EDX` survive. They
still reload memory and address-taken locals, so a value retail holds in a register behind such a call
was a local in the original. It reads as what is left of a report function whose print was
compiled out; the exact original statement is not known, and this stand-in was accepted by the project
owner. A hook behind which retail also keeps memory values has another form
([A hook that keeps memory: the structure result](#a-hook-that-keeps-memory-the-structure-result)).

- **C++ units**: define the variadic hook before its callers.
- **C units**: declare without a prototype in the header (`void NuAllocBadPointer();`) and define it
  variadic in the callers' unit. Calls with any number of arguments stay. A K&R definition with `n`
  parameters fails: a call with exactly `n` arguments is inlined and deleted. Look at the pushes before
  each hook call: unprototyped hooks take arguments (`NuAllocBadPointer(size, file, line)`).
- **Predictive rule**: a one-byte function called from one unit only, at or directly before that
  unit's address range, is that unit's own report function. Putting such hooks in separate
  `*_diagnostic` files costs the callers their register knowledge. Names that fold to one address are
  one function (five names at 0x5f7490 are `PCGraphicsError`). Not every one-byte function is local:
  0x4ef7b0 (`NuFileRetry`) is external. A hook whose calls keep registers in two of our files is
  evidence that the two files were one unit (the cutscene pair at 0x4fff00).
- `bgProcDataOversize` (0x4fe640) and `FileDirectoryError` (0x4fe650) follow the rule: they sit inside the
  range of `nucore_pc_includes.cpp`, and `bgPostRequest` keeps `data_size` in `EAX` behind the call, so
  they are that unit's hooks, defined before their callers.
- Changing a hook's declaration in a shared header can flip fragile functions ([Symbol ids and fragile functions](symbol-ids.md)), so a hook
  move that needs a header change is checked with a full match.
- **An empty variadic hook keeps its calls when one call passes arguments.** `void PCGraphicsError(...) { }` in
  `nu3d_pc_includes.cpp` keeps all its call instructions, because `NuTexLoadBmp` calls it with two
  arguments. With that call written without arguments only the calls behind the second argument call
  (`DisplayListUpdateSpecialTransformPS`, later in the file) stay; with neither, all but one are deleted. A hook that no call gives
  an argument (`NuPtlDmaSlotsExhausted`) loses every call with an empty body and keeps the stand-in.
- **Symptom of the stand-in where the empty body is right: a store and a pop swapped before the hook call.**
  The stand-in's store makes every hook call depend on the memory stores before it in the instruction
  scheduler's graph (`DagChkMemrefDefs`); the empty body does not. `fun_00602d90` copies seven words
  (`rep movsd`), stores one field and calls the hook: with the stand-in the copy is on the critical path
  (copy, store, call) and is issued before the pending `add esp, 18h`; with the empty body the store no
  longer precedes the call, the copy and the pop tie and the pop comes first, as in retail. No other function
  of the unit changed, and emptying the other units' hooks moved none of the open functions.

## A hook that keeps memory: the structure result

In some callers retail keeps a value read from **memory** in a register behind a hook call, where the
stand-in above makes us reload it:

| Caller | Value kept behind `NuFileError` (0x4ef790) |
| --- | --- |
| `NuFileAddDevice` | the global `numdevices`, in `EBX` |
| `NuTimeWait`, `NuErrorSleep`, `NuFrameEnd` | `now.high` in `EAX`; `now` went by address to `NuTimeGetTicksPS` |
| `NuErrorSleep` | `nuapi.frame_begin_count`, in `EAX` |

So retail's compiler knew that the hook writes no memory at all, and still kept the call. `numdevices`
cannot be explained from the caller's side: making it `static` (never address-taken, so no pointer store
can reach it) makes `NuFileAddDevice` exact but breaks `NuFileRefreshDevices`, where retail reloads
`numdevices` after `*result = devices`. The variable can be aliased; the hook was known to be clean.

The source form that does this, in a **C** unit: the hook returns a small structure by value, has no
`return` statement, and its callers drop the result.

```c
typedef struct nureport_s {
    i32 code;
} NUREPORT;

NUREPORT NuFileError();                                            /* header: no prototype */

NUREPORT NuFileError(const char *format, i32 value0, i32 value1) { /* the callers' unit */
}

if (now.high < 0) {
    NuFileError();          /* call NuFileError; EAX, ECX, EDX and every memory value survive */
}
```

The hook compiles to a lone `ret`. Its summary is clean (`TupQueryCallSideEffect` answers "no side effect"
for it, and no kill list is filled), so the caller keeps registers, globals and address-taken locals behind
the call. The call still stays: a call whose structure result is dropped is not deleted by c2 (most likely
because the C front end makes it the source of a structure temporary; this part is inferred, not traced).
With it `NuFileAddDevice`, `NuTimeWait` and `NuRDPFGetToken` are exact, and `NuErrorSleep` and `NuFrameEnd`
are left with register choices only.

Measured limits of the form (probes in C and C++, `/O2`):

- The structure or union must come back in registers: 1, 4 or 8 bytes. A 3-byte result or one larger than
  8 bytes goes through a hidden pointer and the call is deleted again.
- The result must be dropped. `r = Hook();` into a named local that is never read is deleted with the call.
- No `return` statement (warning C4716 in C). `struct S s; return s;` leaves
  `push ecx / mov eax, [esp] / pop ecx / ret` in the hook.
- The call must not be inlinable, as before: a variadic definition, or a call through the unprototyped
  declaration whose argument count differs from the definition. A matching count is inlined and deleted.
- C only. With the C++ front end the same hook is a lone `ret` (with one `return` on a dead path; without
  any it is error C4716) and its calls are deleted.
- Scalar results do not do it: `int`, pointer, `__int64`, `float` and `double` results are deleted with
  their dead uses.

It is not the form of every hook. `PCCharacterModelDiagnosticNoOp` and `PCCharacterSystemExistingNoOp` in
`apiobject.c` get worse with it (`APILoadCharacterModels` 98.0% to 96.3%): retail reloads memory behind
those, so they keep the stand-in. For `NuAllocBadPointer` and `NuAllocReport` no caller tells the two forms
apart. A helper that calls a structure-result hook is not inlined either (`AIScriptBufferAlloc`),
so 0x512850 stays empty. Use the form only where a caller shows a memory value kept behind the call.

What VC8 knows about a same-unit callee, measured with about 190 probe bodies (C and C++, `/O2`, a
variadic hook so that it cannot be inlined; the caller reads a global and an address-taken local before
the call and uses them after it):

1. The call is deleted when the callee has no side effect. This is decided from a summary, not by
   inlining (`/Ob0` and `/Ob1` delete the same calls), and linkage, `static`, `__inline`,
   `__declspec(noinline)`, K&R or unprototyped declarations, argument-count mismatches, calls through a
   cast or through a returned or constant function pointer, and definition order change nothing.
2. Stores to the callee's own locals and parameters are not side effects, even when they leave code
   (`char text[256]; strcpy(text, "x");` compiles to nine instructions and its calls are deleted).
3. The call is kept, and the caller reloads all aliasable memory, when the callee's intermediate code
   holds a store through a pointer variable or a call to an unknown function, **even in dead code**
   (`if (0) ext(1);`, `if (0) *p = 0;`, a store through a pointer to its own local). Calls to same-unit
   functions with a clean summary, intrinsics (`strlen`, `memset`, `sin`, `__debugbreak`) and compiler
   helpers do not count.
4. A direct store to a global or static keeps the call and kills only that variable: the caller keeps
   everything else in registers, exactly as retail does. But this summary follows the final code: every
   form whose store is removed (`x = x`, `if (0) x = 1`, a store under a `static const` zero, bitfield and
   64-bit identities, an empty C++ class assignment) is deleted with its calls.
5. A not-address-taken `static` survives every kept call, whatever the callee does.
6. `__declspec(noalias)` changes nothing in this compiler, extern or same-unit. `__declspec(noreturn)`
   keeps the call to an empty function but drops the code behind it. A `__declspec(naked)` `ret` stub
   is an unknown callee. `/Oa` and `/Ow` are not accepted; `/Ox`, `/O1`, `/Oy-`, `/fp:fast` change
   nothing.

No body gives "call kept, nothing killed, lone `ret`": in every probe the two properties that keep a call
(3) also kill memory, and the one that does not kill (4) leaves its store in the hook. The retail form is
therefore not a property of the body; it is the hook's result type (see above). The hooks are what is left of
the Nu2 report functions (`NuErrorFunction`, `NuWarningFunction`, `NuDebugMsgFunction` behind
`NuErrorProlog(__FILE__, __LINE__)(format, ...)` in the Android build); retail calls pass the values
without the format string or no argument at all, so the release macro was not the plain prolog form
either.

Do not make a global `static` to get a caller exact without a second witness: (5) is a real rule, but a
function that reloads the variable after a pointer store disproves it.

### Where the two decisions are made (read from c2.dll, traced)

Deleting the call and killing memory behind it are two separate questions inside VC8, answered from
different data. This is why a kept call that kills nothing is possible at all.

- **Delete the call?** `GoptCanonicalize` asks `SduRemoveNoEffect` -> `TupQueryCallSideEffect` ->
  `TupQueryCallSsrSideEffect` in the caller's first optimizer pass. A direct call to a function defined in the
  unit is free of side effects when the callee's summary flag (function info `+0xb3` bit 0, set by
  `ItfSummarizeFuncInterf` before and `ItfFuncInterf2` after the callee's own optimization) says that it
  kills nothing. The answer is forced to "has a side effect" by: an attribute bit `0x20000` in the callee's
  key word (symbol `+0x50`, read from the front end's intermediate file by `keyread`); two flags on the
  call itself (`+0x3f` bits 0 and 2: a memory-block argument, and a wrapped call form); a caller compiled with
  floating-point exception semantics and a callee that has float code; a caller with `__try` and a
  callee whose second summary list is not empty (not decoded further).
- **Kill memory behind the call?** The caller uses the callee's kill lists (function info `+0x70` flags and
  the lists at `+0x3c`, `+0x40`, `+0x50`), whatever the first question answered.

Setting the key bit `0x20000` on an empty variadic hook under the debugger also gives the retail code, but no
native source can set it: it is a `/clr` attribute. Each front end builds the key word in one place and
adds bits `0x10000` and `0x20000` only under the internal option `-Gil` (MSIL generation):

- `c1.dll` (C): key builder at 0x10a39a76 to 0x10a39b6b, written by 0x10a1c440. Bit `0x10000` is set only
  when the option byte 0x10a8b323 (`-Gil`, option table entry at 0x10a7a5cc) is on; bit `0x20000` is never
  set. The `or dword [0x10a8af8c], 0x20000` near 0x10a302cd is a scanner state flag, not this word.
- `c1xx.dll` (C++): key builder around 0x10569c20; at 0x10569d05 it tests the option byte 0x10709649
  (`-Gil`, table entry at 0x106ce10c) and only then runs 0x10621ff1, which sets `0x10000` (native function)
  and `0x20000` (a managed-entry property).

Other key bits: `0x40` may be inlined automatically (cleared for variadic functions and by
`auto_inline(off)`), `0x80` `inline`, `0x2000` `__forceinline`, `0x200`/`0x400` C++ `try` and unwinding, `0x800`
COMDAT, `0x1000` call-graph record follows, `0x40000` aligned locals, `0x200000` `strict_gs_check`.

The other ways c2 keeps a call to a clean same-unit function, read from `TupQueryCallSideEffect` and
`TupQueryCallSsrSideEffect`; none of them is the retail form:

- A structure passed by value (`RdrCallHasMbArg`, call flag `+0x3f` bit 0). Retail hook calls without
  arguments rule it out. Bit 2 of that flag is set for managed signatures only.
- A caller with `__try`, or with C++ exception states under `/EHa`, and a hook whose first summary says it
  reads memory (`x = va_arg(ap, int);`, `c = *format;`). The hook is a lone `ret`, the call stays and nothing
  is reloaded, but only inside such callers; the retail callers have no exception frame.
- A caller with floating-point exception semantics (`/fp:except`) and a callee with float code.
- The partial-inlining mark (`PtInlInitialTest`, summary bit `0x400`): only in the whole-program pass of `/GL`.

How the summary is built: `ItfSummarizeFuncInterf` runs on the unoptimized function and sets "no side effect"
(info `+0xb3` bit 0) and "no unknown kill" (`+0x70` bit 0); `ItfFuncInterf2` runs after optimization, starts
from those two bits and can only make them worse, which is why dead code still counts. A store through any
pointer and a call to an unknown function clear both; a direct global store clears neither there and is
listed after optimization.

Two other forms were measured and ruled out:

- `__declspec(noreturn)` on the hook keeps the call and reloads nothing, because the path behind the call is
  dead. It is not the retail form: retail has the `add esp, N` behind hook calls with arguments and live code
  directly behind unconditional hook calls (`NuRDPIPrimary`, `NuRDPFPrimary`), and VC8 turns a `noreturn`
  call in a `void` function into `jmp hook` and merges the calls of one function into one
  (`NuTimeWait` drops to 97.3% with it). A matching argument count is still inlined and deleted.
- A hook that returns `int` without a `return` statement and whose result is stored (`flag = Hook("x");`)
  also gives a lone `ret`, a kept call and no reload, but the store of the result stays. Every use that
  dies later (`r = Hook(); r = 0;`, `Hook() * 0`, `if (Hook() && 0)`, a `switch` with only `default`, a store
  to an unused or address-taken local) is deleted together with the call.


The stand-in body has two more costs. A caller whose last action is the hook call ends in `call hook; ret` with
it, where retail has `jmp hook` (retail `xConditionMacro` ends in `jmp 0x512850`, `NuHGobjEvalAnimBlend2Root_3`
likewise). And a small helper that calls the hook is no longer inlined into its callers
(`AIScriptBufferAlloc` into xConditions, xActions, xConditionMacro, xActionMacro and
ConditionsParseFinalise). So for a hook that retail tail-calls or that sits in an inlined helper, the stand-in is
not what retail had; those hooks (0x512850, 0x5c12e0) stay empty until the real form is known.

### A callee that inlines a helper kills the caller's memory

Stores through a parameter do not kill the caller's memory: `PickupSetRotationX(&matrix, angle)` writes
only through `matrix`, and the caller keeps `pickup->rotation` in a register across the call. A call to a
same-unit function with pointer stores does (point 3 above), and the summary is taken before inlining:
when the callee copies its identity rows through the unit's static `VuVecCopy(&matrix->rows[0],
&ANI3_EVAL_IDENTITY_MATRIX.rows[0])`, the helper is inlined and the callee's code is the same instruction
for instruction, but every caller now reloads aliasable memory behind the call. So retail reloading a
member right behind a static same-unit call whose code only writes through its parameter = the callee
called a small same-unit helper (often the unit's out-of-line `XxxVuVecCopy`, which retail keeps and our
tree lists as not implemented): write the call (`GizmoPickups_DrawList` exact; sibling form in
`creature.cpp` `GameDrawMtxSetYRotation`). The same helper made the out-of-line copies in gizspinner,
bolts and simpletons exact.

## Argument pops: when two `add esp, N` become one

Each cdecl call is lowered with its own `add esp, N`. One late pass, `LoFinalStackOpt` (read from c2.dll and
traced; first step of `LoFinalLower`), walks the finished instruction list once and joins a pop with the next
one: the earlier `add` is deleted and its bytes are added to the later one. Afterwards the scheduler may let
the joined `add` sink a few instructions, down to the next instruction that needs `ESP` or the flags.

The pass holds one pending pop and gives it up (the pop stays where it is) at:

- **every label and every branch** (`jcc` and `jmp` traced; a third instruction kind tested with them is probably
  the jump table of a `switch`): pops are never joined across a block boundary;
- a call for which some arguments were pushed *before* the pending pop: `f(a, g(b))` keeps `add esp, 4`
  behind `g` when `a` is already on the stack (the bytes pushed since the pending pop must equal what the
  call's own `add esp` pops);
- an instruction that changes `ESP` and is neither a `push` nor an `add`/`sub esp`: the callee-saved pushes
  and pops of a shrink-wrapped prologue or epilogue;
- an explicit `[esp]` operand that is not a frame reference: the `fstp dword ptr [esp]` of a float argument.
  The `sub esp, 4` that makes room for that argument is joined with the pending pop first, which is why a
  float argument behind another call shows as `add esp, 8 / fstp [esp]` (12 bytes popped, 4 taken again).
  References to locals and parameters do not stop the pass; their offsets are fixed up later;
- a joined total of 0x40 bytes or more: the pop is emitted and counting starts again;
- one pseudo instruction that the reader creates for `__asm` blocks (read from the code, not measured).

There is no source-level switch in this, and no dependence on the callee, its prototype or its result
type (measured: `int`, `bool`, `char`, `short`, `float`, `double`, `__int64`, structure results, `bool`,
`char`, `short`, structure and variadic arguments all join the same way). `/Zi` and `/Z7` change nothing.

### Separate pops in one straight-line run: a branch that left no code

So when retail pops two calls separately and nothing visible lies between them, there **was** a label or a
branch between them when `LoFinalStackOpt` ran, and it disappeared afterwards. The passes that still run
after it are the removal of dead code behind branches, the late optimizer (`LateGlobalOptimize`: dead
stores, dead compares) and the merging of identical tails. The form that leaves exactly this trace is an
`if`/`else` whose two arms compile to the same instructions:

```c
reserved = NuTexReserve(NuTexGetReqSize(debris_rt, 0));
if (flicker != 0) {
    NuRndrBeginSceneEx(1, 2, 1);      /* call NuTexReserve / add esp, 0Ch          */
} else {                              /* push 1 / push 2 / push 1 / call ...Ex     */
    NuRndrBeginSceneEx(1, 2, 1);      /* add esp, 0Ch       <- not joined to 18h   */
}
```

At `LoFinalStackOpt` both arms still exist (`cmp / jcc / push push push call add / jmp / label / push push
push call add / label`, traced), so the pending pop of the statement before ends at the `jcc` and the arm's own
pop ends at the label. Then the arms are merged, the jump to the next instruction is deleted and the compare,
now dead, goes with it: no instruction of the test survives. `DebrisDrawGlassEx(i32 flicker)` is this
(exact with it); its twin `DebrisDrawGlass(void)` has the same calls and one joined `add esp, 18h`, and
`flicker` has no other use.

- The test must be free of side effects and its operands must not need a register of their own that survives:
  a parameter or member compared in memory vanishes completely.
- The duplicated statement still counts twice for register priorities and for the base of a strength-reduced
  pointer, because those are counted before the arms are merged ([Registers](registers.md),
  [Stack slots and frame size](stack-frames.md)). A wrong test therefore shows as register or base changes,
  which narrows the choice.
- Things that do **not** leave the trace (all joined, measured): an empty `if`, an `if` around a call that is
  deleted (empty hook, inline function with an early return), `do { } while (0)`, a one-trip `for`, an unused
  label, `goto next; next:`, a `switch` with only `default`, a dead ternary, a block scope with declarations,
  a dead store to a local, array or `static`.
- `Ledges_Draw` (exact with `if ((ledge->flags & 1) != 0)` around two equal `NuSpecialDrawAt` calls): the
  siblings in `build/reference` still have both arms and name the field that is tested. The same test on
  `state_flags` moved the base of the ledge pointer.
- **Separate pops and an unused 4-byte slot (`push ecx`) that nothing reads or writes.** An `i32` local is set under
  an `if` behind each call and tested once at the end of the function (`if (command == 0) { return; }`, nothing
  behind it). The test and the return below it are the two equal arms. The local is not worth a saved register,
  so it gets a stack slot; the late optimizer then deletes the test, the stores and the compares, and the slot and
  the separate pops stay (`MenuUpdateButtonHistory`, exact). Without the test at the end the front end removes the
  local, and the slot with it. A local passed to a deleted variadic hook by address keeps its stores.
  The slot is never shared with a parameter's home: in `FmvFrame` the same form splits the pops but adds
  `push ecx`, which the original lacks, so its test is not on such a local. A local that is only tested around a
  deleted hook call leaves neither trace.
- `__assume(expression)` leaves no instruction and does not split pops (`FmvFrame`), but its operands are
  evaluated as a test that is removed late: a value read again behind it is loaded before the first `push` of a
  call, like a conditional argument (`ShaderManagerHLSL::CreateShader`, not exact with it).
- Open case with the same trace, where the test is not known: `FmvFrame` (between `FmvDecode` and `FmvDraw`; any
  side-effect-free test around `FmvDraw(movie)` gives the retail bytes).

The reverse also holds: pops joined in retail and separate in ours mean our source has a join there that the
original did not have (a statement we wrote in two branches, a `goto` target).

## A by-value argument built late: the parameter was a pointer

`Particles_Load` passed `InitGameDebris(&world->giz_buffer, end, ...)` with a `VARIPTR end` whose only
member was set to `&world->buffer_end`. Retail loaded the other arguments first and computed
`lea reg, [esi + 0x108]` among the pushes; ours computed it in the statement before and pushed the plain
parameters later. The callee never reads `end`, and the other caller (`LoadPerm1`) also wrapped the address
of a `VARIPTR` (`permbuffer_end`). The parameter was `VARIPTR *`: passing `&world->buffer_end` directly
gives the retail order. A by-value union argument holding the address of a variable of its own type is a
sign of the same wrong prototype.

## A tail call: `jmp callee` against `call callee / ret`

VC8 turns a final call of a `void` function into `jmp callee` (after the epilogue) unless a local whose
address was taken is still in scope at that call: the callee might read the caller's frame through it.
Only the source scope counts. A `u32 colours[4]` declared at function scope and passed to earlier calls
keeps the last call a `call` with `ret`; the same array declared in an `if` arm or loop body that ends before
the call, or inside a helper that is inlined, gives `jmp` (micro-tested; `DrawStillScreen` is exact with the
array in its `if` arm). An early `return` does not matter.

- Retail `call` where ours ends in `jmp`: an address-taken local (a matrix, a vector) that we declared in a
  loop or arm was declared at function scope (`Levers_Draw`, `DebrisDraw`: moving the matrices up removes
  the tail call and lowers the diff).
- A small wrapper that calls and returns with no frame at all, although its last statement passes the
  arguments on: a variadic wrapper that reads the last one with `va_arg` does this (`NuMtxMulnVU0`). The
  original declaration is not known, nothing calls it; an address-taken local that leaves no code is the
  other possible cause.
- Retail `jmp` where ours calls: the array lived in a narrower scope. `DrawMessageBox` (four
  `NuRndrGradRectUV2di` calls, then `NuRndrEndScene`) is exact with each edge drawn through a unit macro
  `DRAW_MESSAGE_EDGE` whose `do { u32 colours[4]; ... } while (0)` body gives each array its own scope; a
  static helper is also exact but leaves an out-of-line copy that retail lacks.
