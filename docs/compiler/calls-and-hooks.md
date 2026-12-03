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
- Changing a hook's declaration in a shared header can flip fragile functions ([Symbol ids and fragile functions](symbol-ids.md)), so a hook
  move that needs a header change is checked with a full match.
