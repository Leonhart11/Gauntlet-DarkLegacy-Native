# Native PC version

This folder holds the native PC version of the game: the game's own source, compiled for 32-bit Windows,
with a PC replacement for the Nintendo SDK. The GameCube build (`configure.py`, `ninja`) does not use
anything here and still has to end with `build/GUNE5D/main.dol: OK`.

- `build_pc.py`: builds `build/pc/gauntlet_dl.exe` with llvm-mingw (i686 target).
  `python port/build_pc.py --toolchain <llvm-mingw folder>` (or set `GDL_LLVM_MINGW`).
- `extract_static.py`: the three assets embedded in `main.dol` (static model, its animations, 8x8 font),
  from your own copy of the game, into `build/pc/include/assets/`. `build_pc.py` runs it.
- `include/`: headers the PC build finds before the repository's own: `pc_prelude.h` (included first in
  every file: the C library, CodeWarrior's PowerPC intrinsics, and renames that keep the game's own
  `rand`, `sprintf`, `sqrtf` and friends apart from the C library's) and `__va_arg.h` (the C library's
  `va_list`).
- `sdk/`: the PC version of the Nintendo SDK calls the game makes (GX, OS, DVD, PAD, AX/AR/AI, CARD,
  VI/DEMO, MTX) and the CodeWarrior runtime names it calls directly.
- `host/`: the program around the game: window and OpenGL graphics, controllers, settings and menus, co-op and online play.
- `assets/`: button prompt pictures, drawn by `tools/gen_prompt_art.py`, and the gauntlet mouse pointer, by `tools/gen_cursor_art.py`.
- `tools/package.ps1`: builds the release zip; `release/` holds its README and third-party notices, `version.txt` its version.

Changes to the game's source for the PC are behind `#ifdef PLATFORM_PC` (the PC build also defines
`NON_MATCHING`), so the GameCube build is unchanged. `include/types.h` defines `AT_ADDRESS(addr)` for
variables at fixed GameCube addresses, which the PC build keeps as plain variables.

The game is playable. See the main README for its features and status.
