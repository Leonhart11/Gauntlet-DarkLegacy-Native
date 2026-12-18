# Gauntlet - Dark Legacy (GUNE5D) decompilation

[![Progress](https://bytematch.dev/TechLovin/gauntlet-dark-legacy-gune5d.svg)](https://bytematch.dev/TechLovin/gauntlet-dark-legacy-gune5d)

A matching decompilation of the GameCube version of Gauntlet - Dark Legacy (USA, Revision 1), built with
[decomp.wtf](https://decomp.wtf) on [dtk-template](https://github.com/encounter/dtk-template), the layout
GameCube and Wii decomps use. Every build rebuilds `main.dol` from C/C++ source and checks it against your
copy of the game, byte for byte.

## Status

Complete: all 275 units are linked and all 2990 functions match. Code and data are 100% linked, and the
rebuilt `main.dol` is identical to the original. It is a base for ports and mods.

## Working on it

- [`docs/HANDBOOK.md`](docs/HANDBOOK.md): how to make changes safely, what is left to make the source
  readable and faithful, and how the game engine works.
- [`AGENTS.md`](AGENTS.md): the same plan for AI coding agents, as rules, task specifications and commands.

## Building

1. Put your own copy of the game in `orig/GUNE5D/` (never commit it). The build only reads
   `orig/GUNE5D/sys/main.dol`; extract it from your disc image with `dtk` or Dolphin.
2. `python configure.py` (downloads the tools it needs), then `ninja`.
3. The build ends with `build/GUNE5D/main.dol: OK` when the result matches `config/GUNE5D/build.sha1`.

Three assets embedded in `main.dol` (the "static" model, its animation set and the default font) are extracted
from your copy at build time (`extract:` in `config/GUNE5D/config.yml`) and included by
`src/gc/staticdata.c`; they are not in the repository.

## Progress

The badge above is from [ByteMatch](https://bytematch.dev/TechLovin/gauntlet-dark-legacy-gune5d), which reads
objdiff's `build/GUNE5D/report.json`. CI cannot build it without the original `main.dol`, so the maintainer uploads
it after pushing: `BYTEMATCH_TOKEN=bm_... python3 tools/upload_report.py` (builds the report with `ninja`, checks
that the commit is on `origin/main`, then uploads; `--dry-run` does the checks only).

## Compilers

Each library uses the CodeWarrior version its original was built with (`mw_version` per object in
`configure.py`): the game and the C/C++ runtime use GC/1.2.5, the Dolphin SDK GC/1.2.5n, and MetroTRK GC/1.1p1.
The linker is GC/1.2.5.

## Layout

The game sources follow the original source tree, as the Xbox build's PDB records it (`c:\proj\gauntlet\...`),
one file per original translation unit:

- `src/code/game/`: the game (flat, as the original `code\game`)
- `src/code/iop/`: the sound driver that ran on the PS2's I/O processor (`code\iop`)
- `src/code/mb/`: the model, blit and render layers (`mb_*`, `pb_*`), the `ml_*` support library and `vsprintf`
- `src/code/fakeps2/fakelib.c`, `src/bigape/g3dMath3D.cpp`, `src/shell3d/gcontrolpads.c`: the PS2 API shims and
  the GameCube helper layers, where the PDB has them
- `src/gc/`: GameCube-only units with no Xbox or PS2 counterpart (pads, sound voices, memory card, movies,
  embedded assets); the directory is this project's
- `src/dolphin/`, `src/MSL/`, `src/Runtime.PPCEABI.H/`, `src/TRK_MINNOW_DOLPHIN/`, `src/zlib/`: SDK and libraries
- `include/`: one header per game unit at the same path (`include/code/game/player.h`), records shared by
  several units in `include/game/`, and the SDK and library headers
- `config/GUNE5D/`: splits, symbols and build config for `dtk`

## Notes

- A few constructs reproduce the original bytes without being certain recoveries of the original source; they
  are marked `GUESS` in the source and in the commit messages (`git log --grep=GUESS`).
- `Runtime.PPCEABI.H/ExceptionPPC.cpp` uses dtk's `extab_padding` option: two bytes of uninitialized compiler
  padding in its exception table are `01 05` in the retail DOL, and no compiler version emits them on its own.
- Define `NON_MATCHING` (e.g. add `-DNON_MATCHING` to a port's compiler flags) to fix spots where the original
  code relies on undefined behaviour, such as an uninitialized variable in `G3DAnalogToStickXY`; the default
  build leaves them as the original compiled them.
- `objdiff` scores data below 100% in some units because its labels for compiler-generated objects (strings,
  pools) differ from the original's; the linked bytes are identical.
