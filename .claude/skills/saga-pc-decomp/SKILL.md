---
name: saga-pc-decomp
description: "How to make a saga-pc function match retail: pick a function, find why its code differs, fix the source, prove it, record it. Use it for any matching work in this repository: a function that is not exact, a batch of functions, 'continue matching', 'get closer to 100%', reading a fingerprint, whyline or c2trace result, a make proof failure, a lost exact function, or briefing a matching worker."
---

# Matching a saga-pc function

The goal is source that plausibly is the original and that VC8 compiles to identical code. A match reached
any other way has no value here, so an honest "not exact, and here is why" is a good result.

[AGENTS.md](../../../AGENTS.md) (commits, proof, clutter) and
[docs/source-rules.md](../../../docs/source-rules.md) (allowed and banned source) apply throughout. Read both
first if they are not in your context. Run every command from the repository root.

## Check that you can measure

Matching needs `res/orig/LEGOStarWarsSaga.exe` and the toolchain in `build/tools`
([setup](../../../docs/setup.md)). If one is missing and you cannot supply it, say so and stop. Do not write
"should match" changes that nobody measured.

## Pick a function

Take the one you were given. Otherwise `python3 tools/matching/fingerprint.py --next --group A -n 200` lists
the open functions, largest first and parked rows left out. Choose from it:

- 0.5 to 2 KB with a low distance first. Over 2 KB, a function has several defects and costs many times more
  per match; take one only when its row holds a concrete lead.
- Group A (wrong calls, branches or returns) before B (access counts), C (frame, instruction mix) and D
  (only order and registers).

Then read its row: `python3 tools/matching/fingerprint.py NAME` prints `tried` and `lead`. Do not repeat a
`tried` entry unless something relevant changed since, and say what in the row. Treat a `lead` as a guess to
check: rows that blamed "register choice" have turned out to be a wrong branch target.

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

Never run `permute2.py`, `idiomfix.py` or your own search over source variants. They find spellings that
steer the compiler, not the original.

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

## Know when to stop

- **A function:** stop at the budget your task gives, or after about ten compiles without a lower distance.
  Write the row, then take the next function.
- **A finished row:** when the cause is one compiler decision with no natural source form, start `lead` with
  `parked:` and the reason. That takes it out of the queue.
- **A pool:** when the last twenty functions closed fewer than three, stop drawing from that group or size
  and move to another pool or a new lead. Say so in your next report.
- **The task:** low yield does not end it. It ends when the owner's budget or request does, or when no pool is
  left. If the owner asked for continuous work, go on without waiting for an answer.

## Record the result

Update the function's row in `config/functions-open.csv`, also when nothing helped: `tried` holds each change
with its result as distance or percent, `lead` the best next idea. At most 600 characters per cell; no dates,
round numbers or container paths. An exact function loses its row by itself.

A rule that will help on other functions goes into [idioms.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/idioms.md) or the page
of its symptom, with the function it was measured on. Those pages are in
[decomp-tools](https://github.com/opensagadev/decomp-tools): change them there in a pull request.

Then prove and commit as [AGENTS.md](../../../AGENTS.md) says. Report the exact count before and after from
the proof's verdict line, the functions gained and lost by name, and anything skipped or failed.

## With several workers

Use workers only when the owner asked for them. Give each its own git worktree and its own source directory,
and point it at this skill. Workers commit source and `config/functions-open.csv` rows only; they do not push,
run `make proof` or commit `matching.json`. The lead applies each commit with `git cherry-pick -n`, runs one
`make proof`, and commits. Split the cores between workers (`make -j2` each on four cores).
