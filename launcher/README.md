# Gauntlet Launcher

A launcher for the native PC versions of the Gauntlet games. Dark Legacy (this repository's PC port) is the first game;
Legends and Seven Sorrows have slots ready for when native builds exist. It is the same design as Honor Launcher
(the Medal of Honor: Frontline launcher), with its own look.

- Plain C, no .NET or browser. The UI is drawn in software (`src/gfx.c`) and shown in a Win32 window
  (`src/plat_win32.c`). Fonts: Inter and JetBrains Mono (SIL Open Font License, see `fonts/`).
- **No game art ships with it.** Its own look (the rune circle, the tome card, the emblem and the icon) is drawn in code.
  When a game's folder is set, the launcher pulls that game's art from the player's own game files into
  `gldata\art\<game>\` (`src/darklegacy.c`): the title screen (logo and background) and the eight heroes' portraits
  from the character select.
- Pages: Play, Controls, Set up, Game files, Log and Launcher. Controls writes `controls.ini` in the game folder
  (format in `CONTROLS.md`): which player uses the keyboard and which controller, and up to three keys or mouse
  buttons per input (including five actions that follow the in-game control style) and two controller buttons.
  Other settings pages (graphics, audio) come once the PC port
  reads settings of its own, so the launcher never shows a setting the game ignores.
- Play starts `GauntletDL.exe` in the game folder, with `-log` while the Log page's switch is on.
- Set up runs `setup\setup.ps1` beside the launcher (the game built on the player's PC from their own disc) and reads its
  progress lines: `[ 42%] text | time left`, problems as `error: text`. The setup also puts `SDL2.dll` (SDL2 2.32.10 win32-x86, from
  https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10-win32-x86.zip) beside
  `GauntletDL.exe`: the game reads non-Xbox controllers through it.

## Files next to the exe

    GauntletLauncher.exe
    Setup.cmd               the setup without the launcher
    setup\                  setup.ps1, gc_extract.py
    source\                 the game's source code (in a release; inside the repository the setup uses the repository)
    fonts\*.ttf
    gldata\gauntlet.ini     launcher settings: each game's folder, last game, text size, logs
    gldata\art\<game>\      art taken from your own game files

A game folder holds `GauntletDL.exe` and `game\files\` (the disc's files, with `check.txt`). If the launcher sits in a
game folder, or beside a `GauntletDL-Native` folder, it finds the game by itself.

## Building

- The release zip: `port\tools\package.ps1` (version: `port\version.txt`).
- Windows: `build.cmd [llvm-mingw folder]` (default: `%GDL_LLVM_MINGW%`, then the MOH kit's llvm-mingw) -> `dist\`.
- Linux test: `./build_linux_test.sh <game folder>` renders every page to `test_shots\` (a folder with
  `GauntletDL.exe`, `game\files\check.txt` and `game\files\Gauntlet\TITLE` and `SELECT` is enough).
- The icon: `python src\make_icon.py` writes `src\gauntlet.ico` (needs Pillow).

## Adding a game

Add an entry to `g_games[]` in `src/games.c`: title, theme colours, and two hooks: `find_install` (does a folder hold
the game?) and `extract_art` (write `bg.png`, `logo.png`, `tile.png`, `shot0..7.png` and `shots.ini`), and the exe's
name. Set `playable` to 1.
