#!/bin/sh
# Headless test build: renders every page to PNG.  usage: ./build_linux_test.sh <game install folder> [out dir]
set -e
cd "$(dirname "$0")"
gcc -O2 -std=gnu11 -Wall -Wno-format-truncation -Wno-misleading-indentation -o gl_test src/gfx.c src/ini.c src/games.c src/darklegacy.c src/controls.c src/trywin.c ../port/host/padart.c src/hdpack.c src/saves.c src/music.c src/ui.c src/plat_headless.c -lm -lpthread
rm -rf test_run; mkdir -p test_run/fonts "${2:-test_shots}"
cp fonts/*.ttf test_run/fonts/
./gl_test test_run test_run/data "${2:-test_shots}" "$1"
