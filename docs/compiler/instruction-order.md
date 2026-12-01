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
