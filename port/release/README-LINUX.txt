Gauntlet: Dark Legacy, native Linux version without the launcher
================================================================

A real Linux program: no Wine, no Proton, no emulator. No game files are included.

You need your own Gauntlet: Dark Legacy disc for GameCube, USA, Revision 1 (GUNE5D), as an .iso, .gcm or .ciso image.
Convert .rvz and .gcz files to ISO in Dolphin first. Other versions of the disc are refused. About 1.5 GB of free space.


STEAM DECK
1. Hold the power button and choose Switch to Desktop.
2. Copy this archive and your disc image to the Deck, for example with a USB drive, into Downloads.
3. Right-click the archive and choose Extract. Put the folder where it can stay, for example in your home folder.
4. In the folder, right-click gauntlet_dl and choose Add to Steam. If that isn't in the menu: in Steam choose
   Games, Add a Non-Steam Game, Browse, and pick gauntlet_dl.
5. Go back to Gaming Mode. The game is in your library under Non-Steam. It can also be started on the desktop: if a line
   there says that Steam's desktop controls are on, hold the Menu button until they change to game controls.
6. Choose the controller layout "Gamepad" for the game (controller symbol on its page in the library). Sticks, buttons,
   trackpads and touch screen are always one player, whatever the layout. Another controller joins with its Start button.

The first start finds the disc image and copies the game's files out of it into the folder "game", which takes a
minute or so. After that the image isn't needed any more. It is looked for beside the program and one folder above
it, in Downloads, Desktop, Documents and the folders in them, in your home folder, on SD cards and USB drives, and in
EmuDeck's folders.


OTHER LINUX PCS
A 64-bit Intel or AMD PC with OpenGL 3.3 and SDL2 (package libsdl2-2.0-0, SDL2 or sdl2-compat). Start ./gauntlet_dl


GOOD TO KNOW
- Heroes and settings are in this folder ("save" and the .ini files).
- For a newer version, extract it, copy its files into this folder and replace the old ones. Heroes, settings and the "game"
  folder stay, and Steam still finds the game.
- Options in the game holds all settings. Bar, Grid, controls and online play are the same as in the Windows version, and
  you can play online with Windows players who have the same version.
- If something goes wrong, send gdl.log, gdl_game.log and gdl_error.txt.
- Never share this folder once the game was set up: "game" holds the files of your disc.


DELETING A HERO, AND BRINGING ONE BACK
In the hero pick choose Load, put the cursor on the hero and press X (on a keyboard the key shown). The game asks first, and No
is the first choice. The hero isn't erased: its files move to a folder in "save/backups" named after the date and time, with
"deleted" at the end. To bring the hero back:
1. Close the game. On a Steam Deck switch to Desktop Mode, and open the game's folder.
2. Open save/backups and the newest folder that ends in "deleted". It holds hero_0000.gdlhero, or another number, and often
   hero_0000.gdlbinds (the hero's own button settings).
3. Move the files into save/heroes.
4. If a file with that name is there already, it's another hero: don't replace it. Give both files a number that isn't used
   yet first, the same for both, for example hero_0007.gdlhero and hero_0007.gdlbinds.
5. Start the game. The hero is in the Load list again.


THIRD-PARTY PARTS
- Inter (Inter-Bold.ttf): SIL Open Font License 1.1, see Inter-LICENSE.txt.
- stb_image and stb_truetype by Sean Barrett and contributors: public domain.
- LLVM and GNU C++ runtime parts: Apache 2.0 with LLVM exceptions; GPL 3 with the GCC Runtime Library Exception.
- zlib 1.0.4, the parts the game uses, reconstructed and changed from the original. Copyright (C) 1995-1996 Jean-loup
  Gailly and Mark Adler. This software is provided 'as-is', without any express or implied warranty. In no event will the
  authors be held liable for any damages arising from the use of this software.
- SDL2 (zlib license) is used from your system and is not in this archive.
