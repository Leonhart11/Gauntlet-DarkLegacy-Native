# Native PC version

This folder holds the native PC version of the game: the game's own source, compiled for 64-bit Windows,
with a PC replacement for the Nintendo SDK. The GameCube build (`configure.py`, `ninja`) does not use
anything here and still has to end with `build/GUNE5D/main.dol: OK`.

- `build_pc.py`: builds `build/pc/gauntlet_dl.exe` with llvm-mingw (x86_64 target): a true 64-bit program,
  whose stored pointers take 8 bytes (`PC_PTR8`). Two older programs are kept as a fallback: `--pointers 4` (64-bit with stored
  pointers of 4 bytes, `build/pc4`) and `--bits 32` (`build/pc32`). Files, saves and online messages are the same in all three.
  `python port/build_pc.py --toolchain <llvm-mingw folder>` (or set `GDL_LLVM_MINGW`).
- `build_unix.py`: builds the same source as a native Linux program, `build/linux/gauntlet_dl` (clang and lld, libsdl2-dev). `unix/`
  replaces the Windows functions the port uses with SDL2 and POSIX ones, so `src/`, `host/` and `sdk/` stay the same for both. This
  program holds nothing from the disc: it copies the player's own disc image into `game/` at its first start. For a program that also
  runs on older systems (Steam Deck): `python3 port/tools/unix_sysroot.py <folder>`, then `build_unix.py --sysroot <folder>`.
  To give away: `gauntlet_dl`, `prompts.png`, `Inter-Bold.ttf`, its license and `release/README-LINUX.txt`.
- New code must not put a pointer in a `u32` or `s32`: it takes 8 bytes. Use a pointer type, or `uptr`/`sptr` (`include/types.h`).
- `host/native.c`, `include/pc_native.h`: 8-byte copies of the disc's records that hold pointers.
- `ptr32.py`: orders the game's variables for the true 64-bit program, and holds the source passes for `--pointers 4`, where every
  pointer the game stores takes 4 bytes. For that one, files in `port/` that share a pointer to a pointer with the game write
  `P32` there by hand (`T* P32* x`).
- `host/lowmem.c`: for `--pointers 4` only, memory below 2 GB, for all the game can point at: what `port/` or new game code allocates for the game comes
  from `low_alloc`, not `malloc`, and threads that run its code from `low_thread`. A pointer that doesn't fit stops the game with
  its place in the source, also in `gdl_memory.txt` beside the program, which shows where the memory is.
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
- `tools/check.py`: the regression test, one command that ends with PASS or FAIL: `python port/tools/check.py`. It builds
  every version and plays the introduction, a new and a loaded hero, three levels and a boss without window, sound or
  graphics driver, on made-up game files (`tools/check_data.py`). On Linux (through Wine) it also compares the game with
  the older 64-bit version and with the native Linux one, and plays them online with each other. `--game <folder>` adds runs with your own game files. It doesn't cover
  the picture, sound, movies, real controllers or a real internet line.
- `tools/package.ps1`: builds the release zip; `release/` holds its README and third-party notices, `version.txt` its version.

Changes to the game's source for the PC are behind `#ifdef PLATFORM_PC` (the PC build also defines
`NON_MATCHING`), so the GameCube build is unchanged. `include/types.h` defines `AT_ADDRESS(addr)` for
variables at fixed GameCube addresses, which the PC build keeps as plain variables.

The game is playable. See the main README for its features and status.
