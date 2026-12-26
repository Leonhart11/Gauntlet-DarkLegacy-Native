# Gauntlet: Dark Legacy, native PC version

This project preserves the GameCube version of Gauntlet: Dark Legacy and builds native Windows and Linux versions on top
of it, with quality of life improvements and modern multiplayer, while keeping the spirit of the original game.

It is a fork of [TechLovin's matching decompilation](https://github.com/TechLovin/gauntlet-dark-legacy-gune5d), which
turned the whole game back into C/C++ source code. The PC version is that source code compiled for Windows and Linux, not
an emulator.

**You need your own copy of the game** (GameCube, USA, Revision 1, disc ID `GUNE5D`). No game files are included here.

## Status

- **PC version: beta.** Get it from [Releases](https://github.com/Leonhart11/Gauntlet-DarkLegacy-Native/releases). Expect
  bugs.
- **Linux and Steam Deck: new in 1.0.0-beta5.** A native program, without Wine or Proton. Played on a Steam Deck so far.
- **Online play: early.** It works, but has had little testing between real homes.
- **Decompilation: complete.** The GameCube build still produces a `main.dol` identical to the original, byte for byte.

## What the PC version adds

**Picture**
- Windowed or fullscreen, widescreen 3D view, and render scale up to 400%
- Real frame rates from 30 to 240, or unlimited, with the game running at its original speed
- The camera trails the hero as in the original at every frame rate
- Anti-aliasing, texture filtering, VSync, UI scale, brightness, contrast, saturation and gamma

**Controls**
- Keyboard and mouse, with the hero facing the pointer or the direction of movement
- Xbox, PlayStation, Switch Pro and most other controllers, with rumble
- Button mapping with pictures of your controller or keyboard in the game and in the launcher, with a small window to try
  your buttons in, and button prompts that match your device and your own keys
- Mouse support in the menus, including volume bars you can drag, with a gauntlet pointer in your hero's color and a choice
  of four finishes
- Players join with Start on any free device, also from the tower's pages and in the middle of a level, and can change device
  from the pause menu

**Co-op for up to 8 players**, on one PC, online or mixed
- Four new hero colors anyone can pick: teal, purple, orange and white. The narrator says their names too
- When a hero finds a crystal, claw or rune, every hero who gets credit for it sees their own count
- Special items: a bar of twelve slots that turns above your panel, or the same slots as a grid you steer with the D-pad (A uses,
  B closes), or the original. Both hide when you stop. Each player picks one for the keyboard and one for the controller in Controls, and can
  keep slots for the items they choose (Bar Slots or Grid Slots)
- When a hero waits at a level's exit, the others can press Close Items (F, or D-pad down) to teleport beside it. Not in boss
  fights or bonus levels

Each of these can be switched off:
- Party Cameras: in local co-op, a hero who walks away from the group gets their own window instead of being stopped at
  the edge of the screen
- Player Markers: arrows point to heroes who are out of view
- Hero Collision: switch it off and heroes walk through each other
- Veteran Mode: more heroes bring stronger enemies and better rewards
- Revive, Shared Loot and Shared XP: optional rules, off by default
- Friendly Fire, the original's Multiplayer Mode (off, shots stun other heroes, or shots hurt them), is on the same page, and online
  everyone follows the host's choice

**Online co-op**
- Host a match, browse open matches, quick join, or join with an invite code or address
- Optional passwords, a waiting room where friends say when they are ready, and muting or removing players
- A text chat from the waiting room into the game: Tab opens it, Enter sends, and it fades out again. While it is open,
  drag it anywhere and pull its corner to resize it
- Levels start once everyone has loaded, and everyone goes into bonus levels and comes back together
- You hear the players near you, and they fade out with distance
- Movies between the levels start and end together; more than half of the heroes must press a button to skip one
- Matches run directly between the players' PCs. A small lobby service only helps them find each other, and the game tries
  to connect through home routers without port forwarding. Some connections will not get through yet
- The lobby counts how many joins connect and how many get no answer, to decide whether a relay is needed. It keeps only
  those two numbers per day and game version, nothing about players or matches

**Launcher**
- Builds the game from your own disc and starts it
- Has the game's own settings: controls, audio, graphics, co-op rules and game options
- Updates itself and the game from this repository's releases. It looks for a new version when it starts and installs one only
  when you ask

## Planned

- A relay for online connections that can't be made directly

## Installing on Windows

You need 64-bit Windows 10 or 11, a graphics card with OpenGL 3.3, about 2.5 GB of free space and your own disc (USA,
Revision 1) as a `.iso`, `.gcm` or `.ciso` image, or as an extracted folder. Convert `.rvz` and `.gcz` to ISO in Dolphin
first.

1. Download the zip from [Releases](https://github.com/Leonhart11/Gauntlet-DarkLegacy-Native/releases) and unpack all of
   it into a folder of its own.
2. Start `GauntletLauncher.exe`. Windows may warn about it because it is not signed.
3. On **Set up**, choose your disc and press **START SETUP**. It downloads a compiler once and builds the game on your PC.
4. Press **PLAY**.

When a new version is out, press the **Get** button at the bottom left of the launcher. It updates itself and rebuilds the game,
and keeps your saves and settings.

Share the release zip, never the game folder it makes: that contains data from your disc.

## Installing on Linux and the Steam Deck

You need a 64-bit Intel or AMD PC with OpenGL 3.3 and SDL2, or a Steam Deck, about 1.5 GB of free space and your own disc (USA,
Revision 1) as a `.iso`, `.gcm` or `.ciso` image.

1. Download `GauntletDL-Native-v<version>-linux-x64.tar.gz` from
   [Releases](https://github.com/Leonhart11/Gauntlet-DarkLegacy-Native/releases) and extract it into a folder of its own. On a
   Steam Deck, do this in Desktop Mode.
2. Start `GauntletLauncher`. On **Set up**, press **START SETUP**. It looks for your disc image by itself.
3. Press **PLAY**.

To play in Gaming Mode, right-click `GauntletLauncher` and choose Add to Steam. The file that ends in `-no-launcher` holds only the
game: start `gauntlet_dl`, and it finds your disc image itself. `README.txt` in each download has the details.

## Optional HD art

A separate, fan-made download on the Internet Archive replaces the interface's letters, symbols, menu frames, level maps and
loading pictures with sharper copies: [HD Interface Art](https://archive.org/details/gauntlet-dl-native-hd-assets-v-1.0).
The game works without it. The art isn't in this repository or its releases, because it is made from the original game's
pictures.

**1.0.0-beta4 or newer:** open **HD Extras** in the launcher and press **Download** (83 MB). The page also checks the files, switches
the art on and off, and lets you keep it in another folder.

By hand: close the game and unpack the download. The game folder below is the one that holds `GauntletDL.exe`, normally
`GauntletDL-Native` beside the launcher.

- **1.0.0-beta2 or newer:** put the whole `HD Assets` folder into the game folder.
- **1.0.0-beta1:** copy the seven `.pak` files from inside `HD Assets` into the game folder, right beside `GauntletDL.exe`.

**HD Interface** in the graphics options switches the art on and off. To remove it, delete the folder or those files. Launcher
updates leave them in place.

## Building the PC version from the repository

You need 64-bit Windows, [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) and your own disc as a `.iso`,
`.gcm` or `.ciso` image, or as an extracted folder.

1. Build the launcher: `launcher\build.cmd <llvm-mingw folder>`.
2. Run `launcher\dist\GauntletLauncher.exe`, open **Set up** and choose your disc. It extracts the disc, downloads the
   tools it needs, and compiles the game.

Do not share the game you build: it contains data from your disc.

To compile only the program while working on the code, put your `main.dol` in place as described in
[Building the GameCube version](#building-the-gamecube-version), then run
`python port/build_pc.py --toolchain <llvm-mingw folder>`. Changes to the game's source for the PC stay behind
`#ifdef PLATFORM_PC`, so the GameCube build still matches.

- The Linux version is built on Linux from the same source: `python3 port/tools/unix_sysroot.py <folder>` once, then
  `python3 port/tools/package_linux.py --sysroot <folder>` builds it and makes both downloads.
- `port\tools\package.ps1 -Llvm <llvm-mingw folder>` builds the release zip. The launcher's updates need the release's tag to be
  `v` plus `port/version.txt`, and the zip published as it is, under its own name. Never replace a published zip: raise the
  version instead.
- `port/`: the PC replacement for the GameCube's SDK, plus graphics, input, co-op and online play
- `launcher/`: the launcher and the setup ([controls file format](launcher/CONTROLS.md))

## The decompilation

[![Progress](https://bytematch.dev/TechLovin/gauntlet-dark-legacy-gune5d.svg)](https://bytematch.dev/TechLovin/gauntlet-dark-legacy-gune5d)

A matching decompilation of the GameCube version (USA, Revision 1) by TechLovin, built with
[decomp.wtf](https://decomp.wtf) on [dtk-template](https://github.com/encounter/dtk-template), the layout GameCube and
Wii decomps use. Every build rebuilds `main.dol` from C/C++ source and checks it against your copy of the game, byte for
byte. All 275 units are linked and all 2990 functions match; code and data are 100% linked.

### Working on it

- [`docs/HANDBOOK.md`](docs/HANDBOOK.md): how to make changes safely, what is left to make the source
  readable and faithful, and how the game engine works.
- [`AGENTS.md`](AGENTS.md): the same plan for AI coding agents, as rules, task specifications and commands.

### Building the GameCube version

1. Put your own copy of the game in `orig/GUNE5D/` (never commit it). The build only reads
   `orig/GUNE5D/sys/main.dol`; extract it from your disc image with `dtk` or Dolphin.
2. `python configure.py` (downloads the tools it needs), then `ninja`.
3. The build ends with `build/GUNE5D/main.dol: OK` when the result matches `config/GUNE5D/build.sha1`.

Three assets embedded in `main.dol` (the "static" model, its animation set and the default font) are extracted
from your copy at build time (`extract:` in `config/GUNE5D/config.yml`) and included by
`src/gc/staticdata.c`; they are not in the repository.

### Progress

The badge above follows the original project and is from [ByteMatch](https://bytematch.dev/TechLovin/gauntlet-dark-legacy-gune5d), which reads
objdiff's `build/GUNE5D/report.json`. CI cannot build it without the original `main.dol`, so its maintainer uploads
it after pushing: `BYTEMATCH_TOKEN=bm_... python3 tools/upload_report.py` (builds the report with `ninja`, checks
that the commit is on `origin/main`, then uploads; `--dry-run` does the checks only).

### Compilers

Each library uses the CodeWarrior version its original was built with (`mw_version` per object in
`configure.py`): the game and the C/C++ runtime use GC/1.2.5, the Dolphin SDK GC/1.2.5n, and MetroTRK GC/1.1p1.
The linker is GC/1.2.5.

### Layout

The game sources follow the original source tree, as the Xbox build's PDB records it (`c:\proj\gauntlet\...`),
one file per original translation unit:

- `src/code/game/`: the game (flat, as the original `code\game`)
- `src/code/iop/`: the sound driver that ran on the PS2's I/O processor (`code\iop`)
- `src/code/mb/`: the model, blit and render layers (`mb_*`, `pb_*`), the `ml_*` support library and `vsprintf`
- `src/code/fakeps2/fakelib.c` and `vucode.c`, `src/shell3d/gcontrolpads.c`: the PS2 API and VU math shims and
  the GameCube helper layers, where the PDB has them
- `src/gc/`: GameCube-only units with no Xbox or PS2 counterpart (pads, sound voices, memory card, movies,
  embedded assets); the directory is this project's
- `src/dolphin/`, `src/MSL/`, `src/Runtime.PPCEABI.H/`, `src/TRK_MINNOW_DOLPHIN/`, `src/zlib/`: SDK and libraries
- `include/`: one header per game unit at the same path (`include/code/game/player.h`), records shared by
  several units in `include/game/`, and the SDK and library headers
- `config/GUNE5D/`: splits, symbols and build config for `dtk`

### Notes

- A few constructs reproduce the original bytes without being certain recoveries of the original source; they
  are marked `GUESS` in the source and in the commit messages (`git log --grep=GUESS`).
- `Runtime.PPCEABI.H/ExceptionPPC.cpp` uses dtk's `extab_padding` option: two bytes of uninitialized compiler
  padding in its exception table are `01 05` in the retail DOL, and no compiler version emits them on its own.
- Define `NON_MATCHING` (e.g. add `-DNON_MATCHING` to a port's compiler flags) to fix spots where the original
  code relies on undefined behaviour, such as an uninitialized variable in `G3DAnalogToStickXY`; the default
  build leaves them as the original compiled them.
- `objdiff` scores data below 100% in some units because its labels for compiler-generated objects (strings,
  pools) differ from the original's; the linked bytes are identical.

## Credits and license

- [TechLovin](https://github.com/TechLovin) for the decompilation this project is built on.
- The repository is under [CC0 1.0](LICENSE). The launcher's fonts (Inter and JetBrains Mono) are under the SIL Open Font
  License, in `launcher/fonts/`, and the stb libraries carry their own terms in `launcher/third_party/`.
- That license does not cover Gauntlet: Dark Legacy itself, which belongs to its owners. This is an unofficial fan project
  and is not affiliated with them.
