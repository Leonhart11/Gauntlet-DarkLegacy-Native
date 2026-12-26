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
- Pages: Play, Controls, Audio, Graphics, Coop Rules, Game Options, HD Extras (the game's own settings: game.ini, graphics.ini and
  coop.ini, formats in port/host/settings.h and coop.h), Set up, Save files, Log and Launcher. The sidebar is the selected game's: a planned game has only Play and Launcher. Controls writes `controls.ini` in the game folder
  (format in `CONTROLS.md`): which player uses the keyboard and which controller, and up to three keys or mouse
  buttons per input (including the five attack actions) and two controller buttons. Its "Bind Controls" screen has the
  pictures and the game itself in a small window (`src/trywin.c`, and `plat_try_*` in each plat_ file).
- Play starts `GauntletDL.exe` in the game folder, with `-log` while the Log page's switch is on.
- Set up runs `setup\setup.ps1` beside the launcher (the game built on the player's PC from their own disc) and reads its
  progress lines: `[ 42%] text | time left`, problems as `error: text`. The page's one game
  folder is both where the setup builds and where Play looks for the game; choosing a folder that already holds a game uses it
  at once. The launcher takes its art from the game again when the folder changes and when a build ends. The setup also puts `SDL2.dll` (SDL2 2.32.10 win32-x64, from
  https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10-win32-x64.zip) beside
  `GauntletDL.exe`: the game reads non-Xbox controllers through it.

- HD Extras (`src/hdpack.c`): the HD interface art, a separate download that is never in the repository or a release. The page has
  its switch (`SharpText` in graphics.ini, the game's own HD Interface line), its folder (`HDAssetsFolder` there; empty: `HD Assets`
  in the game folder), a check of the files against the SHA-256 list in `hdpack.c` (remembered in `gldata\hdart-check.txt`, so
  unchanged files are read once) and the download from the Internet Archive. Changed files only give a warning. The download is
  unpacked in `.download` inside the folder and renamed into place when everything matches. A new version of the art needs a new
  address, sizes and checksums at the top of `hdpack.c`.
- Save files (`src/saves.c`): the heroes in the game's `save\heroes` folder (the format is at the top of `saves.c`), backups and
  restoring. A backup is a folder in `save\backups` named by its date, with plain copies of the heroes and their button mappings.
  A hero deleted in the game (hero pick, Load, X) is moved to such a folder too, "... deleted", and can be restored from it.
  "Back up all" also keeps the settings: controls, graphics, game, coop and online.ini, the original game's options and the launcher's own
  settings without its folders (`launcher.ini` in the backup). An empty file there: there was none, so restoring removes the one there now.
  Backups without settings, from before, restore only heroes. New settings files or launcher settings: add them to the lists in `saves.c`.
  A restore first copies what it replaces to a `... replaced` folder there, puts a hero whose number another hero has by now
  under a free number, and is refused while the game runs. Changes to the save format in the game need the same change here.
- Music (`src/music.c`): a player at the bottom of the sidebar: song name, back, play/pause, next, mute, volume. A random song starts
  when the launcher opens or a game is picked (off with "Play music" on the Launcher page); every song plays once before one
  comes again. It fades out while the game runs and goes on afterwards. The songs are read from the player's own game files
  (`gdl_songs` in `src/darklegacy.c`: a song is a level's music, named by the game's own level list) and never ship with the
  launcher. Volume, mute and the switch are `[Music]` in gauntlet.ini.
- Updates (`setup\update.ps1`): at its start and from the sidebar button the launcher asks GitHub for the project's releases
  (pre-releases count, unless this version is a finished one) and offers the highest version. The zip must match GitHub's
  SHA-256; then each top-level file and folder of the release is swapped by renaming, with the old ones in `update\old\`.
  A swap that fails is taken back at once, one that is cut off is taken back at the next start (`update\swap.txt`). The new
  launcher then starts and runs the setup, which rebuilds the game; the old `GauntletDL.exe` stays until the new one is
  built. The release's tag must be `v<port/version.txt>` and its zip the name `package.ps1` gives it.

## Files next to the exe

    GauntletLauncher.exe
    Setup.cmd               the setup without the launcher
    setup\                  setup.ps1, update.ps1, gc_extract.py
    update\                 made by an update: the old version's files, until the next one
    source\                 the game's source code (in a release; inside the repository the setup uses the repository)
    fonts\*.ttf
    gldata\gauntlet.ini     launcher settings: each game's folder, last game, text size, logs
    gldata\hdart-check.txt  checksums of the HD art files already read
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
name. Set `playable` to 1. For music in the sidebar add three more: `songs` (list them), `song_seconds` (length) and `song_load`
(one file as 16-bit samples); without them there is no player for that game.
