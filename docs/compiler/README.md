# Compiler notes for this game

How Visual C++ 2005 chooses registers, order, stack slots and blocks, and the method for closing a difference, is in
[the shared notes](https://github.com/opensagadev/decomp-tools/blob/main/notes/README.md) (`tools/decomp-tools/notes/`). This page adds what only holds for this repository.

## Working method: additions

`make proof` names each lost function. If your change did not touch it, first check whether an unrelated declaration
shifted it ([symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md)).

Fix in this order, because each kind of difference disturbs the ones after it: calls; branches and returns; field and
global access counts; frame and saved registers; registers and instruction order. `tools/decomp.py fingerprint NAME`
prints the first four and a structural distance. Keep a change when that distance falls and no exact function is lost,
even when the objdiff percent falls; revert a change that did not help. After about ten compiles without a lower
distance, stop and write in the pull request what you tried.

To iterate quickly, run `python3 tools/matching/unitscore.py snapshot before.json UNIT` on a freshly built object,
change the source, compile it with `tools/decomp-tools/decomp.py match UNIT`, take a second snapshot and `compare` them. Run `make proof` once, for
the finished change.

`python3 tools/matching/callset.py <function>` shows calls that only one side makes: a helper
inlined on one side ([Inlining](https://github.com/opensagadev/decomp-tools/blob/main/notes/inlining.md#inlining)), a callee in another unit ([Registers that survive a call, and the empty hooks](https://github.com/opensagadev/decomp-tools/blob/main/notes/calls-and-hooks.md), I33, I67), a stub.
`python3 tools/matching/refscan.py <unit>` shows data, literals and conversion constants that
only one side reads (I64).

If the natural spellings of a spot do not match, try a local: a parameter copied to a local, a
field or pointer read into a local just before its use, or a second pointer to the same global.
What is allowed and what is banned is in [the source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md).

Agents do not run the two search tools below.
`python3 tools/decomp.py permute <function>` tries random rewrites
and writes a patch to `build/permute/` for review. Nearly all its exact
finds rely on a temporary local (the x87 key of [x87 code](https://github.com/opensagadev/decomp-tools/blob/main/notes/x87.md)): give it a real name and keep the
smallest form. A find that needs an `--unnatural` probe uses a banned form
([source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md)) and is not applied. `tools/matching/idiomfix.py` applies one idiom's
rewrite to every tagged function. After a header change, a unit move or a removed `noinline` mark, run
a full match and compare per-function percent (`tools/matching/unitscore.py`), not only the exact count.

Pitfalls that look like code differences: a wrong size in `config/symbols.csv`; a call to the wrong one
of two byte-identical helper copies (retail has one matrix copy per unit, for example); a second
definition of the symbol in another unit (its row's `unit` in `config/symbols.csv` says whose copy the original kept); a helper invented to explain an inlined shape. Retail keeps an out-of-line copy of
every inline helper ([Inlining](https://github.com/opensagadev/decomp-tools/blob/main/notes/inlining.md#inlining)), so find it in `config/symbols.csv` or by its bytes in the retail
image; a helper with no copy did not exist.

The Android build of the same engine (GCC) is evidence for control structure, locals and helper calls,
but GCC removes null tests after a dereference, folds float against double literals, and does not
distinguish `x op= y` from `x = x op y` or `for` from `while`. A low match of the Android body predicts
a decompiler-shaped body here.

## Not explained

- [Base and index order in an address (U1)](https://github.com/opensagadev/decomp-tools/blob/main/notes/registers.md#base-and-index-order-in-an-address-u1): the key is known for
  every kind of operand (a shared offset sorts by its entry number, a loop offset by its symbol number, a
  loaded pointer by the entry number of its address modulo 4). Not explained: which statement changes the
  expression count in `Signals_Load`, `NuPortalResetActive`, `DrawMiniKitCount` and `Hub_UpdateMiniKits`; why
  the members of the copied message in `RemoteCall`, `ObjectCall` and `ObjectOwnerCall` are numbered `data`
  after `read_offset` in retail; the operand order of the inlined `strcpy` in `pathEditor_Enter`.
- The exact original statement in the empty report functions that keep their stand-in body. `NuFileError`,
  behind which retail keeps memory values, is explained: it returns a small structure that callers drop
  ([A hook that keeps memory: the structure result](https://github.com/opensagadev/decomp-tools/blob/main/notes/calls-and-hooks.md#a-hook-that-keeps-memory-the-structure-result)).
- The swapped pairs of `Attracto_MoveCode`, and the remaining decisions
  of the x87 stack mapper on equal input.
- A store that retail emits later than every source order gives (store sinking in large functions), a
  copy of a loop bound that retail emits behind the zero-trip test (`AITriggerSetSysProcess`), and
  slot order in frames above 0x80 bytes where the sort permutes ties.
- Block placement: a shared return block in the middle of a function (`AddGameMsg`), and a join block with several predecessors laid out behind its first
  predecessor in retail and its last in ours (`SelectShopItem`, `TakeHitCode`).
- A loop register pushed in one run with the registers of the block in front of the loop
  (`PCBuildModelLayerList`):
  [where the saves and restores go](https://github.com/opensagadev/decomp-tools/blob/main/notes/control-flow.md#where-the-saves-and-restores-go-read-from-c2dll-traced).
- Why `TerrainDivideNonzeroPC` (54 bytes) is called and not inlined, and the inline cost of the
  `NETMESSAGE` constructor (the original was at least 8 nodes heavier than a pool helper plus four
  stores).
- `NuTexDestroy`: a register copy between two inlined helpers that twelve helper spellings did not
  place.
