# Original source-file layout

The retail EXE was linked from one object file per compiland, and the linker keeps every object's code
together, in source order. The retail `.text` is therefore a sequence of contiguous blocks, one per original
source file (or per unity file that `#include`s several). This page says how those blocks are named, the
codegen rules that place a function in a unit, and how far `src/` follows the layout.

- Table: [`config/layout-target.csv`](../../config/layout-target.csv), one row per compiland, and one row per
  included file inside a unity compiland.
- Unit table: [`config/units.csv`](../../config/units.csv), one row per compiland, derived from it by
  `tools/decomp.py unitmap`.

```sh
python3 tools/mapping/layoutscan.py --batman build/reference/batman-mac --write   # regenerate the table
python3 tools/mapping/layoutscan.py --batman DIR --show 0x497c10                   # one compiland, function by function
python3 tools/mapping/layoutscan.py --batman DIR --plan                            # action per current file
python3 tools/decomp.py unitmap                         # rewrite config/units.csv (needs res/ for the marker column)
python3 tools/decomp.py unitmap --progress              # compilands whose code is in their target file
python3 tools/decomp.py unitmap --show 0x497c10         # one compiland
```

The Batman map is private and never committed. Without it `layoutscan.py` still runs, but only reviewed
decisions and Android hints name the rows. `tools/check.py` fails when the names or boundaries of
`config/units.csv` differ from the layout table (`decomp.py unitmap --check`).

## Table columns

| column | meaning |
|---|---|
| `start`, `end` | retail VA range (end = end of the last mapped function) |
| `compiland` | path under `src/`; empty = undetermined |
| `inner_file` | for a unity compiland: the `#include`d file of this block (`?` = undetermined) |
| `language` | `c`/`cpp` = evidence, `c?`/`cpp?` = default without evidence |
| `evidence` | `file`, `marker`, `batman`, `batman-sol`, `review`, `android`, `section`, `file-conflict` |
| `confidence` | `high`, `medium`, `low`, `none` |
| `android_unit` | the Android-port unit rows the compiland covers (`config/layout-android-units.csv`; a hint only) |
| `current_source_files` | our files holding its functions today, with bytes |
| `note` | reasons, conflicts and the language evidence |

`config/units.csv` has one row per compiland in address order; a unity is one row with its `inner_files`,
and an undetermined compiland gets the placeholder `src/<area>/?0x<start>`, never a real file. Its measured
columns (`functions`, `bytes`, `implemented`, `exact_bytes`, ...) change with every build and are not checked.

## Evidence, strongest first

1. **Retail `__FILE__` strings** (`file`): 41 source paths in engine code. A relative path (`.\pcapi.cpp`) is
   the primary file of a compiland.
2. **Unit-start markers** (`marker`): VC8 emits the non-inlined copies of a unit's header statics (an 18-byte
   fabs, NuFdiv, vector set and copy, `ret`) at the start of each compiland. A marker proves a start; its
   absence proves nothing, and a long marker-free stretch that Batman spreads over many files is a unity.
3. **Link order**: one compiland is one contiguous range. Exceptions are the EH handlers and dynamic
   initializers at the end of `.text` and COMDAT inline members, which land with the first object that emits
   them.
   A call to a header static also joins a block to its unit: `PcDrawMouseCursor` calls the copy of the coordinate-system
   helper at 0x6dc6e0, so the marker at 0x6dc6c0 opens `windows.cpp` and not a unit of its own.
4. **The LEGO Batman Mac debug map** (`batman`, `batman-sol`): every function has its source file, and STABS
   `SOL` entries name the files `#include`d into a unity. Batman renamed some files (`techno` to `technos`,
   `ledge` to `ledges`, `hub` to `hub_batman`); The Complete Saga keeps the older name.
5. **Reviewed decisions** (`review`, the `REVIEW` table in the tool, each with its reason).
6. **Android names** (`android`), only as a hint for undetermined rows.

Retail strings win over Batman's names, and Batman's over Android's.

**Language.** Our mangled names are our own choice, not evidence. `cpp`: thiscall members, constructors,
C++ EH, `operator new`/`delete`, a vtable operand or a retail `.cpp` path in the block, or the COMDAT copies
of the `<math.h>` C++ inlines (`ceilf` plus `float ceil(float)`) at its start. `c`: a retail `.c` path, or
the only reader of a C communal (an uninitialised file-scope variable in a C file becomes a COFF common,
which the linker places after every `.bss`). The Rich header (`tools/mapping/langscan.py`) leaves 39 C game
objects, 22 of them Ogg Vorbis; no game or legoapi global is a communal, so every game and legoapi compiland
is C++.

## Codegen rules that place a function

Found while gathering each compiland into its target file (kept only when no function was lost and no
score changed):

- **Register-convention statics.** A `static` function that takes arguments in ECX/EAX was compiled in the
  unit of its caller; a boundary between the two is wrong.
- **Calls into another unit.** A call that keeps the full thiscall register save and does not reuse ECX
  after it goes to a function the compiler could not see.
- **Empty hooks.** VC8 drops a call to an empty body it can see, so a retail call to an empty function means
  the body was in another compiland. Such hooks stay in their own `*_diagnostic` files; the form they are
  written in is in [the compiler notes](../compiler/README.md).
- **Unit openers.** Bare-`ret` stubs, the copies of header statics and a COMDAT only one unit calls (the
  `strstr` C++ overload of `nucore_pc_includes.cpp`) open a unit.
- **Same name, two ranges.** When Batman names two ranges after one file and a marker separates them, they
  are two compilands; the PC-only half takes a `_pc` suffix (`nushaderobject_pc.cpp`).
- **COMDAT members and register choice.** VC8 does not use the register usage of an `inline` member when it
  allocates the caller's callee-saved registers, but it does for a plain member in the same unit.
- **Per-call inlining.** VC8 inlines a visible helper at every call site, while retail sometimes calls it
  out of line from one caller and inlines it into another (`NuHtmlEnd`). Such helpers keep a commented
  `__declspec(noinline)`, or a second static copy for the callers that inline it.
- **No ICF.** Retail keeps identical bodies at separate addresses, so two equal bodies are two definitions.
- **Single-user types stay local.** Moving a type or prototype into a widely included header changes
  unrelated functions ([headers.md](headers.md)).
- **C and C++.** A C file gathered into a C++ unity takes casts on `void *` results and string literals, and
  its function-local statics take C++ names in `config/symbols.csv`. A C `const` moved into C++ gets
  internal linkage; write it `extern const`. A `?:` between two `short` lvalues is a `short` lvalue in C++,
  so retail code that widens in each branch was an `if`/`else`.

**Function order in a unit.** VC8 does not write functions in plain source order. It walks the source several
times: a function that refers to a function of the same unit (a call, also one that is inlined, or its address)
which is not written yet waits for the next walk, and within one walk the source order holds. Virtual calls
do not count. So a unit reproduces the original's order when its functions stand in retail address order within
each walk (`gizflow.cpp` came out completely in order this way). A reference that closes a circle of functions does not
make anything wait. Of two functions that refer to each other,
the last function in the source that refers to only one of them decides which is written first: `AIFormationFollow` stands behind
`AIMoveInstruction` this way. Class members follow the same rule from another place:

- A member defined in its class stands where the class stands, and is written only when something refers to it.
  An original function among the class members that nobody calls was therefore defined outside.
- A virtual member defined in its class, and the deleting destructor, follow the function that first refers to
  the vtable, usually the constructor. When the class has no written destructor, the deleting one waits for the
  next walk; `NetInputStream`'s and `NetOutputStream`'s do.
- A constructor or destructor the compiler makes itself, and its helpers for arrays of objects, follow the first
  function that needs them, and that function then waits for the next walk. So a trivial list constructor of
  the original marks the place of the constructor that builds the list (`EdDefunctList` for `EdRegistry`).
  When the original has a trivial constructor, the destructor, a virtual member and the
  deleting destructor one after the other, the class had both written out in its body, even if empty: `FadeWipe`
  and its siblings in `screen.cpp`.
- Members of class templates stand behind the first walk, in the order the templates are first instantiated;
  function templates follow them. A function that refers to either one waits for them. So an ordinary function that stands among them in the original was a template
  too (`NuObjectPool`, whose `new` and `Free` replace five hand-written pools).
- The functions of a precompiled header stand behind the first walk and in front of the other ones, templates between:
  the shader units take `NuError` and the `VuVec` helpers from `nu2api/nu3d/shaderpch.h`, which the `Makefile` precompiles for
  them. How soon in the unit that place comes depends on how many inline functions the header and the unit hold.
- Within one instantiated class the members keep their declaration order, and only the members that something uses
  are written. Instantiations often have equal code that no call tells apart, so check a name against its place: an
  impossible sequence (`InsertAfter` before the constructor of the same list) means the names are swapped. The
  editor's `CSList` and `CSListLink` members gave the order of the list classes in the headers this way.

- A member of a class template that another file-level function uses first, such as `operator new`, no longer stands with the
  members that one of the template's own functions uses. `EdValueControl` showed this way that `EdIntControl` and
  `EdFloatControl` have an `operator new` of their own.
- The array constructor helper (`??_H`) stands where the front end first needs it, even when that is an inline constructor that
  nothing calls. `OccluderQuad` in `nuocclusion.h` stands for such a class: `pcbatman.cpp` and `Transporter.cpp` show it.
- The helpers of a header stand where the unit includes it. `nu3d_pc_includes.cpp` was put together from several source files,
  so two of its includes are in the middle of the file.

A function whose place contradicts its calls was written differently. When it stands in an earlier walk than a
function it calls, it has the code of that function written out (`NuTimeBarSlotLastValue`). When it stands in a
later walk although it calls nothing, it calls a helper that VC8 inlined (`NuStrIStr`). VC8 also writes such a helper on its own,
so do not invent one: look for a function with the same code further down in the retail unit.
`PC_POST_SHADOW_VECTOR::VectorLength` calls `NuVec::LengthSquared` this way, which also shows its base class.
Before you look for a cause, check that the address is a function at all: the last `ret 8` of a constructor in
`shader_parser.cpp` was once mapped as an empty function of its own.

The walks give the original source order back: cut the retail order where a walk ends and the classes start over,
then merge the pieces class by class. A function of a later walk belongs in front of a function it waits
for. In `edlevelall.cpp` five walks merged into one run of whole classes this way, and the few functions that then came
out too early named the calls that were missing: `ReadStream` calls `EditorSettings::Serialise`, and
`SplineKnot::Smooth` calls `DropPoint`, which calls `EdTerrRay`.

So a block of small members at the front of a unit gives the order of its class definitions: `edlevelall.cpp`
includes one header per group of classes for that reason. The copies of the
header helpers open a unit in the order of their headers: the small float and angle helpers, `NuFdiv`, then the
matrix helpers, then `VuVecSet`. `nu2api/numath/nuinline.h` holds them in that order, starting with the reporting
functions `NuError`, `NuWarning` and `NuDebugMsg`. Those are empty in the release build, so a call to one leaves
nothing in the code, not even its text, except that VC8 writes the empty function at the front of the unit.
`NuError(__FUNCTION__)` marks a place where the original reported something and the text is lost. A unit without the header
writes `SAGA_DEFINE_VUVEC_SET()` after its own copies of the others.

**A helper the original does not have.** A small function that our object emits and the original's code does not
contain was a macro or was written out there, since `/Gy /OPT:NOREF` keeps every compiled function (`StatusLerp`
in `gamestatus.cpp` was one). Such a function also moves all code after it. `config/candidate-only.json` lists the ones
that are left, next to the definitions the compiler makes itself.

**Link order.** The original was linked from the game's own objects, then a static library per engine module
(`nucore`, the cutscenes, `gameapi`, `legoapi`, `numath`, `nu3d`, network, `edtools`, `gamelib`, `nusound`, editor, `nuwin`),
the runtime, the stack allocator and the shader library. Our build does the same: `tools/decomp.py linkorder`
prints the objects for the program and the members of each library (`LIBRARIES`), and the Makefile searches the
libraries behind the system libraries, in Visual Studio's order. The linker takes a member when something first
needs it, so inside a library the order follows from which unit mentions a symbol first. A unit that is out of
order there usually has a function, a global or a reference that belongs to another unit: `glutils.c` of the
PlayStation 2 version is part of `nuwind.c` here, because nothing asks for it early enough, and `BinkGetRealtime` stood last in its import table until the file
around it was split at its second `VuVecSet` copy. The import tables follow the same rule and are equal to the original's.
The stack allocator and the shader library are the first of the libraries, but nothing asks for them until the others
are in; `nurain.c` and `nufmvtexture.c` belong to libraries that the linker has already passed. It takes all of them on its second round, so their code and the system libraries' import stubs stand behind the
runtime. A unit that the original
compiled on its own also shows in its constants: every C unit starts with a `"\n"` that nothing uses, so a second one inside a
unit's constants is where the next file starts (`numem.c`, `saveload.c` and `nufmvtexture.c` were found this way). Objects without
code of their own in the original are linked with the program. `decomp.py linkorder` also measures the result, the layout match and the share of identical bytes
([status.md](../mapping/status.md#what-the-readme-numbers-measure)). `match.py` scores the least similar copy of a COMDAT that
several objects emit, so a unit whose discarded copy differs can read as a loss although the linked code is
unchanged.

## Progress and open work

`python3 tools/decomp.py unitmap --progress` prints how many compilands have all their code in their target file,
how many are split or undetermined, and how many implemented functions are in their target file.

A move between compilands changes inlining, header-static copies, data and string order and COMDAT
placement, so every move is its own change: `tools/fix/unitize.py plan|apply ADDRESS` moves a range into its
target file in retail order, `tools/fix/unitize.py fixconfig` re-keys the config owners,
`tools/matching/unitscore.py` scores the objects involved, and `make proof` checks the exact set. Grep for a
file's old path before renaming it (the Makefile and a few tools name files).

Open:

- The split compilands (`--progress --verbose` lists them). Moves that lost an exact function and wait: `ResetPlayer` (needs
  `Player_StartPos` in view), `LoadPartFile` (after the `parts` split), `StreakBezierPointPrivate` (the
  pulses/streaks boundary), the register-ABI statics of `VertexDeclarations`, and C++ pieces of C compilands.
- Undetermined compilands: the network library (0x60dee0-0x617c10), the shader compiler and parser
  (0x7493e0, 0x74bae0), nusound3 PC (0x698fe0-0x69a180), input and options (0x6d3070, 0x6dafa0-0x6dbab0),
  0x401810, 0x458470, 0x4200c0 and 0x491b90.
- nucore and edtools have retail asserts that place one file in two ranges (`file-conflict`): either the
  unity nests includes or the block is several marker-free compilands.
- Which C++ compiland emitted the COMDAT inline members at 0x564310 (Fade), 0x580d50 (`NETMESSAGE`) and
  0x60ed30.
