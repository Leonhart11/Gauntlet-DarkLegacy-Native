Gauntlet: Dark Legacy, native Mac version with the launcher (experimental)
==========================================================================

A real Mac program for Apple Silicon and Intel: no Wine, no emulator. No game files are included. macOS 11 or newer.

It was tested automatically on Macs in a data center, with made-up test files, but nobody has played it on a Mac at home yet.
Please report what works and what doesn't.

You need your own Gauntlet: Dark Legacy disc for GameCube, USA, Revision 1 (GUNE5D), as an .iso, .gcm or .ciso image.
Convert .rvz and .gcz files to ISO in Dolphin first. Other versions of the disc are refused. About 1.5 GB of free space.


INSTALLING
1. Open the zip, and drag "Gauntlet Dark Legacy" into your Applications folder.
2. Open it. The Mac says that it can't check the app, because this free fan project has no paid Apple signature. Press Done
   (not Move to Trash).
3. Open System Settings, Privacy & Security, scroll down to the message about Gauntlet Dark Legacy and press Open Anyway. The
   Mac asks once more, and for your password. This is only needed the first time.
   On macOS 14 or older you can instead hold Control, click the app, and choose Open.
4. On the Set up page press Browse, choose your disc image, and press START SETUP. The Mac may ask if the app can use the
   folder the image is in: allow it. Copying takes a minute or so.
5. Press PLAY on the Play page.

Only allow an app like this when you got it from the project's own GitHub page.


SAVES AND SETTINGS
They are in your Library, in Application Support/Gauntlet Dark Legacy/GauntletDL-Native ("save" and the .ini files), unless
you chose another folder. Open folder on the Play page shows it. The Save files page makes backups and brings deleted heroes
back.
For a newer version replace the app with the new one, open it, and run the setup once more; saves and settings are kept. The
Mac version doesn't look for updates by itself yet.
Never share the game folder: "game" in it holds the files of your disc.
If something goes wrong, send gdl.log, gdl_game.log and gdl_error.txt from the game folder.
To remove everything, delete the app and the folder Gauntlet Dark Legacy in Application Support. Your heroes are in there.


THIRD-PARTY PARTS
- Inter and JetBrains Mono (fonts): SIL Open Font License 1.1, the texts are in the app, Contents/Resources/fonts.
- stb_image, stb_image_write and stb_truetype by Sean Barrett and contributors: public domain, or the MIT license.
- SDL2 2.32.10 (libsdl.org), zlib license. Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>
- zlib 1.0.4, the parts the game uses, reconstructed and changed from the original. Copyright (C) 1995-1996 Jean-loup
  Gailly and Mark Adler.
- For SDL2 and zlib: This software is provided 'as-is', without any express or implied warranty. In no event will the authors
  be held liable for any damages arising from the use of this software. Permission is granted to anyone to use this software
  for any purpose, including commercial applications, and to alter it and redistribute it freely, subject to the following
  restrictions: 1. The origin of this software must not be misrepresented; you must not claim that you wrote the original
  software. If you use this software in a product, an acknowledgment in the product documentation would be appreciated but is
  not required. 2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original
  software. 3. This notice may not be removed or altered from any source distribution.
