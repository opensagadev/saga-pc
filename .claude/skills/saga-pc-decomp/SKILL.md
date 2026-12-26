---
name: saga-pc-decomp
description: "How to make a saga-pc function match the original: find why its code differs, fix the source, prove it. Use it for any matching work in this repository: a lost exact function, a function that is not exact, a make proof failure, or reading a fingerprint, whyline or c2trace result."
---

# Matching a saga-pc function

The goal is source that plausibly is the original and that VC8 compiles to identical code. A match reached
any other way has no value here, so an honest "not exact, and here is why" is a good result.

[docs/workflow.md](../../../docs/workflow.md#rules-for-a-contribution) (commits, proof, clutter) and
[docs/source-rules.md](../../../docs/source-rules.md) (allowed and banned source) apply throughout. Read both
first if they are not in your context. Run every command from the repository root.

## Check that you can measure

Matching needs `res/orig/LEGOStarWarsSaga.exe` and the toolchain in `build/tools`
([setup](../../../docs/setup.md)). If one is missing and you cannot supply it, say so and stop. Do not write
"should match" changes that nobody measured.

## Find the functions that differ

`make proof` names each lost function. `python3 tools/decomp.py diffclass` lists every function that differs in the
last build. `python3 tools/matching/fingerprint.py NAME` shows what registers and order cannot change (calls, branches,
accesses, frame) and the structural distance.

If your change did not touch the lost function, first check whether an unrelated declaration shifted it:
[symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md).

## Find the cause, then fix it

1. `python3 tools/decomp.py whyline NAME` gives the source lines behind each difference. Work on the first
   one; later ones are often the same shift carried forward. It does not show a difference that is only a
   jump target, so compare the bytes when it lists nothing.
2. Fix in this order, because each kind of difference disturbs the ones after it: calls; branches and
   returns; field and global access counts; frame and saved registers; registers and instruction order.
3. For evidence of what the original looked like, use the retail code, matching sibling functions in the same
   unit, and the [Android decompilation](https://github.com/opensagadev/saga). Where Android and the PC
   executable disagree, the PC executable is right.
4. Form one hypothesis, write the form a programmer would have written, rebuild that object and compare.
   Without a hypothesis, read more of the retail code instead of trying variants.
5. Keep a change when the structural distance falls and no exact function is lost, even when the objdiff
   percent falls. Revert a change that did not help; do not leave experiments in the source.

At distance 0, only registers, slots and order are left. Do not guess. Write down which register or slot
retail and our build give each variable, find the first place where they part, and ask the compiler why:

| What differs | Command | Rules |
|---|---|---|
| registers | `python3 tools/decomp.py c2trace registers NAME` (`--compare A B`) | [registers.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/registers.md) |
| stack slots | `python3 tools/decomp.py c2trace slots NAME` (`--retail`) | [stack-frames.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/stack-frames.md) |
| float or operand order | `python3 tools/decomp.py c2trace operands NAME` | [x87.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/x87.md) |

The compiler pages are in `tools/decomp-tools/notes/` and are long. Search them, and
[idioms.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/idioms.md), for the symptom and read that section;
[their README.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/README.md) maps each diff class to its section.

Never run `permute2.py`, `idiomfix.py` or your own search over source variants. They find spellings that steer the compiler, not the original.

## Work fast without false readings

- While you iterate, rebuild one object and score its unit:
  `python3 tools/matching/unitscore.py snapshot before.json UNIT`, change, `make -j"$(nproc)" build/obj/<unit>.obj`,
  snapshot again, `compare` (keep the json files outside the repository). Take the first snapshot from a
  freshly built object, or the comparison shows changes you did not make.
- The score covers the whole unit, so it also shows most exact neighbours that you broke. It prints exact and
  percent only, and skips a few fragile names: `fingerprint.py NAME` gives the distance, and the proof has the
  last word on losses.
- `make proof` takes minutes. Run it once for a finished change, not after each compile, and give the command
  a time limit that lets it finish.

## Finish

After about ten compiles without a lower distance, stop and report what you tried and what the first difference is.

A rule that will help on other functions goes into [idioms.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/idioms.md) or the page
of its symptom, with the function it was measured on. Those pages are in
[decomp-tools](https://github.com/opensagadev/decomp-tools): change them there in a pull request.

Then prove and commit as [docs/workflow.md](../../../docs/workflow.md#rules-for-a-contribution) says. Report the functions gained and lost by name, and
anything skipped or failed.
