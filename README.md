# Gauntlet: Dark Legacy, native PC version

Gauntlet: Dark Legacy for the GameCube as a real Windows and Linux program, not an emulator, with modern controls and co-op for
up to 8 players, on one PC or online.

**You need your own disc** (GameCube, USA, Revision 1). No game files are included. This is a beta, so expect bugs.

**[Download the latest version](https://github.com/Leonhart11/Gauntlet-DarkLegacy-Native/releases)**

## Features

- Widescreen, high resolutions and smooth frame rates, with the game at its original speed
- Keyboard and mouse, or Xbox, PlayStation, Switch and most other controllers, with buttons you can change
- Co-op for up to 8 players, on one PC, online or both
- Host a match, browse open ones or join with a code, with text chat and optional passwords
- Four new hero colors, and an item bar or grid
- A launcher that sets up the game from your disc, backs up your heroes and installs updates when you ask

## Installing

You need a graphics card with OpenGL 3.3 and your disc as an `.iso`, `.gcm` or `.ciso` image. Convert `.rvz` and `.gcz` files to
ISO in Dolphin first.

**Windows 10 or 11 (64-bit)**
1. Download the Windows zip and unpack all of it into its own folder.
2. Start `GauntletLauncher.exe`. If Windows warns you, choose More info, then Run anyway.
3. On **Set up**, choose your disc and press **START SETUP**.
4. Press **PLAY**.

**Linux and Steam Deck**
1. Download the Linux file and extract it into its own folder. On a Steam Deck, do this in Desktop Mode.
2. Start `GauntletLauncher`. On **Set up**, press **START SETUP**. It looks for your disc image by itself.
3. Press **PLAY**. For Gaming Mode, right-click `GauntletLauncher` and choose Add to Steam.

Share the download, never the game folder it makes: that one contains data from your disc.

For sharper menus, press **Download** on the launcher's **HD Extras** page. The art is optional and also on the
[Internet Archive](https://archive.org/details/gauntlet-dl-native-hd-assets-v-1.0).

## Online play and privacy

Matches run directly between the players' PCs, so players in a match can see each other's internet address. The lobby only counts
how many joins work, per day and game version.

## Building it yourself

See [port/README.md](port/README.md) for the game and [launcher/README.md](launcher/README.md) for the launcher.

## Credits and license

- Built on the decompilation by [TechLovin](https://github.com/TechLovin/gauntlet-dark-legacy-gune5d).
- This repository is under [CC0 1.0](LICENSE). The fonts (`launcher/fonts/`) and the stb libraries (`launcher/third_party/`,
  `port/unix/third_party/`) have their own licenses.
- Gauntlet: Dark Legacy belongs to its owners. This is an unofficial fan project, not affiliated with them.
