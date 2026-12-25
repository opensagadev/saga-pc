# Inlining

## When VC8 inlines

Read from c2.dll (`Inline`, `ShouldInlineCallTuple`, `InlCallGraphDecision`, `InlBenefit`,
`InlCollectInfo`, `InlGetMaxLoopSize`) and measured by tracing the compiler under gdb on micro-tests
and on the real units. The decision is made per call site from four numbers; none of them
is the `inline` keyword, the definition order or the nesting depth.

**What is not an input.** Functions are compiled callee first, whatever the order in the file: a helper
defined after its caller is costed exactly like one defined before it. `inline`, `static inline` and
plain `static` give the same numbers; `static` only matters through the one-call-site rule below.
C and C++ give the same numbers. `__forceinline` always wins, `__declspec(noinline)` always loses.
Retail was not built with `/Ob1`. A call in tail position gets no special treatment (a 208-byte helper
behind `return big(a);` is called; retail's 10-byte `SetFlightMatrixIdentity` tail-jumps to
`CopyFlightMatrix`).

**The cost of one site.**

1. *Size*: the callee's compiled size **in bytes** (helpers already inlined into it included). For a
   callee that matches retail this is the retail size from `config/symbols.csv`, so it cannot be
   tuned: `CameraEmitterDistance` 29, `TerrainDivideNonzeroPC` 54, `AddChunkControlToStack` 51,
   `eduiMenuAttach` 58, `CopyFlightMatrix` 95.
2. *Benefit*, subtracted: 1, plus 2 for each argument, plus 3 more for an argument that is a constant
   (`TerrainDivideNonzeroPC(1.0f, x)` 54 - 8 = 46, `(a, b)` 54 - 5 = 49). Callees that test a parameter
   against constants, or whose result is unused, get more; read the exact value from the trace.
   The result is the *net size*. Above 450 the call is never inlined.
3. *Small test*: a `static` callee with one call site in the unit counts one third of its net size,
   one with `n` sites loses `1/(2n)`. Under 14 after that: inlined at every site.
4. *Loop in the callee*, added: `size * (L * 254 / T + 1) / 254`, with `L` the nodes of the callee's
   largest loop (at most 31) and `T` all its nodes. `eduiMenuAttach` (a three-node `while` walk in a
   58-byte body): +13. `AddChunkControlToStack`: +32.
5. *Site weight* `w`, the compiler's estimate of how often the call's block runs (function entry = 1):
   `cost = (net / w + 6 * net) / 7` for `w <= 1`, `cost = (net / w + 2 * net) / 3` for `w > 1`.
   Under 74: inlined. So a site at weight 1 inlines a net size up to 73, at 1/2 up to 64, at 1/4 up to
   51, at 1/8 up to 36, at 1/16 up to 23; a hot site (weight 5 and more) up to about 100, never more
   than 110.

The caller's growth budget (twice its size, at least 1000 nodes) did not decide any case seen.

**The site weight** follows the *source* shape of the caller, before any optimisation:

| Source shape | Weight |
| --- | --- |
| `if (c) X;` / `else` arm / code after `if (c) return;`, `continue;` or `break;` | x 1/2 |
| `if (a && b) X;` | x 1/4; `a \|\| b`: x 3/4 |
| after an `if`/`else` that rejoins | unchanged |
| `switch` with `n` targets (the cases and `default`, or the fall-out) | about x 1/n each (measure) |
| body of `for (...)` | x 5; `for (; a && b; )`: x 2.5 |
| body of `while (c)`, `for (;;)` with a leading `break` | x 9; `while (a && b)` also x 9 |
| body of `do { } while (c);` | x 10 |
| code **after** a `for` loop | x 5 (x 7.5 if the loop has a `break`) |
| code after a `while` or `do` loop | x 1 |
| a `while` loop whose body contains a `for` loop | like a `for` loop: body x 5, after x 5 |

The `for` rows are the surprising ones and decide many cases: a `for` loop leaves everything behind it
five times hotter, and the factors of successive `for` loops multiply (three in a row: x 125). Code
late in a long function full of `for` loops is therefore hot (cost about two thirds of the net size),
and the same helper is called near the top and inlined near the bottom. `while` and `do` loops do not
do this.

A call inside an inlined helper keeps the weight it had **inside that helper**, not the weight of the
outer site. So `Wrapper(x)` with `static void Wrapper(T *x) { Helper(x, &constant); }` gives `Helper`
weight 1 at every use, while a direct `Helper(x, &constant)` takes the weight of each site.

**Working a case.** Find the net size and weight of the site that goes the wrong way, and solve the cost
formula for the weight retail must have had. (The tracer that read them from `InlCallGraphDecision` is not
in the repository.) Then look for
the source shape that gives it: `for` against `while`, a guard as part of the loop condition against
an inner `if ... break`, a direct helper call against a wrapper, a constant against a variable
argument. Do not try `inline`, `static` or moving the definition.

- `ChrisAnakinCReset` (exact by this): retail inlines the first `CopyFlightMatrix(m, &identity)` and
  calls the second, which sits in an `if`. Net size 77: the first site needs a weight in (1.13, 2.26]
  and the second half of it. Through the wrapper both weigh 1 (cost 77, both called), and in the
  former `for` loop with an inner `if (name == NULL) ... return;` they weighed 0.625 and 0.3125. Only
  `while (count < 12 && setup->name != NULL)` with `if (Find(...) && Exists(...))` and direct calls
  gives 9 x 1/4 = 2.25 (cost 62) and 1.125 (cost 74).
- `NuDeferredFilterGen::render` (exact by this): retail inlines `NuShaderProgramMakeCurrent` (net 95) in
  the light loop, calls it from both arms of the test after the loop, and inlines
  `Nu3dIncludesBindEffectTexture` (net 55) in a later arm. After the `for` loops the weight is 5, so
  `if (a && b) A; else B;` gives its arms 1.25 and 3.75 and inlines the call in B. With the condition in a
  `bool` first (`bool copy = a && b; if (copy) A; else B;`) both arms weigh 2.5 and both calls stay, and
  VC8 still tests `a` and `b` with direct jumps.
- `DebrisDraw` / `CameraEmitterDistance`: retail calls, so the weight is at most 0.0718; a second test of the
  same field nested in the first (`if (p == NULL) { make(); if (p == NULL) continue; }`) gave 1/13 and the call was
  inlined. As a test of its own behind the block (`if (p == NULL) { make(); } if (p != NULL) { ... }`) it halves the
  weight of all code after it and leaves the call; the jumps are the same because VC8 threads them.
- `ScanTerrain` / `TerrainDivideNonzeroPC`: one site costs 72 (weight 0.1989); retail calls it.
- `eduiAddTextPickEntEx` / `eduiMenuAttach`: weight 1, cost 53 + 13 = 66; retail calls. An assumed
  `if (picker != NULL)` around the call halves the weight and leaves no code, since `picker` was already used.
- `pathEditorCreateData`, `AISYSRebuildFromEditorData` / `AISysBufferAlloc` (net 64 to 67): retail
  calls it at 8 and 3 sites, which needs weights under about 0.5 there; ours are 1.25 to 21000 from
  the `for` loops before them.
- `EdOutputStream` constructor / `EdStream` constructor: net 13, under the small limit, inlined at any
  site. Retail calls it, so the base constructor was not visible in that unit.
- `NETMESSAGE(u32)` in `NetworkObjectManager::PeerJoined` costs 75 against 74 and is called, as in
  retail.

An empty variadic call inside a helper does not change the helper's size. Most `noinline` marks in the
tree were not needed; check a mark removal with per-function percent, not
only the exact count.

Every inline function VC8 expands (a `static` or `static inline` free function, an in-class member, a
template member) still leaves a standalone COMDAT copy in the object, and the retail link kept such
copies. Retail's unreferenced copies of small helpers come from this (I48, I65); a missing copy cannot
tell an in-class inline from a macro.

A header's constant objects can be the callers. With a four-float vector constructor that calls a
static setter, `static const VuVec axis(1, 0, 0, 1);` leaves both the 28-byte setter copy and the
32-byte constructor copy under VC8 `/O2 /Gy /GS /MT`. The initializer is folded into `.data`; no
runtime initializer remains. An unused setter or unused constructor alone leaves no such copy.
Thus a unit with no runtime vector operations can still contain the setter.

The PC image has 226 copies of that setter and 226 complete blocks of six vectors, in the order
X, Y, Z, Up, Down, Zero, all with `w = 1`. Those values and that order also appear in the sibling
Android `nuvuvec.hpp`. A reconstruction of this initialization graph leaves `CC_variant` byte-exact
while reproducing the setter and constructor bodies. Recover the constant objects and their owning
units when restoring these copies; an artificial call is not a substitute for the header graph.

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
  4. a field tested through a pointer to the sub-structure and then read into a local through the enclosing
     object: `player = &object->player; if (player->buildit == NULL || ...) return; buildit =
     object->player.buildit;` tests `EAX` and copies it to `EBX` behind the guards. Read through one and the
     same pointer both times, the copy is gone (`GizDrawBuildItPiece`).
  5. the same field read again through the other pointer behind stores to the object: `object->player.context_timer
     = 0.0f; player->attached_zipup->occupant = NULL;` gives `mov edx, edi / mov [edx+5Ch], ebx` and one scratch
     turn, though `edi` already holds the field. The stores and the first read go through `object`, only this read
     through `player = &object->player`; with one path for all of them, or with the local that holds the field, the
     store uses `edi` (`ZipUp_MoveCode` exact; also measured on micro-tests: it works the other way round too).
  6. one stream cursor read through the local pointer and again through the global that was just set to it, both
     before the cursor moves: `Buffer = buffer; packet = buffer->void_ptr; header = Buffer->void_ptr;` gives
     `mov eax, [edi]` once, then `mov ecx, eax / mov [ecx], edx / add ecx, 18h` for the writes through `header`.
     With both reads through one pointer VC8 drops the copy and writes `lea edx, [eax+18h]` (`NuPrim2DBegin`
     exact; either pointer may get either path).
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
- **An inlined range predicate**: `return (u32)x - 10u <= 3u;` and `return x >= 10 && x <= 13;` give
  the same out-of-line copy (`add eax, -10 / cmp / sbb`), but inlined into an `if` the subtraction
  form gives `sub reg, 10` in a fresh register and the range form retail's `add eax, -10`
  (`PcInput_PortIsKeyboard` in `BindingAvailable`, written like its six sibling port tests).
- **A strength-reduced row pointer set up behind the loop's guard** (`cmp count; jle; lea edx, [base]`)
  where ours sets it up in front: the row was indexed inside the body
  (`bindings = auxiliary_bindings[other];` under the test), not stepped in the `for` header.
  For an array of 4-byte items at offset 0 the loop's own index stays an index (`[base + i*4]`); a second index
  that is used only as the subscript is replaced by the walked pointer (`_make_words` in `sharedbook.c`:
  `r[count++]` walks, `l[i]` does not). It must step in another block than the loop's index: stepped together in the
  `for` header the two merge into one again. Where the index has another use in the body (`1 << i`) and retail
  steps both at the end (`add ecx, 1; add edx, 4`), the base is the full chain, read again at each use:
  `force->group->forces[i]` walks, `group->forces[i]` with `group` a local stays indexed (`GizForces_Update`, exact).
  A load retail does ahead of an `if` test in the loop body was written ahead of it
  (`port = auxiliary_ports[other]; if (other != bank) ...`, `BindingAvailable`).
- **A 16-bit global kept in a register and passed with `push`**, where ours reads it with `movzx` at
  each use: the source assigns the global first and copies the local from it. A dword read of a 16-bit
  global means the sum stays in a 16-bit variable up to a 16-bit parameter (`DrawSubItems`), not that
  the global is wider.
- **A derived-to-base pointer adjustment** (`lea eax, [esi+4]` for passing `this` as its second base)
  gets a null test unless the optimiser has seen a plain load or store through the same pointer
  before; expanded `memset` stores do not count. Retail's null test with ours missing it means the
  field writes before it were a `memset` (`NetworkObjectManager::Init`).
