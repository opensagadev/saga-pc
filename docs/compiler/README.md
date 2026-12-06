# How VC8 generates code

How Visual C++ 2005 SP1 (`c2.dll` 14.00.50727.762, project flags `/O2 /Gy /GS /MT`) chooses
registers, operand order, instruction order, stack slots, inlining and block layout, and which
ordinary source differences move each choice. The catalogue of source spellings (I and U numbers)
is [idioms.md](idioms.md); this note explains the mechanisms behind it.

Rules marked *read from c2.dll* were read from the compiler's code generator and confirmed by
tracing the compiler under a debugger on micro-tests and real units; the internal routine names are
given so that a rule can be found again. The other rules were measured with the real compiler on
small test functions, one property varied at a time, and checked on real functions. No compiler
switch prints these decisions.

The short version: a difference is rarely arbitrary. It says that a value in our source has another
use count, lifetime or kind than in the original, or that a statement, local or block is shaped
differently, usually a little *before* the first differing instruction.

## Pages

- [Registers](registers.md): variables and temporaries, register order, address operands, constants in registers
- [Symbol ids and fragile functions](symbol-ids.md), and the list of [fragile functions](fragile-flips.md)
- [Registers that survive a call, and the empty hooks](calls-and-hooks.md)
- [x87 code](x87.md): operand order and other float differences
- [Instruction order](instruction-order.md)
- [Stack slots and frame size](stack-frames.md)
- [Inlining](inlining.md), with the marks an inlined helper leaves
- [Returns, guards and loops](control-flow.md): return blocks, shrink wrap, merged tails
- [Source idioms](idioms.md): the catalogue of I and U numbers

## Working method

1. `python3 tools/matching/whyline.py <function>` lists each differing spot with the source lines
   behind our side. Read the **first** spot only; later spots are usually the same shift carried
   forward.
2. Look at the diff class (`diff_class` in `matching.json`, summary with `python3 tools/diffclass.py`)
   and the idiom tags (`python3 tools/idiomscan.py <function>`). The class names the section to read:
   - `registers`: [Registers](registers.md) and [Symbol ids and fragile functions](symbol-ids.md). Classify the swap: `EAX`/`ECX`/`EDX` among themselves is a
     rotation out of step ([Temporaries: the rotation EAX, ECX, EDX](registers.md#temporaries-the-rotation-eax-ecx-edx)); `ESI`/`EDI`/`EBX`/`EBP` among themselves is priority or
     interference ([Variables: priority, then a fixed register order](registers.md#variables-priority-then-a-fixed-register-order)); scratch against callee-saved is a value live across a call on one
     side only, or all three scratch registers busy on one side; same registers with base and
     index exchanged is [Base and index order in an address (U1)](registers.md#base-and-index-order-in-an-address-u1).
   - `stack` or `registers` with every instruction equal except stack offsets, two exchanged loads or
     one exchanged base and index: read the offsets first. The same two offsets exchanged in an `fld`
     pair is operand order, not a slot ([x87 code](x87.md)); `[a+b]` against `[b+a]` is
     [Base and index order in an address (U1)](registers.md#base-and-index-order-in-an-address-u1); stores at entry in another order with equal
     slots is assignment order. Only what is left is a slot question.
   - `stack`: [Stack slots and frame size](stack-frames.md). `registers+stack`: often one local too many or too few ([Two kinds of values](registers.md#two-kinds-of-values) and [Stack slots and frame size](stack-frames.md)).
   - `operands`: branch targets and encodings, mostly block layout ([Returns, guards and loops](control-flow.md)) or an immediate
     replaced by a register ([Constants in registers (U8)](registers.md#constants-in-registers-u8)).
   - `operand-shape`: a memory operand folded on one side (I76), signedness or width (I11, I26).
   - `reordered`: [Instruction order (I4)](instruction-order.md). `structural`: source structure; start with the idiom catalogue.
3. `python3 tools/matching/callset.py <function>` shows calls that only one side makes: a helper
   inlined on one side ([Inlining](inlining.md#inlining)), a callee in another unit ([Registers that survive a call, and the empty hooks](calls-and-hooks.md), I33, I67), a stub.
   `python3 tools/matching/refscan.py <unit>` shows data, literals and conversion constants that
   only one side reads (I64).
4. Form one hypothesis from the rule, write that spelling, rebuild the one object and compare. Each
   rule here closed its examples in one to five compiles once it was known.
5. If the natural spellings of that spot do not match, try a local: a parameter copied to a local, a
   field or pointer read into a local just before its use, or a second pointer to the same global.
   Such locals are ordinary source the original programmers wrote often, so they need no marker
   (decided 2026-12-02). Also ordinary source: any order of local declarations, a dead
   initialiser (`f32 distance = 0.0f;`), an unused local, an `else` instead of an early `return`, a loop written as
   `while`, and a cast that changes the code. Not the original code: `register`, extra `{ }`
   blocks around statements, doubled parentheses, pragmas, branch hints, per-function flags and
   casts that change nothing. Constant-first comparisons are not used (no function needed them alone).

`python3 tools/matching/permute2.py <function>` tries random natural rewrites
(`tools/matching/mutate.py`). Nearly all its exact finds rely on a temporary local (the x87
key of [x87 code](x87.md)). A temporary is allowed source: give it a real name and keep the smallest
form. Finds that need `--unnatural` probes (`register`, extra blocks, constant-first comparisons) are not. `tools/matching/idiomfix.py` applies one idiom's
rewrite to every tagged function. After a header change, a unit move or a removed `noinline` mark, run
a full match and compare per-function percent (`tools/matching/unitscore.py`), not only the exact count.

Pitfalls that look like code differences: a wrong size in `config/symbols.csv`; a call to the wrong one
of two byte-identical helper copies (retail has one matrix copy per unit, for example); a second
definition of the symbol in another unit (`tools/match.py --function` prints two pairs, and does not
rebuild the object); a helper invented to explain an inlined shape. Retail keeps an out-of-line copy of
every inline helper ([Inlining](inlining.md#inlining)), so find it in `config/symbols.csv` or by its bytes in the retail
image; a helper with no copy did not exist.

The Android build of the same engine (GCC) is evidence for control structure, locals and helper calls,
but GCC removes null tests after a dereference, folds float against double literals, and does not
distinguish `x op= y` from `x = x op y` or `for` from `while`. A low match of the Android body predicts
a decompiler-shaped body here.

To measure something new, compile a C file of small functions that differ in one property with the
project flags. A probe for the rotation is a pair of `if (A) B = a;` statements around the construct:
the registers of the two parameter loads show how many turns it took.

## Build environment

Tested tree-wide, so not a cause of any open difference: `/O2 /Gy /GS /MT` hold for every unit (about
170 option and pragma variants per unit gained nothing); the compiler revision (no retail shape asks for
another); link-time code generation (none: the Rich header lists 199 C and 282 C++ objects of build
50727); a precompiled header (any PCH changes the register-argument convention of static functions and
loses exact functions, so that convention depends on front-end state); wrong types and struct layouts
(under 5% of the differing functions); bitfields against masks, bulk `static`, helper macros, folding
single-use locals and declaration counts in headers. A single function that reacts to a pragma
(`strict_gs_check`, `check_stack`) points at a source cause: a character buffer, a frame of a page or
more. Never commit a pragma.

## Small differences by kind

Census of 2026-12-05 over the differing functions with at most 12 differing instructions once stack
offsets are hidden (313 of about 850). 63 differ only in instruction order and 2 only in argument pops;
the other 248 are listed by the kind of their **first** differing spot.

| kind of the first difference | functions | rule |
|---|---|---|
| x87 operand order of a commutative pair | 37 | [x87 code](x87.md), rules 1 to 3; 28 are rule 3, which counts the expressions before the first use of the pair's pointer modulo 4 ([the key](x87.md#the-key)); three made exact since |
| scratch register rotation | 30 | [Temporaries](registers.md#temporaries-the-rotation-eax-ecx-edx) |
| x87 stack order (`fxch`, `fld st(i)`, `fmul st(0), st(0)`, pops of dead values) | 20 | [Other float differences](x87.md#other-float-differences); the `fmul st(0), st(0)` position is [the order of the terms of a sum](x87.md#order-of-the-terms-of-a-sum-which-square-is-multiplied-first) |
| branch layout, return blocks, cross-jump targets | 20 | [Returns, guards and loops](control-flow.md); [block layout](control-flow.md#block-layout-which-block-follows-which) (depth-first order with the branch target walked first, then `FgCodeMotion`); [which of two equal tails a jump lands on](control-flow.md#which-of-two-equal-tails-a-jump-lands-on) |
| constant held in a register | 16 | [Constants in registers (U8)](registers.md#constants-in-registers-u8); a constant loaded in another block is open |
| frame size and slot layout | 16 | [Stack slots and frame size](stack-frames.md) |
| instruction order of one load, store or test | 14 | [Instruction order](instruction-order.md) |
| a value loaded once more or once less | 12 | I76, `static` globals, pointer locals ([Instruction order](instruction-order.md)) |
| operand, width or offset | 10 | types and signedness (I11, I26; bitfield base type and byte widening in I81) |
| base and index order | 9 | [Base and index order in an address (U1)](registers.md#base-and-index-order-in-an-address-u1): the first operand of the sorted addition is the base, three source rules; two made exact since |
| push and pop placement, a value split between memory and register | 8 | [shrink wrap](control-flow.md#where-ebx-ebp-esi-and-edi-are-pushed-shrink-wrap) and [where the saves and restores go](control-flow.md#where-the-saves-and-restores-go-read-from-c2dll-traced), [split variables](registers.md#variables-priority-then-a-fixed-register-order) |
| x87 value stored and reloaded another number of times | 8 | [Other float differences](x87.md#other-float-differences) |
| callee-saved register choice | 6 | [Variables](registers.md#variables-priority-then-a-fixed-register-order); a stack parameter loaded into `EBX`/`EBP` in the entry block, or read from the stack in a loop, is a `static` function ([where a parameter is loaded](registers.md#where-a-parameter-is-loaded-round-75)) |
| memory operand folded on one side | 6 | I76 |
| other instruction selection (one side has an instruction more: a copy, a widening, an address step) | 34 | no common rule; each is a source shape (a local, a cast, an inlined helper) |
| padding or argument pops only | 2 | [Argument pops](calls-and-hooks.md#argument-pops-when-two-add-esp-n-become-one) |

### The nearest tier: at most 6 differing instructions

Census of 2026-12-05 (second pass, after the rule lists of the table above were worked through): 796
functions differ, 295 by at most 12 instructions and 195 by at most 6. The 195 by what the whole
difference is, with the state of each kind:

| kind of the difference | functions | state |
|---|---|---|
| x87: operand order of a pair, stack order, store and reload | 48 | 16 are a lone commutative pair and 12 more a load and operation exchanged ([the key](x87.md#the-key), residue known per function, no source evidence left; the [table of spellings that move the count](x87.md#two-spellings-of-one-statement-which-pairs-of-forms-move-the-count) was applied to them on 2026-12-06 without a gain); the store-and-reload cases were tried one by one ([Other float differences](x87.md#other-float-differences)) |
| an instruction only one side has (a copy, a widening, a folded load, an address step) | 29 | no common cause; each is one source shape |
| one integer load, store or test at another place, nothing else | 21 | [the final scheduler](instruction-order.md#the-final-scheduler-read-from-c2dll-traced): a dependence only one side has; the tried ones are listed there |
| scratch, callee-saved or mixed register choice | 17 | [Temporaries](registers.md#temporaries-the-rotation-eax-ecx-edx); the remaining ones are one turn out of step with no spelling found |
| only stack offsets (two slots or two loads of a pair exchanged) | 16 | [Stack slots and frame size](stack-frames.md); permutation of equal slots in sorted frames |
| operand, width or frame size | 14 | 10 are the frame size alone (one spill slot or an aligned vector) |
| **where a callee-saved register is pushed and popped, or a parameter is loaded** | 12 | [shrink wrap](control-flow.md#where-the-saves-and-restores-go-read-from-c2dll-traced); worked in this pass, one exact, the rest sorted into three shapes there |
| base and index order | 9 | [Base and index order in an address (U1)](registers.md#base-and-index-order-in-an-address-u1); two exact since (`LoadSourceLines`, `Action_FaceLocator`), four need another expression count in front of the pointer, two a member numbering (`RemoteCall`) or an intrinsic (`pathEditor_Enter`) not found, one is larger than it looked (`SerialiseObjects`) |
| constant held in a register, or loaded in another block | 7 | [How a constant gets a register](registers.md#how-a-constant-gets-a-register-read-from-c2dll-traced); two exact since by the result-variable rule (`SendPushMessage`, `KnotHelper::CreateObject`), the rest listed there with what was traced |
| branch layout, jump tables, a test more or less | 9 | [Returns, guards and loops](control-flow.md) |
| a load or store moved together with another change | 6 | [A load or store moved together with another change](instruction-order.md#a-load-or-store-moved-together-with-another-change); two exact since (`CalcReplicatorDataSize`, `DrawBonusScore`), the rest listed there |
| argument pops, padding | 3 | [Argument pops](calls-and-hooks.md#argument-pops-when-two-add-esp-n-become-one) |

## Larger differences by kind

Census of 2026-12-05 over the differing functions with 13 to 80 differing instructions once stack offsets
are hidden (370 of 832; 302 have at most 12, 160 have more than 80). Rows are the kind of the **first**
differing spot, columns say what the rest of the difference is: *registers* (every other differing
instruction is the same instruction with other registers, or the same instructions in another order),
*registers and a few* (at most a sixth of the differing instructions are real), *order and a few* (the two
sides have nearly the same instructions, placed differently), *calls* (one side calls a function the other
does not), *cookie* (only one side has the `/GS` cookie, or another number of checks), *many* (none of these).

| kind of the first difference | all | registers | registers and a few | order and a few | calls | cookie | many |
|---|---|---|---|---|---|---|---|
| an instruction only one side has (a load, a copy, a test) | 83 | 11 | 5 | 28 | 3 | 0 | 36 |
| x87 stack order, store and reload | 51 | 4 | 0 | 7 | 1 | 0 | 39 |
| frame size | 44 | 0 | 0 | 3 | 1 | 2 | 38 |
| instruction order | 40 | 9 | 2 | 11 | 0 | 0 | 18 |
| callee-saved or mixed register | 33 | 8 | 6 | 8 | 1 | 0 | 10 |
| constant in a register | 31 | 1 | 0 | 4 | 1 | 1 | 24 |
| scratch register | 24 | 9 | 4 | 4 | 0 | 0 | 7 |
| branch layout | 24 | 1 | 3 | 6 | 1 | 0 | 13 |
| push and pop placement | 15 | 0 | 0 | 4 | 0 | 1 | 10 |
| x87 operand order | 9 | 0 | 1 | 0 | 0 | 0 | 8 |
| operand, width or offset | 8 | 0 | 1 | 3 | 0 | 0 | 4 |
| argument pops | 5 | 0 | 0 | 1 | 0 | 0 | 4 |
| base and index | 3 | 0 | 0 | 0 | 0 | 0 | 3 |
| total | 370 | 43 | 22 | 79 | 8 | 4 | 214 |

What the table says:

- The band is not the small band with one cause repeated. 214 of 370 have several independent spots, and no
  first-difference kind has a common source cause: the largest row splits into 60 different instruction
  patterns, the most frequent (a stack value loaded once more or once less) with four functions on each side.
- The columns that point at **one** cause are *registers*, *registers and a few*, *calls* and *cookie*
  (77 functions). In the first two, one decision early in the function renames everything behind it: read
  the first spot only and classify it with the table above.
- *Calls* (8 here, 33 more above 80 instructions): the call sets differ, so the cause is an inlining decision
  ([Inlining](inlining.md)), a helper that our source expands by hand or calls where retail does not, or the
  wrong one of two helpers. *Cookie*: an unused protected array
  ([Stack slots and frame size](stack-frames.md#a-cookie-only-retail-has-an-array-that-is-never-read)), or
  another number of return blocks.
- Frame size differs in 49 band functions (44 as the first spot): 32 by one slot (4 bytes, either way), which
  is a spill slot and follows from register pressure, 12 by 8 to 20 bytes, 5 by more (aggregates and aligned
  vectors, [Stack slots and frame size](stack-frames.md)).
- Two shapes found in the *registers and a few* column that are single source causes:
  [a member loaded again right after it was stored](instruction-order.md#a-member-loaded-again-right-after-it-was-stored)
  and [two adjacent words copied as one structure](instruction-order.md#two-adjacent-words-copied-as-one-structure).

## Not explained

- [Base and index order in an address (U1)](registers.md#base-and-index-order-in-an-address-u1): the key is known for
  every kind of operand (a shared offset sorts by its entry number, a loop offset by its symbol number, a
  loaded pointer by the entry number of its address modulo 4). Not explained: which statement changes the
  expression count in `Signals_Load`, `NuPortalResetActive`, `DrawMiniKitCount` and `Hub_UpdateMiniKits`; why
  the members of the copied message in `RemoteCall`, `ObjectCall` and `ObjectOwnerCall` are numbered `data`
  after `read_offset` in retail; the operand order of the inlined `strcpy` in `pathEditor_Enter`.
- The exact original statement in the empty report functions that keep their stand-in body. `NuFileError`,
  behind which retail keeps memory values, is explained: it returns a small structure that callers drop
  ([A hook that keeps memory: the structure result](calls-and-hooks.md#a-hook-that-keeps-memory-the-structure-result)).
- The swapped pairs of `ForcedBackCode` (needs +2) and `Attracto_MoveCode`, and the remaining decisions
  of the x87 stack mapper on equal input.
- A store that retail emits later than every source order gives (store sinking in large functions), a
  copy of a loop bound that retail emits behind the zero-trip test (`AITriggerSetSysProcess`), and
  slot order in frames above 0x80 bytes where the sort permutes ties.
- Block placement: a shared return block in the middle of a function (`AddGameMsg`,
  `Stage5_Alt_Update`), and a join block with several predecessors laid out behind its first
  predecessor in retail and its last in ours (`SelectShopItem`, `TakeHitCode`).
- A loop register pushed in one run with the registers of the block in front of the loop
  (`PCBuildModelLayerList`):
  [where the saves and restores go](control-flow.md#where-the-saves-and-restores-go-read-from-c2dll-traced).
- Why `TerrainDivideNonzeroPC` (54 bytes) is called and not inlined, and the inline cost of the
  `NETMESSAGE` constructor (the original was at least 8 nodes heavier than a pool helper plus four
  stores).
- `NuTexDestroy`: a register copy between two inlined helpers that twelve helper spellings did not
  place.
