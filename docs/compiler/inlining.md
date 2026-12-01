# Inlining

## When VC8 inlines

Read from c2.dll (`ShouldInlineInlinee`, `InlineeIsTooBig`, `ShouldInlineCallTuple`, `InlBenefit`) and
measured.

- A helper call that is the last thing its caller does (the last statement, the last statement of a
  final `if` block, `return H();`) is inlined at any size.
- Other calls are a cost against limits. A caller may grow by twice its size (at least 1000 nodes). A
  same-unit callee is inlined when its net size (optimised size minus argument benefits) is under 14,
  where a static callee with one call site counts one third and with `n` sites loses `1/(2n)`;
  otherwise when the net size weighted by the call site's block frequency is under 74. Roughly: about
  12 plain field copies, 7 statements of the `a = b + c` kind, 5 if the callee contains a call or a
  branch.
- So one callee can be inlined at one site and called at another in the same caller, and the number of
  call sites matters (and with it `static`). The `inline` keyword and the definition order do not.
  `__forceinline` always wins. Retail was not built with `/Ob1`. (`NETMESSAGE(u32)` in
  `NetworkObjectManager::PeerJoined` costs 75 against 74 and is called, as in retail.)
- A call to an empty variadic function behind the helper call takes away the tail position, and inside
  a helper it makes the helper too big for some sites, although it leaves no code. An empty function
  with a fixed parameter list has no such effect.

So a big helper that retail inlined was called last in its caller and needs no mark, and a small helper
retail calls where we inline had a trailing or inner report call in the original, or a longer body
(member-wise copies against a struct copy). Most `noinline` marks in the tree were not needed; check a
mark removal with per-function percent, not only the exact count.

Every inline function VC8 expands (a `static` or `static inline` free function, an in-class member, a
template member) still leaves a standalone COMDAT copy in the object, and the retail link kept such
copies. Retail's unreferenced copies of small helpers come from this (I48, I65); a missing copy cannot
tell an in-class inline from a macro. (An earlier version of this note said in-class members leave no
copy; that was wrong.)

## Marks of an inlined helper or a second variable

VC8 does not emit a register copy when an expression is assigned to a local; it computes straight into
the local's register. These shapes in retail therefore name something the original had.

- **A `mov regB, regA` that only retail has** is a second source variable for one value:
  1. an inlined method or helper called on a value just stored or loaded; its `this` or parameter is
     the second variable (`OcclusionManager::BeginFrame`: `building_set->Clear();`);
  2. a memory expression read twice in a conditional: `size = member->size > 0 ? member->size :
     type->size;` gives `mov ecx, [..] / test ecx, ecx / mov edi, ecx`
     (`NetChangedReplicator::CheckSumObject`);
  3. a value stored into a field and read back: `info.connection = &path->...;
     connection = info.connection;` (`Action_GoToOriginalPath`).
  An ours-only copy is the reverse. About 40 copies next to calls are argument set-up for a static
  callee with register arguments ([Variables: priority, then a fixed register order](registers.md#variables-priority-then-a-fixed-register-order)), not this rule.
- **A value loaded into a scratch register, tested, and copied to a callee-saved register only inside
  the `if`** is a helper that takes it by value: `if (g) { Destroy(g); g = NULL; }`. A local declared
  inside the `if`, a reference parameter or a macro do not give it (`NuPostEffectRelease`). Blocks of
  the form `{ T *x = <expr>; if (x != NULL) { ... } }` in our source cannot give the copy; they are the
  decompiler's picture of such helpers (`PostBlur7x7High`). Passing a parameter straight through makes
  no copy.
- **Half-merged bitfield stores** (`and r1, m1 / or r1, v1 / mov r2, r1 / and r2, m2 / or r2, v2`) are
  an inline setter on the struct pointer, `static inline void Set(T *t, a, b) { t->f1 = a;
  t->f2 = b; }`, called with constants. Assignments in the caller give two load and store pairs or one
  folded pair; with the folded form VC8 also dropped a later null test of the same pointer
  (`NuSpeedBlurFilter::render`).
- **`lea rC, [rA+rB]` behind uses of `[rA+rB+disp]`**, against our `mov rC, .. / add rC, rB`: the first
  uses address the element through the written-out expression (`WORLD->things[index].field`) and a
  pointer local, if any, starts later. The spot shows far away as a shifted rotation or swapped float
  operands (`DrawStatusMiniKit`, exact at the first try).
- **A struct copy emitted last member first** is two identical assignments merged:
  `if (A) { t = src; } else if (B) { t = src; }`, not `if (A || B)` (`DrawOffsetCode`; also a repeated
  outer condition in an `else if` chain, `GizPanel_GetAbsTargetPos`).
- **Which use of a parameter works in place**: the last use in source order works on the register
  itself, an earlier use gets the copy; an expression common to both branches is hoisted and becomes
  the first use. A named local before an `if`/`else` decides it (`LightObjectPool<T>::SetOccupied`:
  `i32 bit = index & 7;` first).
- **A 16-bit global kept in a register and passed with `push`**, where ours reads it with `movzx` at
  each use: the source assigns the global first and copies the local from it. A dword read of a 16-bit
  global means the sum stays in a 16-bit variable up to a 16-bit parameter (`DrawSubItems`), not that
  the global is wider.
- **A derived-to-base pointer adjustment** (`lea eax, [esi+4]` for passing `this` as its second base)
  gets a null test unless the optimiser has seen a plain load or store through the same pointer
  before; expanded `memset` stores do not count. Retail's null test with ours missing it means the
  field writes before it were a `memset` (`NetworkObjectManager::Init`).
