# Gauntlet Dark Legacy, native PC version: setup.
#
# Builds the game on this PC from YOUR disc: extracts it, compiles the game's source code (the decompilation plus the
# PC port, in source\ beside the launcher) into GauntletDL.exe, and puts it with the disc's files in the game folder.
# Nothing from the game is in the launcher's release, and the built game must not be shared: it holds the disc's data.
#
# Started by GauntletLauncher.exe (Set up page). Safe to run again: it only redoes what changed and never touches the
# player's own files in the game folder (save\, controls.ini, game.ini, graphics.ini, coop.ini, logs).
#   -Root  the launcher's folder (setup\ and source\ inside)          -Data  the game folder
#   -Disc  .iso/.gcm/.ciso, or an extracted disc's folder (with sys\main.dol and files\) or its sys\main.dol
#             (not needed again once the disc was extracted: an update rebuilds from the game folder's copy)
#   -Rebuild  compile everything again
#   -Python / -Toolchain / -Sdl2  use these instead of downloading (python.exe, an llvm-mingw folder, SDL2.dll)
# Progress lines are "[ 42%] text | time left", problems "error: text"; the launcher reads them. Everything is also in
# <Data>\setup.log.
param(
    [string]$Root = (Split-Path -Parent $PSScriptRoot),
    [string]$Data,
    [string]$Disc,
    [switch]$Rebuild,
    [string]$Python,
    [string]$Toolchain,
    [string]$Sdl2
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # Invoke-WebRequest crawls with a progress bar on PowerShell 5.1
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$Root = (Resolve-Path -LiteralPath $Root).Path.TrimEnd('\')
if (-not $Data) { $Data = "$Root\GauntletDL-Native" }
New-Item -ItemType Directory -Force -Path $Data | Out-Null
$Data = (Resolve-Path -LiteralPath $Data).Path.TrimEnd('\')
$work = "$Data\setup-files"; $tools = "$work\tools"; $dl = "$work\downloads"; $src = "$work\source"
$game = "$Data\game"; $dol = "$work\main.dol"; $exe = "$Data\GauntletDL.exe"
New-Item -ItemType Directory -Force -Path $work, $tools, $dl | Out-Null

# Downloads are pinned and must match their SHA-256 (every player gets the same compiler).
$Pins = @{
    python = @{ Url = 'https://www.python.org/ftp/python/3.14.6/python-3.14.6-embed-amd64.zip'
                Sha = 'df901e84a896ff1ee720ad03377e0c8d8c2244fda79808aeeaff6316df1cb75c'; Dir = 'python'; What = 'Python (about 11 MB)' }
    llvm   = @{ Url = 'https://github.com/mstorsjo/llvm-mingw/releases/download/20260616/llvm-mingw-20260616-ucrt-x86_64.zip'
                Sha = 'b9b68a4d276e16fa25802aaba458e4638f64b3884c290aaccdc2d87083b6ca35'; Dir = 'llvm-mingw'; What = 'the compiler (about 180 MB)' }
    sdl2   = @{ Url = 'https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10-win32-x64.zip'
                Sha = '6cf9706eefd0a4a06dc764007934d428afaf029fabdd408a9e646048c91e18fb'; Dir = 'sdl2'; What = 'SDL2 for controllers (about 0.6 MB)' }
}
# Gauntlet Dark Legacy, USA Revision 1 (GUNE5D): the source matches this exact program.
$GameId = 'GUNE5D'
$DolSha1 = '7cba77aa496eb0fc5ffec60efd9680aa9635d679'   # sys\main.dol (config\GUNE5D\build.sha1)

$log = "$Data\setup.log"
Set-Content -LiteralPath $log -Value "setup $(Get-Date -Format s)" -Encoding UTF8
function Say([string]$m) { Write-Host $m; Add-Content -LiteralPath $log -Value $m -Encoding UTF8 }
function Pct([int]$p, [string]$m) { Say ('[{0,3}%] {1}' -f $p, $m) }
function Left([double]$s) {
    if ($s -lt 60) { return ' | less than a minute left' }
    $m = [int][math]::Ceiling($s / 60)
    if ($m -eq 1) { ' | about 1 minute left' } else { " | about $m minutes left" }
}
function Fail([string]$m) { Say "error: $m"; exit 1 }
# Native tools write progress to stderr; under 'Stop', PowerShell 5.1 would make that fatal.
function Native([scriptblock]$b) { $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'; try { & $b } finally { $ErrorActionPreference = $old } }
function Sha256([string]$f) { (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash.ToLower() }
function Sha1([string]$f) { (Get-FileHash -LiteralPath $f -Algorithm SHA1).Hash.ToLower() }
function Read-Id([string]$f) { $b = New-Object byte[] 6; $s = [IO.File]::OpenRead($f); try { [void]$s.Read($b, 0, 6) } finally { $s.Dispose() }; [Text.Encoding]::ASCII.GetString($b) }

# Downloads one pinned zip, checks it and unpacks it into tools\<Dir> once (a marker keeps the checksum, so a new pin
# replaces it). Returns the folder.
function Get-Pinned([string]$key, [int]$at) {
    $p = $Pins[$key]; $dest = "$tools\$($p.Dir)"; $marker = "$dest\.pinned"
    if ((Test-Path -LiteralPath $marker) -and (Get-Content -LiteralPath $marker -Raw).Trim() -eq $p.Sha) { return $dest }
    Pct $at "Downloading $($p.What)"
    $zip = "$dl\$key.zip"
    try { Invoke-WebRequest $p.Url -OutFile $zip -UseBasicParsing } catch { Fail "Could not download $($p.Url): $($_.Exception.Message)" }
    if ((Sha256 $zip) -ne $p.Sha) { Remove-Item -LiteralPath $zip; Fail "The download of $($p.Url) failed its checksum." }
    if (Test-Path -LiteralPath $dest) { Remove-Item -LiteralPath $dest -Recurse -Force }
    if ($key -eq 'llvm' -and (Test-Path -LiteralPath "$src\build\pc")) { Remove-Item -LiteralPath "$src\build\pc" -Recurse -Force }   # no mix of two compilers' objects
    $tmp = "$dl\$key.x"
    if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $tmp | Out-Null
    Native { & "$env:SystemRoot\System32\tar.exe" -xf $zip -C $tmp }
    if ($LASTEXITCODE -ne 0) { Fail "Could not unpack $zip." }
    $items = @(Get-ChildItem -LiteralPath $tmp -Force)
    if ($items.Count -eq 1 -and $items[0].PSIsContainer) { Move-Item -LiteralPath $items[0].FullName -Destination $dest; Remove-Item -LiteralPath $tmp -Recurse -Force }
    else { Move-Item -LiteralPath $tmp -Destination $dest }
    Remove-Item -LiteralPath $zip
    Set-Content -LiteralPath $marker -Value $p.Sha
    return $dest
}

# ---------------------------------------------------------------- the source code
Pct 0 'Checking the setup files'
# a release has it in source\ beside the launcher; a launcher built inside the repository uses the repository
$srcFrom = $null
foreach ($c in @("$Root\source", $Root, (Split-Path -Parent $Root), (Split-Path -Parent (Split-Path -Parent $Root)))) {
    if ($c -and (Test-Path -LiteralPath "$c\port\build_pc.py") -and (Test-Path -LiteralPath "$c\src")) { $srcFrom = $c; break }
}
if (-not $srcFrom) { Fail "The game's source code is missing (source\ beside the launcher). Unpack the whole release again." }
if ((Test-Path -LiteralPath $exe) -and -not (Test-Path -LiteralPath "$Data\.made-by-setup")) {
    Say "$Data already holds a game; its saves and settings are kept and GauntletDL.exe is replaced."
}

if (@(Get-Process -Name GauntletDL -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }).Count) { Fail 'The game is running. Close it and try again.' }

# ---------------------------------------------------------------- Python
if ($Python) { $py = (Resolve-Path -LiteralPath $Python).Path } else { $py = "$(Get-Pinned 'python' 2)\python.exe" }
if (-not (Test-Path -LiteralPath $py)) { Fail "Python is missing: $py" }

# ---------------------------------------------------------------- the disc
Pct 5 'Reading your disc'
$mark = "$game\.extracted-from"
$have = (Test-Path -LiteralPath "$game\files\check.txt") -and (Test-Path -LiteralPath $mark) -and (Test-Path -LiteralPath $dol) -and (Sha1 $dol) -eq $DolSha1
if ($have -and (-not $Disc -or -not (Test-Path -LiteralPath $Disc))) {
    Say 'The disc is not there any more; using the files extracted from it before.'
    $Disc = (Get-Content -LiteralPath $mark -Raw).Trim()
} else {
if (-not $Disc) { Fail 'No disc chosen.' }
if (-not (Test-Path -LiteralPath $Disc)) { Fail "The disc $Disc is not there any more. Choose it again." }
$Disc = (Resolve-Path -LiteralPath $Disc).Path
$discRoot = $null
if ((Get-Item -LiteralPath $Disc).PSIsContainer) { $discRoot = $Disc.TrimEnd('\') }
elseif ([IO.Path]::GetFileName($Disc) -eq 'main.dol') { $discRoot = Split-Path -Parent (Split-Path -Parent $Disc) }
if ($discRoot) {
    if (-not ((Test-Path -LiteralPath "$discRoot\sys\main.dol") -and (Test-Path -LiteralPath "$discRoot\files"))) {
        Fail "$discRoot is not an extracted disc: it needs sys\main.dol and files\." }
    if ((Test-Path -LiteralPath "$discRoot\sys\boot.bin") -and (Read-Id "$discRoot\sys\boot.bin") -ne $GameId) {
        Fail "This disc is $(Read-Id "$discRoot\sys\boot.bin"), not Gauntlet Dark Legacy USA ($GameId)." }
    if ((Sha1 "$discRoot\sys\main.dol") -ne $DolSha1) { Fail 'This disc''s game program (main.dol) is not from the USA Revision 1 disc, the only one this version works with (or the image is damaged).' }
    Pct 6 'Copying the game''s files from your extracted disc (about 1.2 GB)'
    New-Item -ItemType Directory -Force -Path "$game\files" | Out-Null
    Native { & robocopy.exe "$discRoot\files" "$game\files" /MIR /NFL /NDL /NJH /NJS /NP | Out-Null }
    if ($LASTEXITCODE -ge 8) { Fail "Could not copy $discRoot\files." }
    Copy-Item -LiteralPath "$discRoot\sys\main.dol" -Destination $dol -Force
    Set-Content -LiteralPath "$game\.extracted-from" -Value $Disc
} else {
    $ext = [IO.Path]::GetExtension($Disc).ToLower()
    if ($ext -notin '.iso', '.gcm', '.ciso') { Fail "$Disc is not a .iso, .gcm or .ciso image. Convert other formats (.rvz, .gcz) to ISO in Dolphin first." }
    if (-not ($have -and (Get-Content -LiteralPath $mark -Raw).Trim() -eq $Disc)) {
        $tmp = "$Data\game.new"
        if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
        Pct 6 'Extracting your disc (about 1.2 GB)'
        $t0 = Get-Date; $code = 0
        Native {
            & $py -I "$PSScriptRoot\gc_extract.py" $Disc $tmp $GameId 2>&1 | ForEach-Object {
                $l = "$_"
                if ($l -match '^progress (\d+)$') {
                    $p = [int]$Matches[1]; if ($p -gt 0 -and $p % 5 -eq 0) {
                        $s = ((Get-Date) - $t0).TotalSeconds * (100 - $p) / $p
                        Pct (6 + [int]($p * 0.24)) ("Extracting your disc (about 1.2 GB)" + (Left $s)) }
                } elseif ($l -notmatch '^(game |done)') { Add-Content -LiteralPath $log -Value $l -Encoding UTF8 }
            }
        }
        $code = $LASTEXITCODE
        if ($code -eq 2) { Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue; Fail "$Disc is not a GameCube disc image." }
        if ($code -eq 3) { Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue; Fail "This disc is not Gauntlet Dark Legacy USA ($GameId)." }
        if ($code -ne 0 -or -not (Test-Path -LiteralPath "$tmp\files\check.txt")) { Fail 'Could not extract that disc image (details in setup.log).' }
        if ((Sha1 "$tmp\sys\main.dol") -ne $DolSha1) { Remove-Item -LiteralPath $tmp -Recurse -Force; Fail 'This disc''s game program (main.dol) is not from the USA Revision 1 disc, the only one this version works with (or the image is damaged).' }
        Move-Item -LiteralPath "$tmp\sys\main.dol" -Destination $dol -Force
        New-Item -ItemType Directory -Force -Path $game | Out-Null
        if (Test-Path -LiteralPath "$game\files") { Remove-Item -LiteralPath "$game\files" -Recurse -Force }   # the disc's own files only
        Move-Item -LiteralPath "$tmp\files" -Destination "$game\files"
        Remove-Item -LiteralPath $tmp -Recurse -Force
        Set-Content -LiteralPath $mark -Value $Disc
    }
}
}
Set-Content -LiteralPath "$work\disc.txt" -Value $Disc

# ---------------------------------------------------------------- tools
if ($Toolchain) { $llvm = (Resolve-Path -LiteralPath $Toolchain).Path } else { $llvm = Get-Pinned 'llvm' 31 }
if (-not (Test-Path -LiteralPath "$llvm\bin\x86_64-w64-mingw32-clang.exe")) { Fail "The compiler is incomplete: $llvm\bin\x86_64-w64-mingw32-clang.exe is missing." }
if ($Sdl2) { $sdlDll = (Resolve-Path -LiteralPath $Sdl2).Path } else { $sdlDll = "$(Get-Pinned 'sdl2' 38)\SDL2.dll" }

# ---------------------------------------------------------------- compile
Pct 40 'Copying the source code'
# By content, and a changed file gets the time of now: build_pc.py compares times, and a new release's file can be older
# than what was compiled here from the last one.
foreach ($d in 'src', 'include', 'port', 'config') {
    $want = @{}
    foreach ($f in Get-ChildItem -LiteralPath "$srcFrom\$d" -Recurse -File) {
        $r = $f.FullName.Substring("$srcFrom\$d".Length); if ($r -match '\\__pycache__\\') { continue }
        $want[$r] = 1; $to = "$src\$d$r"
        if ((Test-Path -LiteralPath $to) -and (Get-Item -LiteralPath $to).Length -eq $f.Length -and (Sha1 $to) -eq (Sha1 $f.FullName)) { continue }
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $to) | Out-Null
        Copy-Item -LiteralPath $f.FullName -Destination $to -Force
        $c = Get-Item -LiteralPath $to; $c.IsReadOnly = $false; $c.LastWriteTime = Get-Date
    }
    Get-ChildItem -LiteralPath "$src\$d" -Recurse -File | Where-Object { -not $want[$_.FullName.Substring("$src\$d".Length)] } | Remove-Item -Force
}
$obj = "$src\build\pc\obj"
if ($Rebuild -and (Test-Path -LiteralPath "$src\build\pc")) { Remove-Item -LiteralPath "$src\build\pc" -Recurse -Force }
$total = @(Get-ChildItem -LiteralPath "$src\src\code", "$src\src\gc", "$src\src\shell3d", "$src\src\zlib", "$src\port\sdk", "$src\port\host" -Recurse -Include *.c, *.cpp -File).Count
$guess = 1200 / [Environment]::ProcessorCount
Pct 42 ("Compiling the game ($total files)" + (Left $guess))
$out = "$work\build-output.txt"
$t0 = Get-Date
$proc = Start-Process -FilePath $py -ArgumentList @('-I', "`"$src\port\build_pc.py`"", '--toolchain', "`"$llvm`"", '--dol', "`"$dol`"") `
    -WorkingDirectory $src -NoNewWindow -PassThru -RedirectStandardOutput $out -RedirectStandardError "$work\build-errors.txt"
$h = $proc.Handle   # keeps the exit code readable
$start = (Get-Date).AddSeconds(-2); $shown = -1
while (-not $proc.HasExited) {
    Start-Sleep -Milliseconds 1000
    $done = 0; if (Test-Path -LiteralPath $obj) { $done = @(Get-ChildItem -LiteralPath $obj -Filter *.o -File | Where-Object { $_.LastWriteTime -ge $start }).Count }
    $p = [int](42 + 50 * [math]::Min($done, $total) / [math]::Max($total, 1))
    if ($p -ne $shown) {
        $shown = $p; $el = ((Get-Date) - $t0).TotalSeconds
        $s = if ($done -gt 10) { $el * ($total - $done) / $done } else { [math]::Max($guess - $el, 10) }
        Pct $p ("Compiling the game ($done of $total files)" + (Left $s))
    }
}
$proc.WaitForExit()
foreach ($f in $out, "$work\build-errors.txt") { if (Test-Path -LiteralPath $f) { Get-Content -LiteralPath $f | ForEach-Object { Add-Content -LiteralPath $log -Value $_ -Encoding UTF8 } } }
if ($proc.ExitCode -ne 0) {
    $first = (Get-Content -LiteralPath $out -ErrorAction SilentlyContinue | Select-Object -First 2) -join ' '
    Fail "The game did not compile: $first (details in setup.log and $src\build\pc\build.log)"
}
$built = "$src\build\pc\gauntlet_dl.exe"
if (-not (Test-Path -LiteralPath $built)) { Fail 'The compiler made no GauntletDL.exe (details in setup.log).' }

# ---------------------------------------------------------------- the game folder
Pct 95 'Putting the game together'
try { Copy-Item -LiteralPath $built -Destination "$exe.new" -Force; Move-Item -LiteralPath "$exe.new" -Destination $exe -Force }
catch { Remove-Item -LiteralPath "$exe.new" -ErrorAction SilentlyContinue; Fail 'Could not replace GauntletDL.exe. Close the game and run the setup again.' }
Copy-Item -LiteralPath $sdlDll -Destination "$Data\SDL2.dll" -Force
if (Test-Path -LiteralPath "$src\build\pc\prompts.png") { Copy-Item -LiteralPath "$src\build\pc\prompts.png" -Destination "$Data\prompts.png" -Force }
# the game's save folder, empty, so old saves can be put there before the first start. One that is there stays as it is.
if (-not (Test-Path -LiteralPath "$Data\save\heroes")) { New-Item -ItemType Directory -Force -Path "$Data\save\heroes" | Out-Null }
Copy-Item -LiteralPath "$src\port\version.txt" -Destination "$Data\version.txt" -Force      # the launcher compares it with its own
Set-Content -LiteralPath "$Data\.made-by-setup" -Value "setup $(Get-Date -Format s)"
Pct 100 'The game is ready to play'
exit 0
