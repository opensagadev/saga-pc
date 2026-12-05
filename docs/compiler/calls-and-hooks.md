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
owner.

- **C++ units**: define the variadic hook before its callers.
- **C units**: declare without a prototype in the header (`void NuFileError();`) and define it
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

## Open: retail also keeps memory behind a hook

In some callers retail keeps a value read from **memory** in a register behind a hook call, where the
stand-in makes us reload it:

| Caller | Value kept behind `NuFileError` (0x4ef790) |
| --- | --- |
| `NuFileAddDevice` | the global `numdevices`, in `EBX` |
| `NuTimeWait`, `NuErrorSleep`, `NuFrameEnd` | `now.high` in `EAX`; `now` went by address to `NuTimeGetTicksPS` |
| `NuErrorSleep` | `nuapi.frame_begin_count`, in `EAX` |

So retail's compiler knew that the hook writes no memory at all, and still kept the call. `numdevices`
cannot be explained from the caller's side: making it `static` (never address-taken, so no pointer store
can reach it) makes `NuFileAddDevice` exact but breaks `NuFileRefreshDevices`, where retail reloads
`numdevices` after `*result = devices`. The variable can be aliased; the hook was known to be clean.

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
therefore not a property of the body; it is an attribute of the function (see the next section). The hooks are what is left of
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

Setting the key bit `0x20000` on an empty variadic hook under the debugger gives the retail code exactly:
the call stays, the hook is a lone `ret`, and the caller keeps the global, the address-taken local and
`EAX`/`ECX`/`EDX` behind the call. So the retail hook was an ordinary empty function of the callers' unit
that carried this front-end attribute. `ItfFuncInterf2` marks a function that calls such a hook as unknown
for its own callers.

Which source construct sets the bit is **not known**. It is not set by (keys dumped per function): calling
conventions, `static`, `__inline`, `__forceinline`, `__declspec` `noinline`, `noreturn`, `naked`, `noalias`,
`restrict`, `dllexport`, `dllimport`, `deprecated`, K&R and unprototyped definitions, implicit `int`,
`<varargs.h>` and `<stdarg.h>` bodies, `__asm` (empty or not), `_alloca`, `setjmp`, `__try`, volatile locals,
parameters and globals, statics, `__noop`, `__assume`, `__debugbreak`, `_ReturnAddress`, `__m64`/`__m128`
parameters, the pragmas `optimize` (`g`, `s`, `y`, `a`, `w`, `p`), `auto_inline`, `inline_depth`, `inline_recursion`,
`check_stack`, `runtime_checks`, `strict_gs_check`, `code_seg`, `alloc_text`, `data_seg`, `pack`,
`fenv_access`, `float_control`, `fp_contract`, `function`, `intrinsic`, or in C++ exception
specifications, `try`, `throw`, members, constructors, virtual functions, templates, `operator new` and
`operator delete`. Neighbouring key bits are known: `0x40` may be inlined automatically (cleared for variadic
functions and by `auto_inline(off)`), `0x80` `inline`, `0x2000` `__forceinline`, `0x200`/`0x400` C++ `try` and
unwinding, `0x800` COMDAT, `0x40000` aligned locals, `0x200000` `strict_gs_check`. The next step is to find the
writer of the bit in `c1.dll`/`c1xx.dll` (no symbols).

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
(`AIScriptBufferAllocOrWarn` into xConditions, xActions, xConditionMacro, xActionMacro and
ConditionsParseFinalise). So for a hook that retail tail-calls or that sits in an inlined helper, the stand-in is
not what retail had; those hooks (0x512850, 0x5c12e0) stay empty until the real form is known.
