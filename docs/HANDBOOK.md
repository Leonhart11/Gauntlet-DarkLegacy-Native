# Gauntlet Dark Legacy (GameCube) Decompilation: Project Handbook

This handbook is for people who want to work on this project. It explains how to make changes safely,
what is left to make the source pleasant to read, how to make it more faithful to the original, and how
the game engine works.

There is a companion document, [`AGENTS.md`](../AGENTS.md), with the same plan written for AI coding
agents: rules, commands and task specifications in a compact, checkable form.

All counts below were measured on the initial commit `eb3366bb1` (December 2026). They will shrink as
the work proceeds; the commands that produce them are in `AGENTS.md`, whose `Status:` lines record
what is already done.

---

## Contents

1. [Where the project stands](#1-where-the-project-stands)
2. [Working on the project](#2-working-on-the-project)
3. [Making it readable](#3-making-it-readable)
4. [A header for every module](#4-a-header-for-every-module)
5. [Making it faithful](#5-making-it-faithful)
6. [How the engine works](#6-how-the-engine-works)
7. [Suggested order of work](#7-suggested-order-of-work)

---

## 1. Where the project stands

The decompilation is **complete**: every one of the 275 source files is compiled and linked, all 2990
functions match, code and data are 100% linked, and the rebuilt `main.dol` is byte-for-byte identical to
the retail one. It builds on Linux and natively on Windows.

"Complete" here means *the bytes are right*. It does not yet mean *the source is pleasant to read*, or
that it looks like what the original developers wrote. Getting a function to compile to the exact same
machine code often takes tricks (compiler pragmas, dummy variables, odd casts) and leaves traces of how
the work was done. Sections 3 to 5 describe what is left.

## 2. Working on the project

### 2.1 The one rule

**Every change must keep `main.dol` byte-identical.** The build checks this for you: the last lines of
`ninja` must include

```
build/GUNE5D/main.dol: OK
```

If it prints `FAILED`, your change altered the machine code or data somewhere. Undo or rework it. There
are no exceptions for "harmless" changes: a renamed variable cannot change the output, but a changed
type, a reordered declaration or an added `const` sometimes does.

The only deliberate departure from this rule is the `NON_MATCHING` define (see 2.6), which is off by
default.

### 2.2 Setting up

You need Python 3, `ninja` and your own copy of the game.

1. Put the game's `main.dol` at `orig/GUNE5D/sys/main.dol`. Extract it from your disc image with Dolphin
   (right-click the game, *Properties*, *Filesystem*, extract `main.dol`) or with `dtk`. Never commit it.
2. Run `python configure.py`. The first build downloads the compilers and tools it needs into `build/`.
3. Run `ninja`.

On Linux the Windows-only compilers run through `wibo`, which `configure.py` downloads too. On Windows
they run directly.

### 2.3 The edit-build-check loop

1. Edit a file under `src/` or `include/`.
2. Run `ninja`. Only the files you touched are recompiled.
3. Check for `main.dol: OK`.
4. If it fails, find out which function changed. `objdiff` shows it: open the project folder in
   [objdiff](https://github.com/encounter/objdiff) (it reads `objdiff.json`) and look for any unit below 100%.
   The command-line report is in `build/GUNE5D/report.json`.

Two habits save a lot of time:

- **Change one thing at a time** and rebuild. A batch of fifty renames that breaks the hash is hard to
  bisect; five batches of ten are easy.
- **Read the compiler's warnings.** MWCC prints them only when a file is recompiled, so look at the
  output of the build that compiled your file.

### 2.4 Where things live

| Path | What it is |
|---|---|
| `src/code/game/`, `src/code/iop/`, `src/code/mb/`, `src/code/fakeps2/`, `src/shell3d/` | The game itself, one file per original source file, in the original source tree as the Xbox PDB records it: the game flat in `code/game`, the sound driver in `code/iop`, the model, blit and render layers in `code/mb` |
| `src/gc/` | GameCube-only files with no Xbox or PS2 counterpart (pads, sound voices, memory card, movies, embedded assets) |
| `src/dolphin/`, `src/MSL/`, `src/Runtime*`, `src/TRK_MINNOW_DOLPHIN/`, `src/zlib/` | Nintendo SDK, C library, C++ runtime, debugger stub, zlib |
| `include/code/...`, `include/gc/`, ... | One header per game source file, at the same path (see section 4) |
| `include/game/` | Record types shared by several game files (`atree.h`, `gamemode.h`, `worlddata.h`, ...) and `libc.h` |
| `include/dolphin/`, `include/*.h` | SDK, C library, runtime, debugger stub and zlib headers |
| `config/GUNE5D/symbols.txt` | Every symbol's name, address, size and type. The source of truth for names |
| `config/GUNE5D/splits.txt` | Which address ranges belong to which source file |
| `config/GUNE5D/config.yml` | Build tool settings, including assets extracted from the DOL and the `force_active` list |
| `configure.py` | The list of source files and the compiler version and flags for each |

### 2.5 Renaming things

Names live in two places that must agree: `config/GUNE5D/symbols.txt` and the source.

- **Functions and global data:** change the name in `symbols.txt` and every use in `src/` and
  `include/`. Use whole-word replacement, then look at the diff: the same spelling is sometimes a struct
  field, a parameter or a local in another file, and those must not change.
- **Check `config.yml`'s `force_active` list.** It names symbols the linker must keep. If you rename one
  of those and forget this list, the linker drops the object and the hash fails.
- **Static symbols with the same name** in different files are fine; mark them `scope:local` in
  `symbols.txt`.
- **Struct fields** can't be renamed by search and replace, because names like `unk_10` exist in many
  structs. Rename the field in its declaration and let the compiler errors lead you to each use.

When a name comes from evidence (the Xbox build's debug symbols, a debug string, an SDK), say so in the
commit message. When it is a guess, say that too.

### 2.6 Markers and switches

- **`GUESS`** in a comment marks something that reproduces the original bytes without being a certain
  recovery of the original source: an unreferenced buffer whose size is guessed, a helper whose real form
  is unknown, a guessed file name. Search for it with `grep -rn GUESS src`.
- **`NON_MATCHING`** is a preprocessor define for ports. Where the original code relies on undefined
  behaviour (so far, one uninitialised variable in `G3DAnalogToStickXY`), the `#ifdef NON_MATCHING` branch
  holds the safe version. The default build leaves it off so it still matches.
- **`ExceptionPPC.cpp`** uses dtk's `extab_padding` option for two bytes of uninitialised compiler
  padding. It is the one place where a build option, not source, produces bytes.

### 2.7 Where names come from

1. **The Xbox build's debug symbols.** The Xbox version of the game shipped with a program database
   that has real names for functions, globals, struct types and every struct field, grouped by original
   source file. A dump of it lives in the sibling repository at
   `gauntlet-dark-legacy-decompilation/research/xbox_symbols/` (not included here). The game code is the same; layouts differ
   only where the platforms differ (for example, the GameCube player record has 11 powerup slots where
   the Xbox one has 32).
2. **The sibling project** (`gauntlet-dark-legacy-decompilation`, not included here), an earlier
   decompilation of the same game. Its names are mostly right, but check them: some are known to be wrong.
3. **Debug strings** in the game, SDK documentation and public SDK decompilations.
4. **What the code does.** A derived name is fine if it is accurate. If nothing tells you what a field is
   for, leave it `unkXX`; a wrong name is worse than an honest unknown.

### 2.8 Using decomp.wtf

The project was built with [decomp.wtf](https://decomp.wtf), and its per-machine setup lives in
`.decomp.wtf.json`, which git ignores.
decomp.wtf keeps its own copy of every function's source in a database. If you edit files directly,
its copy goes stale; re-import or resync it before using decomp.wtf on those functions again. Plain
`ninja` and `objdiff` need none of this.

### 2.9 Commits

One logical change per commit, with the hash verified. The message says what changed and, for names,
where the evidence came from. Never commit anything from `orig/` or `build/`.

---

## 3. Making it readable

Most of these issues are leftovers from how the decompilation was done. For a long time each function
lived in its own file, compiled alone. Each such file had to declare everything it used and define its
own copy of every struct it touched, usually only the part it needed. When the files were later merged
into the original source files, those declarations and partial structs came along.

The table summarises the issues; each is described in detail below.

| # | Issue | How much | Fix effort |
|---|---|---|---|
| R1 | Declarations pasted into `.c` files | 4987 `extern` lines and 2980 bare prototypes (68 `extern` lines left) | Large (section 4) |
| R2 | Partial "view" structs | 176 types named `*View*`, 411 address-suffixed identifiers (done) | Large |
| R3 | Inline helpers with address names | 243 `fn_XXXXXXXX_…` names (done) | Medium |
| R4 | Raw byte-offset access | 151 casts like `*(s32 *)((u8 *)p + 0x40)`, 147 `M2C_FIELD` macros (done) | Medium |
| R5 | Leftover unknown names | 210 unknown field uses, 66 data labels (2 labels left) | Small, open-ended |
| R6 | Decompilation-history comments and banners | 528 process notes, 976 `/* ===== auto/… ===== */` banners (both now removed) | Small |
| R7 | Macro aliases and dead macros | 31 `#define` name aliases, `#define ASM asm` in 14 files (done) | Small |
| R8 | Padding arrays | 1119 `pad` arrays in structs and locals | Medium (overlaps F3) |

### R1. Declarations pasted into `.c` files

- **What:** instead of including a header, most game files declare the functions and globals they use
  themselves, as `extern` lines and prototypes at the top of the file. 88 of the 106 game source files
  have no header of their own.
- **How much:** 4987 `extern` lines and 2980 bare prototypes in game code. `camera.c` alone has 1082
  `extern` lines, `items.c` 536 and `player.c` 471. 551 names are declared in more than one file, and
  those copies do not always agree on types.
- **Why it matters:** if you change a function's parameters, the compiler will not tell you about the
  other files that declared it differently; they keep calling it the old way. Readers have to scroll past
  hundreds of declarations to reach the code, and cannot jump to a single authoritative declaration.
- **Fix:** section 4.
- **Status:** the module headers exist, and the C library, math and compiler intrinsics the game calls
  are declared once in `include/game/libc.h`. The Dolphin SDK, MSL, runtime, MetroTRK and zlib headers
  are real files under `include/` again (the library sources used to carry them pasted in, 73,000
  lines), `include/dolphin` declares every SDK function and global, and game code takes its SDK
  declarations from there. 68 `extern` lines are left; each has a comment saying why (C/C++ linkage
  blocks, globals used before their definition, linker symbols, one array whose size must stay
  unknown).

### R2. Partial "view" structs

- **What:** a struct type that describes only part of a real struct, or the real struct with different
  names, defined for one function. Examples: `PlayerGeoView`, `CameraView_8002E548`,
  `EffectView_Combat`. Recent naming passes replaced many with real types and gave the rest descriptive
  names, but they are still separate types.
- **How much:** 176 struct types with `View` in their name, and 411 identifiers in game code that still
  carry an address suffix, most of them view types.
- **Why it matters:** the same memory has two or more descriptions that can drift apart. A reader sees
  `PlayerHiddenView` and must work out that it is really the player record. Searching for every use of a
  field misses the views.
- **Fix:** for each view, find the real type it describes (offsets and the code that creates the object
  tell you), replace the view with the real type, and replace view-only accesses with the real field.
- **Status:** done. 158 view types became 7. The ones left are not partial: most describe a run of
  neighbouring variables that the original code reaches from the first one, and each has a comment.

### R3. Inline helpers with address names

- **What:** small `static inline` functions named after the address of the function they were
  factored out of, for example `fn_800697D0_ask` or `fn_8007B558_ask`. They exist because a piece of
  code had to be written as a separate inline function for the compiler to produce the same
  instructions.
- **How much:** 243 such names, most in `player.c` (58), `sfx.c` (54), `memcard.c` (27) and `items.c` (21).
- **Why it matters:** the name tells a reader nothing about what the helper does, and the address is
  meaningless once you are reading source.
- **Fix:** rename each after what it does (`memcard_ask_retry`, `player_confirm_prompt`). Where an Xbox
  function with the same body exists, use its name: on Xbox many of these were real functions that the
  GameCube compiler inlined.
- **Status:** done. Every helper has a name; where the body is a copy of a known Xbox function, it
  carries that name.

### R4. Raw byte-offset access

- **What:** reading a field by adding a byte offset to a pointer instead of using a struct, for example
  `*(f32 *)(arg0 + 0xDC)`, or through decompiler macros like `M2C_FIELD(p, s32 *, 0x40)`.
- **How much:** 151 raw offset dereferences (44 in `camera.c`) and 147 `M2C_*` macro uses.
- **Why it matters:** `+ 0xDC` says nothing; `player->grab_pos.x` says everything. Offset access also
  hides the code from searches for a field, and silently breaks if a struct ever changes.
- **Fix:** give the pointer its real type and use the field. This rarely changes code generation, but
  check: a different pointer type can change aliasing assumptions.
- **Status:** done. 8 raw dereferences and no `M2C_*` uses are left, each with a comment saying why:
  either the typed form changes the code or the type is not known yet. Along the way `Player` got its
  real animation-tree, `OBJGRP`, skin-effect and scene-node fields, and several private partial copies
  of shared structs were removed. Old comments claiming a typed pointer "changes codegen" were often
  wrong, so test them before trusting them.

### R5. Leftover unknown names

- **What:** fields still called `unk_XX`, `fXX` or `field_XX`, and data still called `lbl_XXXXXXXX`.
- **How much:** 210 unknown field uses (`pb_objregs.cpp` 71, `mb_blit.c` 40, `gpads.c` 28) and 66 data
  labels referenced from code. Most of the field unknowns are a PS2 register block with no Xbox
  counterpart, unused vector lanes and controller state.
- **Why it matters:** each one is a small gap in understanding. But a wrong name is worse than an honest
  unknown, so this is the place to stop when the evidence runs out.
- **Fix:** name what the evidence supports; leave the rest.
- **Status:** decompiler temporaries (`temp_rN`, `var_rN`, `spXX`) are all named, and the PS2 register
  block in `pb_objregs.cpp` took its field names from the Xbox `OBJECTINFO` struct. Parameters called
  `argN` went from about 6800 uses to 17, and names with an address suffix are gone. 31 `lbl_` labels are
  still referenced from code; they are only zeroed or written and have no Xbox counterpart. The
  remaining field unknowns belong to GameCube- or PS2-only structures and keep `unkXX` names.
  A third pass audited every name against the Xbox PDB and the unstripped PS2 executable (`SLUS_200.47`
  on the PS2 disc). About 60 functions turned out to carry a neighbour's or partner's name (for example
  the boot functions, each one step off, and `pbGetTime`/`pbGetCPUTime`); about 500 globals took their
  PS2 or Xbox names (`players`, `world_data`, `Cam`, ...); parameters and locals in well over 1,000
  functions took the PDB's names. Now 5 `lbl_` labels and 4 `argN` parameters are left.

### R6. Decompilation-history comments and banners

- **What:** comments about how a function was matched ("offsets VERIFIED against dtk-extracted
  enemy.o", "fnasm.py", "byte-matching", permuter notes), and `/* ===== auto/text_8009C378.c ===== */`
  banners marking where each former one-function file began.
- **How much:** about 528 process notes (`mb_particle.c` 107, `player.c` 83, `pmotion.c` 76) and 976
  banners.
- **Why it matters:** they describe the decompilation, not the game. They make files longer and push
  the useful comments out of view.
- **Fix:** delete the banners. Rewrite process notes as statements about the code, or delete them; keep
  any that explain a non-obvious matching constraint ("this local must stay `volatile`: …"), because the
  next person to touch the function needs that.
- **Status:** done. The banners are gone, and the process notes were deleted or rewritten when every
  comment in the game code was checked against the evidence (AGENTS.md C1).

### R7. Macro aliases and dead macros

- **What:** `#define` lines that give a second name to an existing symbol (`#define oldname newname`),
  left over from renames, and `#define ASM asm`, which nothing uses.
- **How much:** 31 alias defines (8 in `pmotion.c`, 8 in `dyngrid.c`) and 14 unused `ASM` defines. The
  `va_*` defines in `code/mb/vsprintf.c` map to compiler built-ins and are legitimate.
- **Why it matters:** an alias means a reader sees one name and the debugger another; searches miss it.
- **Fix:** replace each alias's uses with the real name and delete the define.
- **Status:** done. Five defines stay on purpose: three in `pb_window.c` that map C names to mangled
  C++ symbols, and `#define __abs abs` in `enemy.c` and `g3dpad.c`, which is the fallback for compilers
  other than MWCC rather than an alias.

### R8. Padding arrays

- **What:** arrays named `pad`, `_pad`, `unused` in structs and in function bodies.
- **How much:** 1119 in total, of which about 300 are locals inside function bodies.
- **Why it matters:** struct padding is often honest (the original had fields there that nothing on
  GameCube uses). Locals named `pad` are different: they are usually there only to make the stack frame
  the right size, which is a matching trick (see F3).
- **Fix:** for struct pads, name them when the Xbox struct says what they were. For local pads, see F3.

---

## 4. A header for every module

### 4.1 Goal

Every game source file `src/<dir>/<name>.c` gets a header `include/<dir>/<name>.h` that
declares, once, everything other files may use from it: its non-static functions and global variables,
with their real types. Struct types shared by several modules get one definition, in the header of the
module that owns them. Source files include the headers they need and stop declaring things themselves.

When it is done:

- Each function and global is declared exactly once, in its own module's header.
- No game `.c` file contains an `extern` declaration or a prototype for another file's function.
- Each struct is defined once.
- The DOL is still byte-identical.

### 4.2 Layout

```
include/
  types.h              shared basic types
  code/game/           action.h  anim.h  atree.h  camera.h  player.h  world.h  ...  (one per file in src/code/game)
  code/iop/            adstream.h  bank.h  buffile.h  dcs.h  err.h  intq.h  mempool.h
  code/mb/             mb_*.h  pb_*.h  ml_*.h  vsprintf.h
  code/fakeps2/        fakelib.h  vucode.h
  shell3d/  gc/
  game/                records shared by several files (atree.h, gamemode.h, leveldata.h, worlddata.h, ...), libc.h
  dolphin/ ...         SDK headers
```

The headers first sat in subsystem directories of this project's own (`include/game/world/camera.h`)
and moved with the sources when the source tree took the original layout.

### 4.3 What goes in a module header

- Prototypes of the module's non-static functions, with parameter names.
- `extern` declarations of its non-static globals, **with the exact type and array size the
  definition has** (see 4.5).
- The struct, enum and `#define` constants that are part of its interface.
- Nothing else: no static functions, no inline helpers used only by the module, no `#pragma`.

### 4.4 Which module owns a struct

The module that creates and frees the objects of that type, or the module whose Xbox source file the
struct is declared with. For example, `Player` belongs to `code/game/player.h`, `Critter` to
`code/game/critter.h`, `Camera` to `code/game/camera.h`, `Effect` to `code/game/sfx.h`. Basic types used everywhere
(vectors, matrices, `mbnode`) go in `include/game/types.h` or the layer's header (`mb/mbnode.h`).

### 4.5 Why this can break the match, and how to avoid it

Declarations change code generation in a few specific ways. Each step must be built and checked.

- **Small-data addressing.** MWCC places small globals (8 bytes or less) in the small data sections and
  reaches them through registers `r13` and `r2`. Whether a file uses that short form depends on the size
  the *declaration* says. `extern u8 sFlags[];` (unknown size) and `extern u8 sFlags[4];` produce
  different code. Always copy the size from the definition. The exception is a small array that other
  files address the long way: it must stay unsized in the header.
- **Prototypes versus no prototype.** A call to a function with no prototype passes `float` arguments as
  `double`. Some files may currently rely on a missing or different prototype; the header's prototype
  will expose it.
- **Disagreeing declarations.** When two files declare the same function differently, the header can
  only have one version. The other callers then need a cast at the call site, or the "wrong" copy turns
  out to be what the original did (for example, a function defined `void f()` and called with
  arguments).
- **Argument order.** The order of parameters decides the order in which a caller evaluates its
  arguments, even when the registers are the same. If callers disagree with a definition, the callers'
  order is the better evidence.
- **Missing parameters.** If callers pass more arguments than a function takes, the function probably
  has an unused parameter. Adding it makes the stack frame grow; an unused padding variable in the
  function then usually has to shrink by the same amount.
- **`const` and `volatile`.** Adding or removing them in a declaration can change code.
- **Inline functions.** A header must not make a function visible for inlining where it was not before.
  Keep `inline` bodies out of headers unless they were already shared.
- **C and C++.** Headers used by both `.c` and `.cpp` files need `extern "C"` guards.

### 4.6 How to do it, one module at a time

1. Pick a module. Collect every `extern` and prototype in the whole game tree that refers to a symbol it
   defines (the commands are in `AGENTS.md`).
2. Write the header from the *definitions* in the module, not from the copies elsewhere.
3. Make the module include its own header (this catches mismatches between header and definition).
4. In each other file, replace the copies with `#include`, one file at a time, building after each.
5. Where a file's copy disagreed, fix the call site, or leave a short comment where the original
   evidently called it a different way.
6. Commit per module.

Leaf modules first (those used by many, using few): `ps2/ml_*`, `sys/ml_mem`, `mb/*`, `pb/*`; then
`anim`, `audio`, `world`, `enemy`, `game`; `ui` and `gamemain` last.

**Status:** every module has been through this. (The last one, `bigape/g3dMath3D.cpp`, turned out to be
Xbox `vucode` and `fakelib` code and is now `code/fakeps2/vucode.c` and the head of `fakelib.c`.)
`AGENTS.md` (task H) lists what is left.

---

## 5. Making it faithful

A matching decompilation can produce the right bytes from source that the original developers would
not recognise. The goal of this part is source that is both matching and plausible: what a programmer
on the original team might actually have written, with the compiler settings they actually used.

| # | Issue | How much |
|---|---|---|
| F1 | Compiler pragmas inside game files | 1722 directive lines (plus 2107 `push`/`pop`); now 91 settings, all explained |
| F2 | Per-file compiler flag lists in `configure.py` | 23 different flag expressions for 106 game files |
| F3 | Stack-padding locals | about 300; 233 unused locals left by the compiler's count |
| F4 | `volatile` | 275 uses in game code, 76 inside function bodies, 37 casts (97 uses left) |
| F5 | Code shaped for the compiler | for example 28 `(void)` discards, 11 `do { } while (0)` blocks (34 discards left, all explained) |
| F6 | `GUESS` items | 17 lines in 13 files at the start, 80 at most; 0 now, settled with the Xbox PDB |
| F7 | Unknown file names and boundaries | done: `src/auto/` resolved (one merged, one is `code/game/stats.c`) |
| F8 | The `ExceptionPPC` padding bytes | 1 build option (settled) |

### F1. Compiler pragmas

- **What:** `#pragma` lines switch compiler settings for a stretch of code. The most common in game
  files are `optimize_for_size` (470 `on`, 237 `reset`), `exceptions on` (366), `opt_propagation` (107
  `off`), `scheduling` (110 in all), `opt_lifetimes`, `peephole`, `dont_inline`, `opt_common_subs`,
  `opt_strength_reduction`, `auto_inline` and `readonly_strings`. Seven `#pragma push` lines have no
  matching `pop` (1057 against 1050), which lets a setting leak into the code that follows. `sounds.c` (316 pragma lines),
  `player.c` (302), `registry.c` (213), `sfx.c` (211) and `camera.c` (197) have the most.
- **Why they are there:** most were added while matching single functions, each in its own file. When
  a function only matched with, say, `opt_propagation off`, that pragma went into its file and came
  along when the files were merged. Many are wrapped in `#pragma push`/`pop` around one function.
- **Why it matters:** the original developers almost certainly set optimisation per file in a makefile,
  not per function with pragmas. A pragma that is needed means the surrounding code is not yet what the
  original was (often the function body is subtly different and the pragma compensates). A pragma that
  is not needed is just noise. Both mislead readers into thinking the code was written that way.
- **How to fix, in three passes:**
  1. **Remove the ones that do nothing.** For each pragma (or each `push`/`pop` block), delete it,
     rebuild, and keep it deleted if the hash still matches. `exceptions on` in a C file and settings
     that equal the file's command-line flags are prime suspects. This pass is mechanical and safe.
  2. **Lift common settings to the file.** If every function in a file needs the same setting, it was
     probably the file's compiler flag. Move it to the file's flags in `configure.py` (F2).
  3. **Rework the rest.** For a pragma that only one function needs, try to find source for that
     function that matches without it: a different loop shape, declaration order, temporaries,
     expression order. Where no version without it is found, keep it with a comment that says so.
- **Status:** all three passes are done. Pragma lines went from 3829 to 257, to 243 after the F3
  work removed seven more, and to 211 once `fakelib.c` took `-Cpp_exceptions on` as a file flag
  instead of 12 per-function pragmas, and to 205 when padding work in `enemy.c` made three
  `opt_propagation off` pragmas unnecessary. A third round brought it to 102: `sfx.c` (72 lines)
  builds the same with one file-level `optimize_for_size on` and a single exception, `fakelib.c`'s
  pragmas changed nothing, and most `opt_propagation off`/`opt_lifetimes off` pragmas turned out to
  stand for an inline the PS2 build calls, a local the PDB does not list, or a hand-written library
  call (`sqrtf`, `atan2f`). Each setting
  left has a comment saying which function changes without it and how. Most are `optimize_for_size`,
  which decides whether a function saves registers with `stmw` or with separate stores, something
  source code cannot control. When checking an object by hand, ignore the `.line`/`.debug` sections
  (only `mb_blit.o` and `MoviePlayer.o` have them) and the numbering of anonymous `@N` labels: neither
  reaches `main.dol`.

### F2. Per-file compiler flags

- **What:** `configure.py` gives the 106 game files 23 different flag expressions. Many files have a
  long inline flag list (six distinct ones), others use `cflags_demo` with or without `-inline noauto`
  or `-inline auto,deferred`, a few use `cflags_base`, and `enemy.c` has its own `cflags_enemy`.
- **Why it matters:** the original build almost certainly used one or two sets for the whole game.
  Differences between sets are either real (a file really was built differently) or compensate for
  source that is not yet right.
- **Fix:** compare the sets, find the smallest number that still match, and record why any
  outlier needs its flags.

### F3. Stack-padding locals

- **What:** unused local variables or arrays (`u8 pad[0x10];`, `s32 unused;`) whose only purpose is to
  make the function's stack frame the size the original had.
- **How much:** about 300, most in `critter.c` (41), `enemy.c` (31), `ml_fmath.c` (20), `player.c` (19).
- **Why it matters:** the original code had real locals there: variables that were later optimised
  away, inlined functions' locals, or temporaries. A `pad` array is a placeholder for code we have not
  recovered.
- **Fix:** look for what the original locals were. Inlined helpers are the usual cause: when MWCC
  inlines a function, it keeps stack space for the inlined function's locals. Restoring the helper as a
  real inline function often removes the pad and recovers original structure at the same time.
- **Status:** about 106 padding locals removed and many more shrunk, plus 7 pragmas. Most pads turned
  out to be one of a few things: a group of scalars the original wrote as an array (`dx, dy, dz` as
  `d[3]`; MWCC keeps an array's stack slot even when its elements live in registers), the fourth
  element of a PS2 four-float vector (`f32 v[4]`), the locals of an inlined Xbox helper that has no
  GameCube symbol (`sinfyb`, `DynGridX`, `MBNewPolyNode`), or a parameter the callers pass but the
  definition had dropped. The compiler's unused-variable warning reported 300 unused locals
  after the first pass, 265 after the third, 247 after the fifth and 233 after the sixth (pads and real
  unused variables), most in `camera.c` and `enemy.c`. The sixth round found three more patterns: a
  vector the PS2 build stores to the stack and never reads was a dead local in the original (MWCC drops
  the stores but keeps the slot); where GC writes only x and z of a vector, the PS2 build often stores
  y as well; and one-line `atan2f`/`cosf` inlines take stack slots through their parameters. The third round used the Xbox PDB's list of each function's locals and the PS2
  build's function list to find the arrays and inlined helpers the pads stood for. A local still named `pad`,
  `unused`, `dummy` or `scratch` holds frame space that was tested and found necessary.

### F4. `volatile`

- **What:** `volatile` tells the compiler a value can change behind its back, so it must reload it
  every time. It is correct for hardware registers and data shared with interrupt handlers or threads.
  In matching work it is also used as a trick to force a load or store the compiler would otherwise
  remove.
- **How much:** 275 uses in game code; 76 are inside function bodies and 37 are casts such as
  `*(volatile s32 *)&x`. `camera.c` (41), `dcs_ps2.c` (21) and `mb_blit.c` (18) have the most.
- **Why it matters:** a `volatile` local or cast is almost never what the original programmer wrote.
  Each one marks code that is not yet the original.
- **Fix:** keep `volatile` on hardware registers, interrupt-shared and thread-shared data (audio driver
  state, frame-sync flags). For the rest, find the source form that produces the same load or store
  without it (often a different variable lifetime, or a value read through a global instead of a
  local copy).
- **Status:** `volatile` inside functions went from 101 to 68, with 97 uses in game code
  overall. Those kept are hardware registers, interrupt- or thread-shared state, and the result local
  of the inlined Newton square root (the C library's own idiom); each other one changes the code
  without it and says so. File-scope declarations are not reviewed yet.

### F5. Code shaped for the compiler

- **What:** constructs that exist to steer code generation: expressions computed and thrown away
  (`(void)x;`), `do { } while (0)` around plain statements, temporaries copied back and forth,
  comparisons whose result is ignored.
- **How much:** 28 `(void)` discards, 11 `do { } while (0)` blocks outside macros, plus an unknown
  number of subtler cases that only reading finds.
- **Why it matters:** same as F3 and F4: they stand in for original code we have not recovered.
- **Fix:** case by case, usually together with F1, F3 and F4 in the same function.
- **Status:** 33 `(void)` statements are left, each with a comment on what changes without it. The
  `do { } while (0)` blocks left are all macro bodies. A reading pass over all game code turned goto
  webs into switches, else-if chains and loops, and removed `register` keywords, alias variables,
  about 400 redundant casts and self-retyping macros, with every object identical. A second pass read the
  files the first had only searched (`mb_blit.c`, `pb_objregs.cpp`, `ml_fmath.c`, `dcs*.c`,
  `sysservice.c`) and rewrote `enemy.c`'s and `shop.c`'s gotos in the PS2 build's shapes. 85 gotos
  remain: most are natural (retry and exit paths), a few only compile to the original code that way so far.

### F6. `GUESS` items

- **What:** places marked `GUESS`. There were 17 at the start; checking every comment against the
  evidence (AGENTS.md C1) turned each statement that could not be proved into a `GUESS`, so there are
  now 75 in 41 files (`critter.c` 10, `dcs.c` 5, `dynobjgrid.c` 5). They cover unreferenced buffers
  with guessed sizes, unreferenced helpers kept for their string literals, guessed object placement and
  names, and parameters callers pass but nothing reads.
- **Why it matters:** each is an honest admission that the bytes match but the source is a
  reconstruction. The Xbox symbols can settle some (they list which functions and globals each
  original file had, and in what order).
- **Fix:** check each against the Xbox module lists; resolve or keep the marker.
- **Status:** done; no `GUESS` is left. The Xbox PDB (`shell3d.pdb`) gave the signatures, parameter
  and local names and the data names that settled most, and corrected several names that were wrong.
  Where nothing can settle a question (GameCube-only data, bodies of functions the linker dropped),
  the code now has a descriptive name and a comment that states only what is known.

### F7. File names and boundaries

- **What:** two units in `src/auto/` have no known file name, and several file names and splits are
  guesses (`staticdata.c`, `codec.cpp`, `mb_stats.c`).
- **Fix:** the Xbox `functions_by_module.txt` lists every original object file and its functions.
  Matching each GameCube unit's functions against it gives most file names directly.
- **Status:** done as far as the evidence goes. One `src/auto` unit was the tail of `options.c` and
  the head of `player.c` and has been merged; the other is `code/game/stats.c`. `staticdata.c` and
  `codec.cpp` have no Xbox counterpart, so their names stay descriptive. A second pass used the Xbox
  PDB's original source paths, file names the compiler left in the DOL (`MB_MAIN.CPP`,
  `MoviePlayer.cpp`, `__sinit_trigf_c`) and the alphabetical link order: `pb_attribute.c`,
  `pb_frame.c` and `pb_objregs.cpp` were split into the original `pb_*` modules, `pbutils.c` is
  `pb_utils.c`, a few functions and globals moved to the module that defined them, a data-only
  `code/game/menu.c` was added, and the SDK's debugger units carry their SDK library names. The
  source tree now has the original layout from the PDB's paths: the game in one flat `code/game`, the
  sound driver in `code/iop`, the render layers in `code/mb`; earlier commits use this project's old
  subsystem directories (`src/game/world/camera.c`).

### F8. The `ExceptionPPC` padding bytes

Two bytes of the C++ runtime's exception table come from a build option, because no compiler version
produces them from source. They are uninitialised compiler padding inside a catch block, not a linker
fill, so source cannot express them. Settled: the build option stays.

---

## 6. How the engine works

Gauntlet Dark Legacy was written for the PlayStation 2 and ported to the GameCube. The port kept the PS2
code and its data files almost unchanged and added thin layers that make the GameCube look enough like a
PS2 for that code to run. Knowing this explains most of what looks odd in the source: data files are
little-endian and byte-swapped on load, models are still PS2 vertex packets, and many functions are
called `sce…` (Sony's PS2 SDK) but do GameCube things.

Prefixes you will see everywhere:

| Prefix | Meaning |
|---|---|
| `ml*`, `ML*` | Midway's support library: memory, files, errors, text, timers, maths |
| `MB*`, `mb_*` | The model/blit layer: models, the scene graph, 2D sprites, particles, text |
| `MBOX_*` | The table of loaded models (in `mb_model.c`) |
| `pb*` | The render backend under MB, the only layer that talks to the GameCube GPU |
| `sce*` | PS2 SDK calls, emulated by `code/fakeps2/fakelib.c` |
| `G3D*`, `g3d*` | GameCube-side helpers: controllers, vector/matrix classes, audio voices |
| `dcs*` | The DCS sound driver, originally a PS2 I/O-processor module |

### 6.1 Start-up

`main()` in `code/game/main.c` does, in order:

1. `InitDolphinHardware()`: Nintendo's demo library sets up video, the GPU and one memory heap covering all of
   RAM; the game waits until it can open `check.txt` on the disc; audio hardware is initialised.
2. Controllers (`mbInitControlPads`, `padInit`).
3. `main_init()`: the game takes almost the whole heap for its own allocator (`InitMemHandler`),
   runs the leftover PS2 start-up (`init_psx2`, which "loads" PS2 driver modules that are now stubs but
   starts the real sound driver), sets up the model layer (`MBInit`), loads the **static** model and
   default font that are built into `main.dol`, and loads the sound bank table `audio/audatps2.rom`.
4. Shows the Sony splash screen, then frees it.
5. `game_init_once()`: controls, animation, audio, then options and fonts.
6. `game_init_data()`: loads data used everywhere (player data, player models, weapons, powerups and all
   fourteen world-description files), then starts attract mode.

### 6.2 The main loop

Each pass of the loop in `main()` is one frame:

| Step | Call | What it does |
|---|---|---|
| 1 | `pbPulseTime` | Read the clock |
| 2 | `ClockOncePerFrame` | Work out the frame's time step; handle pause |
| 3 | `PlayerControls` | Read controllers (through the PS2 pad shim down to `PADRead`) and handle the reset button |
| 4 | `ScreenSaver` | Idle screensaver; also advances background level loading |
| 5 | `DoOptions` | The pause and options menus |
| 6 | `AudioQueUpdate`, `AudioPoll` | Sound queue and the sound driver's tick |
| 7 | `DoLighting` | Scene lighting |
| 8 | `game_main` | The game itself: one big switch on the current game mode (6.3) |
| 9 | Camera update | The camera system for the current mode (gameplay, boss, menu, attract) |
| 10 | `UpdateCompass` | The on-screen compass |
| 11 | `MBEndFrame` | Show the previous frame, wait for the frame time, draw this frame (below) |
| 12 | `serve_io` | Read the next chunk of any file being loaded in the background |

`MBEndFrame()` (`code/mb/mb_main.cpp`) first presents the frame drawn last time, then waits until 34 ms have
passed since the previous frame. The game therefore runs at just under 30 frames per second. It then
walks the scene graph (`pbTreeTraverse` in `code/mb/pb_tree.cpp`) and sends drawing commands straight to the
GPU, which draws them while the CPU runs the next frame's game logic.

### 6.3 Game modes

The current state is `game_mode` (`include/game/gamemode.h`), with values taken from the Xbox build.
Attract modes have bit `0x8000` set (`MA_TITLESCREEN`, `MA_MOVIE`, `MA_CREDITS`, `MA_DEMO`, `MA_FLYBY`,
…), in-game modes bit `0x4000` (`MG_PLAYER_SELECT`, `MG_MAPSCREEN`, `MG_GAMEMOVIE`, `MG_PLAY`,
`MG_SHOP`, `MG_OVER`, `MG_STATS`, …).

`game_main()` (`code/game/gamemain.c`) handles the current mode, and functions named `init_*` switch to the
next one by setting `game_mode` and preparing it. A typical session flows:

```
attract (title movie, movies, title screen, flyby demos, credits)
  -> start pressed -> player select -> init_next_level
  -> MG_PLAY: world_update, do_items, do_enemies, enemy_update, do_players each frame
  -> level exit -> map screen (loads the next level meanwhile) -> next level
     (or game movie / shop / tower, depending on the exit and the boss)
  -> no players left -> game over -> attract
```

The fourteen worlds are listed in `worlddatas` (`code/game/gauntworld.c`): Castle, Mountain, Desert,
Forest, Temple, Hell, Town, Battle, Ice, Dream, Sky, Tower (the hub), Secret and a test world. A level is
identified by `(world << 8) | level`.

### 6.4 The layers

```
 game logic: game/  world/  enemy/  boss/  sfx/  ui/  shop/  sound/
     |   creates objects, sprites, particles, text
     v
 mb/   models (MBOX), scene graph (mbnode), blits, particles, fonts
     |   pbTreeTraverse walks the scene graph each frame
     v
 pb/   render backend: decodes model geometry, sets up textures and lighting
     |   GX calls
     v
 Nintendo SDK (dolphin/gx, dolphin/demo)
```

Only nine game files call the GPU directly: mostly `pb_objregs.cpp` (geometry), `pb_texture.c`,
`mb_blit.c` (2D sprites), `code/game/main.c` (start-up) and the movie player. Everything else goes through MB.

Underneath the game sit the PS2 compatibility pieces:

- **`code/fakeps2/fakelib.c`** implements the PS2 SDK calls the game still makes. File reads (`sceOpen`,
  `sceRead`) go to the DVD drive, one open file at a time; controller reads (`scePadRead`) build a PS2
  DualShock report from GameCube controller state; graphics-synchronisation and I/O-processor calls
  are empty stubs.
- **The DCS sound driver** ran on the PS2's I/O processor. On GameCube, `code/game/dcs_ps2.c` calls it
  directly (`IOPHandleAudioRequest`), and it streams samples into the GameCube's audio RAM and plays them on
  hardware voices.
- **Model geometry** is still in the PS2's packet format. `sDrawGeom` in `code/mb/pb_objregs.cpp` decodes it
  on the CPU, lights it, and sends triangle strips to the GPU one vertex at a time.

### 6.5 Memory

The game manages memory itself (`code/mb/ml_mem.c`):

- **Main allocator:** a simple "bump" allocator. `AllocMem` hands out memory from the bottom of one
  large block; nothing is freed individually.
- **Lock slots:** `LockMem(n)` remembers how much is in use, and `FreeUnlockedMem(n)` rewinds to that
  point, freeing everything allocated since in one go. The game uses three: slot 0 after start-up, slot 1
  after the always-loaded game data, slot 2 after the current level. Models, fonts and animations follow
  the same slots, so changing levels is "rewind to slot 1 and load".
- **Temporary memory:** `AllocHiMem` takes memory from the top of the block for short-lived buffers
  (sound samples on their way to audio RAM, movie frames), all released together.
- **Audio RAM** (16 MB) holds sound samples, managed by `code/iop/mempool.c`. Its top 3 MB doubles as a
  place to park game memory while saving to the memory card.

### 6.6 Files and loading

All game files are under `/gauntlet/` on the disc. `ml_mem.c` builds paths as `<dir>/<name>`, adding
`.ps2` when the name has no extension: `("levels/levelA1", "worlds")` becomes
`/gauntlet/levels/levelA1/worlds.ps2`. Files can be read in one go (`AllocFile`, `MLMReadFile`) or in the
background (`StartFileRead`), in which case `serve_io` reads one 32 KB chunk per frame.

**Levels.** At start-up the game loads all fourteen `wdata/<world>.wad` files, which describe every level
(names, enemy types, music, cameras, difficulty). Loading a level then:

1. `LoadGauntWorldStart` (`code/game/gauntworld.c`) reserves memory for the level's model and data and for its
   enemy types.
2. `LoadGauntWorldDone` is a small state machine advanced one step per frame by whichever screen is
   showing (map screen, title, player select, screensaver): load the level model, then `worlds.ps2`
   (geometry, collision, objects, items), then `anim.ps2`, then each enemy type's model and animations,
   then the scripted "critters" (bosses and big monsters).
3. `InitWorldInfo` and `GauntWorldInit` turn the loaded data into the live world.

So the next level usually loads while the map screen is up.

**Models.** A model is a directory holding `objects.ngc` (geometry and object tables) and `textures.ngc`
(texture pixels and palettes), plus `anim.ps2` if it is animated. `LoadModel` reads them, byte-swaps and
relocates them in place (`SetupModel` in `code/mb/mb_model.c`) and creates GPU texture objects. Up to 21 models
can be loaded. Objects are created by name: `MBOX_NewObject("NAME", …)` looks the name up in each model's
sorted object table and creates a scene-graph node that refers to it, so many nodes can share one model.
`MBOX_BGLoadModelStart`/`Done` do the same in the background, one model at a time.

**Textures** come from the models, in PS2 formats: 4-bit and 8-bit palettised and 16-bit colour. They are
converted to the GameCube's colour-index formats with a palette at load time, and palette memory on the
GPU is handed out per draw.

**Sounds.** `audio/audatps2.rom` lists sound groups, banks and sounds. Banks (`audio/<name>.vbk`) are
loaded through the DCS driver, which parses them and uploads each sample to audio RAM. Music and long
speech are streamed from `streams/<name>.ads` through a 256 KB ring buffer (`code/iop/adstream.c`).
`code/game/sounds.c` decides what plays when (level music, boss music, menu sounds).

**Movies** are AVI files in `vqmovies/`, compressed with a vector-quantisation codec. `PlayVQMovie`
(`gc/MoviePlayer.cpp`) plays one full-screen and returns when it ends or a button is pressed.

**Saves** go to one memory-card file holding a checksummed record marked `OKAY`: options, a directory of
eight save slots and the slots themselves (`code/game/memcard.c`). Card access runs on a separate thread
(`gc/cardutil.c`).

### 6.7 File formats

All files are little-endian (PS2 tool output) and are byte-swapped on load. Offsets inside files are
relative to the file or chunk start and are turned into pointers on load.

| File | Format | Code |
|---|---|---|
| `*.wad` and text `*.rom` | Container: offset and count of a table of contents, then 16-byte entries `{tag, offset, size, pad}` with four-letter tags | `MBSetupWad`, `MBGetFromWad` (`code/mb/ml_mem.c`) |
| `wdata/<world>.wad` | Chunks `WRLD`, `LEVL` (one 0x10C-byte `level_data` per level), `ENMY`, `CAMS`, `AUDS`, `SNDS`, `MAPS`, `BCAM` | `LoadWorldData` (`code/game/gauntworld.c`) |
| `pdata/<char>.wad` | Player data: `PDAT`, `SFXX`, `DAMG` | `LoadPdataFile` (`code/game/psfx.c`) |
| `critter/<name>.wad` | Scripted monsters: `SFXX`, `DAMG`, `MOVE`, `PTRN`, `NODE`, `DESC`, `TYPE`, `ADDA` | `critter.c` |
| `shpdata/shop.wad` | Shop items: `ITEM` | `ShopLoadData` (`code/game/shop.c`) |
| `text/*.rom` | Strings, string lists and font settings: `FONT`, `TEXT`, `TOFF`, `STRS`, `LOFF`, `LIST`, `DEFS`, `SDEF`, `LDEF` | `code/game/btext.c` |
| `objects.ngc` | 0xA0-byte model header (version `0xF00B000D`), then object (`ROMOBJECT`), texture (`ROMTEX`), name tables (`OBJDEF`, `TEXDEF`) and PS2 geometry packets | `code/mb/mb_model.c` |
| `textures.ngc` | Texture pixels, palettes before pixels | `code/mb/pb_texture.c` |
| `anim.ps2` | Animation trees, sequences, compressed keyframes, texture animations, particle templates | `code/game/atree.c`, `code/game/anim.c` |
| `worlds.ps2` | 0x78-byte header, world objects, collision triangles, a collision grid, items, locators, world animations | `code/game/world.c`, `code/game/worldcol.c` |
| `audio/audatps2.rom` | Sound groups, banks and sounds | `LoadAudioData` (`code/game/audio.c`) |
| `audio/*.vbk` | DCS sound bank (`VBNK`): call list, then samples, each with a `VAGp` header and GameCube ADPCM data | `code/iop/bank.c` |
| `streams/*.ads` | Stream header `SShd` and data `SSbd`, GameCube ADPCM per channel | `code/iop/adstream.c` |
| `vqmovies/*.avi` | AVI with 512-pixel-wide VQ-compressed video | `gc/MoviePlayer.cpp` |
| `fonts/*.fnt` | Font name and height, then 16-byte letter records `{letter, width, x, y}` | `font_init_desc` (`code/game/btext.c`) |
| Memory-card file | `SaveRecord`: checksum, `OKAY`, options, 8 player saves and a directory | `code/game/memcard.c` |

Three assets are built into `main.dol` and extracted from your copy at build time (`extract:` in
`config/GUNE5D/config.yml`, used by `gc/staticdata.c`):

- `gStaticModelData` (1.1 MB): the **static** model (`objects.ngc` and `textures.ngc` together), always
  loaded, with common art such as the plain white texture.
- `gStaticAnimData` (192 bytes): its `anim.ps2`, two texture animations.
- `gDefaultFontData` (1.5 KB): `font8x8.fnt`, so text can be shown before the file system is up.

The disc also holds files the code never names, for example `shpdata/errors.err`, `bakenglish.rom`
and tool leftovers in `audio/`.

---

## 7. Suggested order of work

Done so far: the history cleanups (R6, R7), module headers (section 4) and the SDK headers, views and offsets (R2, R4),
address-named helpers (R3), the pragma passes (F1), file names (F7), the `ExceptionPPC` question (F8)
and a check of every comment. What is left, roughly in order:

1. **Set up CI** so every change is checked against the hash. The build needs the original `main.dol`,
   which must never be public, so CI has to get it from a private source.
2. **The remaining padding locals** (F3), together with the pragmas whose functions also have a pad,
   and the near misses of F1 (`ObjectMenu`, `TextureMenu`, three camera functions).
3. **The last unknown names** (R5). Every unit with PS2 functions now follows the PS2 order; what is
   left are a few names the PS2 and Xbox builds cannot tell apart.

Each step is independent enough to be done by different people at the same time, as long as two
people are not editing the same file.
