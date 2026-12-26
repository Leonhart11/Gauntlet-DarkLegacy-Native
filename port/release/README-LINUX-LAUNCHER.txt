Gauntlet: Dark Legacy, native Linux version with the launcher
=============================================================

A real Linux program: no Wine, no Proton, no emulator. No game files are included.

You need your own Gauntlet: Dark Legacy disc for GameCube, USA, Revision 1 (GUNE5D), as an .iso, .gcm or .ciso image.
Convert .rvz and .gcz files to ISO in Dolphin first. Other versions of the disc are refused. About 1.5 GB of free space.


INSTALLING
1. Extract the whole archive into a folder of its own that can stay, for example in your home folder.
2. Start GauntletLauncher. If it is opened as text instead: right-click it, Properties, Permissions, and allow running it.
3. On the Set up page press START SETUP. The disc image is found by itself in Downloads, Desktop, Documents, beside this
   folder, on SD cards and USB drives and in EmuDeck's folders; Browse chooses another one. It takes a minute or so.
4. Press PLAY on the Play page.

It runs on 64-bit Intel or AMD PCs with OpenGL 3.3 and SDL2 (package libsdl2-2.0-0, SDL2 or sdl2-compat). Updates need
Python 3, downloads libcurl, and choosing a file kdialog or zenity. Most systems have all of them.


STEAM DECK
1. Hold the power button, choose Switch to Desktop, and extract the archive there.
2. Right-click GauntletLauncher and choose Add to Steam. If that isn't in the menu: in Steam choose Games, Add a Non-Steam
   Game, Browse, and pick it.
3. Go back to Gaming Mode. The launcher is in your library under Non-Steam.
4. Choose the controller layout "Gamepad" for it (controller symbol on its page in the library).
In the launcher the left stick moves the pointer, A clicks, the right stick scrolls, and L1 and R1 change the page. The touch
screen and the right trackpad work too. In the game all of the Deck's controls are one player; another controller joins with
its Start button.

Have the version without the launcher already? On the Set up page press Change... and choose its folder. Your heroes, settings
and game files are used as they are.


SAVES AND SETTINGS
They are in the game folder, GauntletDL-Native inside this one unless you chose another ("save" and the .ini files). Running
the setup again keeps them, and so does an update. The Save files page makes backups and brings deleted heroes back.
For a newer version press the update button, or copy a new release's files over this folder; then run the setup once more.
Never share the game folder: "game" in it holds the files of your disc.
If something goes wrong, send gdl.log, gdl_game.log and gdl_error.txt from the game folder.
After another start of the game the first two are called gdl_previous.log and gdl_previous_game.log.


THIRD-PARTY PARTS
- Inter and JetBrains Mono (fonts): SIL Open Font License 1.1, the texts are in "fonts".
- stb_image, stb_image_write and stb_truetype by Sean Barrett and contributors: public domain, or the MIT license.
- LLVM and GNU C++ runtime parts: Apache 2.0 with LLVM exceptions; GPL 3 with the GCC Runtime Library Exception.
- zlib 1.0.4, the parts the game uses, reconstructed and changed from the original. Copyright (C) 1995-1996 Jean-loup
  Gailly and Mark Adler. This software is provided 'as-is', without any express or implied warranty. In no event will the
  authors be held liable for any damages arising from the use of this software.
- SDL2 (zlib license) and libcurl (curl license) are used from your system and are not in this archive.
