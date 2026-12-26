# Builds the release zip: dist\GauntletDL-Native-v<port\version.txt>-windows-x64.zip
# It holds the launcher, the setup and the source code only. The game is compiled on each player's PC from their own
# disc: GauntletDL.exe contains assets from main.dol, so it (and the folder it is in) must never be shared.
#
# usage: powershell -ExecutionPolicy Bypass -File port\tools\package.ps1 -Llvm <llvm-mingw folder> [-Out <folder>]
# Only files git knows (git ls-files) are taken from the source folders, as they are on disk now.
param(
    [Parameter(Mandatory = $true)][string]$Llvm,
    [string]$Out
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $Out) { $Out = "$repo\dist" }
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$Out = (Resolve-Path -LiteralPath $Out).Path
$version = (Get-Content -LiteralPath "$repo\port\version.txt" -Raw).Trim()
if ($version -match '-test$') { throw "port\version.txt is $version, for the test copy only. Set the release's version first." }
$name = "GauntletDL-Native-v$version-windows-x64"
$stage = "$Out\$name"; $zip = "$Out\$name.zip"
if ((Test-Path -LiteralPath $stage) -or (Test-Path -LiteralPath $zip)) { throw "$stage (or its .zip) already exists. Delete or rename it, or change port\version.txt." }

# Copies named files or patterns only, so nothing unexpected gets in.
function Put([string]$from, [string]$to, [string[]]$only) {
    New-Item -ItemType Directory -Force -Path "$stage\$to" | Out-Null
    foreach ($p in $only) {
        $f = @(Get-ChildItem -Path "$from\$p" -File)
        if (-not $f.Count) { throw "nothing matches $from\$p" }
        $f | Copy-Item -Destination "$stage\$to"
    }
}

# the launcher
New-Item -ItemType Directory -Force -Path $stage | Out-Null
Push-Location "$repo\launcher"
try {
    & "$Llvm\bin\x86_64-w64-mingw32-windres.exe" src\gauntlet.rc -O coff -o "$Out\gauntlet_res.o"
    if ($LASTEXITCODE -ne 0) { throw 'launcher resources failed' }
    & "$Llvm\bin\x86_64-w64-mingw32-clang.exe" -O2 -s -std=gnu11 -municode -mwindows -D_WIN32_WINNT=0x0A00 "-DLAUNCHER_VERSION=\`"$version\`"" `
        -o "$stage\GauntletLauncher.exe" src\gfx.c src\ini.c src\games.c src\darklegacy.c src\controls.c src\trywin.c ..\port\host\padart.c src\hdpack.c src\saves.c src\music.c src\ui.c src\plat_win32.c "$Out\gauntlet_res.o" `
        -lshell32 -lcomdlg32 -lole32 -luuid -lgdi32 -luser32 -lwinhttp -lwinmm -static
    if ($LASTEXITCODE -ne 0) { throw 'launcher build failed' }
} finally { Pop-Location; Remove-Item -LiteralPath "$Out\gauntlet_res.o" -ErrorAction SilentlyContinue }
Put "$repo\launcher\fonts" 'fonts' '*.ttf', '*-LICENSE.txt'
Put "$repo\launcher\setup" 'setup' 'setup.ps1', 'update.ps1', 'gc_extract.py'
Put "$repo\launcher\setup" '.' 'Setup.cmd'
Put "$repo\port\release" '.' 'README.txt', 'THIRD-PARTY.txt'
Copy-Item -LiteralPath "$repo\LICENSE" -Destination "$stage\LICENSE.txt"
Put "$Llvm\x86_64-w64-mingw32\share\mingw32" 'licenses' 'COPYING.MinGW-w64-runtime.txt'
Copy-Item -LiteralPath "$Llvm\LICENSE.TXT" -Destination "$stage\licenses\LLVM-LICENSE.txt"

# what the setup compiles on the player's PC (port\build_pc.py: GAME_DIRS, PORT_DIRS and the headers)
$files = @(& git -C $repo ls-files -- src/code src/gc src/shell3d src/zlib include port config/GUNE5D/symbols.txt)
if ($LASTEXITCODE -ne 0 -or $files.Count -lt 100) { throw 'git ls-files failed' }
$new = @(& git -C $repo ls-files --others --exclude-standard -- src include port)
foreach ($f in $files) {
    if ($f -like 'port/tools/*' -or $f -like 'port/release/*' -or $f -like '*.md') { continue }
    $to = "$stage\source\" + $f.Replace('/', '\')
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $to) | Out-Null
    Copy-Item -LiteralPath "$repo\$f" -Destination $to
}
$left = @($new | Where-Object { $_ -match '\.(c|cpp|h|inc|py)$' })
if ($left) { throw "new source files git does not know yet (git add them first): $($left -join ', ')" }

# nothing from the game, no settings, logs or saves, no program but the launcher, nothing naming this PC
$ok = '.c', '.cpp', '.h', '.inc', '.py', '.ps1', '.cmd', '.txt', '.ttf'
$bad = Get-ChildItem -LiteralPath $stage -Recurse -File -Force | Where-Object {
    -not ($_.Extension -in $ok -or $_.Name -eq 'GauntletLauncher.exe' -or $_.FullName -eq "$stage\source\port\assets\prompts.png") }
if ($bad) { throw "must not be in a release: $($bad.FullName -join ', ')" }
foreach ($f in Get-ChildItem -LiteralPath $stage -Recurse -File) {
    $t = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($f.FullName)).Replace("`0", '')
    foreach ($w in ":\Users\", $repo, $env:USERNAME, $env:COMPUTERNAME) {
        if ($t.IndexOf($w, [StringComparison]::OrdinalIgnoreCase) -ge 0) { throw "$($f.FullName) names this PC: $w" }
    }
}

& "$env:SystemRoot\System32\tar.exe" -a -c -f $zip -C $Out $name
if ($LASTEXITCODE -ne 0) { throw 'could not make the zip' }
Get-Item -LiteralPath $zip | Select-Object Name, Length
(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLower()
