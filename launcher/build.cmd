@echo off
rem Build GauntletLauncher.exe with llvm-mingw (or any MinGW gcc/clang on PATH).
rem usage: build.cmd [path to llvm-mingw]   -> dist\GauntletLauncher.exe plus dist\fonts\
setlocal
cd /d "%~dp0"
set "LLVM=%~1"
if "%LLVM%"=="" set "LLVM=%GDL_LLVM_MINGW%"
if "%LLVM%"=="" set "LLVM=E:\Recomps\MOHFrontline-Native-v1.0.0-beta3-windows-x64\MOHF-Native\tools\llvm-mingw"
set "PATH=%LLVM%\bin;%PATH%"
if not exist dist mkdir dist
if not exist dist\fonts mkdir dist\fonts
set /p VERSION=<..\port\version.txt
windres src\gauntlet.rc -O coff -o dist\gauntlet_res.o || exit /b 1
cc -O2 -std=gnu11 -municode -mwindows -D_WIN32_WINNT=0x0A00 -DLAUNCHER_VERSION=\"%VERSION%\" -o dist\GauntletLauncher.exe src\gfx.c src\ini.c src\games.c src\darklegacy.c src\controls.c src\trywin.c ..\port\host\padart.c src\hdpack.c src\saves.c src\music.c src\ui.c src\plat_win32.c dist\gauntlet_res.o -lshell32 -lcomdlg32 -lole32 -luuid -lgdi32 -luser32 -lwinhttp -lwinmm -static || exit /b 1
del dist\gauntlet_res.o
copy /y fonts\*.ttf dist\fonts\ >nul
copy /y fonts\*LICENSE.txt dist\fonts\ >nul
if not exist dist\setup mkdir dist\setup
copy /y setup\setup.ps1 dist\setup\ >nul
copy /y setup\update.ps1 dist\setup\ >nul
copy /y setup\gc_extract.py dist\setup\ >nul
copy /y setup\Setup.cmd dist\ >nul
echo built dist\GauntletLauncher.exe
