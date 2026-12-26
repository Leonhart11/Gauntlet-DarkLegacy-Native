# Gauntlet Dark Legacy, native PC version: updates this release's own files from the project's GitHub releases.
# The launcher runs it, then restarts and lets the setup rebuild the game from the new source code.
#   -Check     prints "new: <version>" or "none"
#   -Install   downloads the newest release, checks it, and swaps it in. The old files stay in update\old until the next update.
#   -Recover   takes back a swap that was cut off (a crash, a power cut); the launcher runs it at its start when it is needed
# Only the files and folders that are part of a release are replaced: not the game folder (saves, .ini files, the disc's
# files) and not the launcher's gldata folder. Nothing about this PC or its user is sent.
# Progress lines are "[ 42%] text", problems "error: text", like setup.ps1.
param([string]$Root = (Split-Path -Parent $PSScriptRoot), [switch]$Check, [switch]$Install, [switch]$Recover)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
# The repository by its number (it stays the same when the project is renamed), then by name.
$Feeds = 'https://api.github.com/repositories/1505071794/releases?per_page=30', 'https://api.github.com/repos/Leonhart11/Gauntlet-DarkLegacy-Native/releases?per_page=30'
$From = 'https://github.com/'                  # downloads must come from here
$Keep = 'gldata', 'update', 'GauntletDL-Native', 'game', 'save', 'setup-files'   # never part of a release

function Pct([int]$p, [string]$m) { Write-Host ('[{0,3}%] {1}' -f $p, $m) }
function Fail([string]$m) { Write-Host "error: $m"; exit 1 }
trap { Fail "$($_.Exception.Message)" }
# "1.2.3-beta4" as something that sorts; a finished version comes after its betas, a "-test" copy just before its own version; $null for anything else
function Rank([string]$v) {
    if ($v -notmatch '^(\d{1,4})\.(\d{1,4})\.(\d{1,4})(?:-beta(\d{1,4}))?(-test)?$') { return $null }
    $b = if ($Matches[4]) { [int]$Matches[4] } else { 9999 }
    $t = if ($Matches[5]) { 0 } else { 1 }
    '{0:D4}.{1:D4}.{2:D4}.{3:D4}.{4}' -f [int]$Matches[1], [int]$Matches[2], [int]$Matches[3], $b, $t
}
# Directory.Move renames (files too): whole or not at all, and a running program can be renamed. Virus scanners hold new
# files for a moment, so it tries for a few seconds.
function Move-Whole([string]$a, [string]$b) {
    for ($t = 0; ; $t++) { try { [IO.Directory]::Move($a, $b); return } catch { if ($t -ge 9) { throw }; Start-Sleep -Milliseconds 400 } }
}

$Root = (Resolve-Path -LiteralPath $Root).Path.TrimEnd('\')
$up = "$Root\update"; $new = "$up\new"; $old = "$up\old"
$journal = "$up\swap.txt"                      # there while files are being swapped: "1 name" (replaced) or "0 name" (added)

# Puts every old file back. Safe to repeat: what is still in new\ was not swapped in. $true when the old version is whole again
# (or the new one already was).
function Undo {
    if (@(Get-ChildItem -LiteralPath $new -Force -ErrorAction SilentlyContinue).Count) {
        $ok = $true; $lines = @(Get-Content -LiteralPath $journal)
        for ($k = $lines.Count - 1; $k -ge 0; $k--) {
            if ($lines[$k] -notmatch '^([01]) (.+)$') { continue }
            $had = $Matches[1] -eq '1'; $n = $Matches[2]
            try {
                if ((Test-Path -LiteralPath "$Root\$n") -and -not (Test-Path -LiteralPath "$new\$n")) { Move-Whole "$Root\$n" "$new\$n" }
                if ($had -and (Test-Path -LiteralPath "$old\$n")) { Move-Whole "$old\$n" "$Root\$n" }
            } catch { $ok = $false }
        }
        if (-not $ok) { return $false }
    }
    Remove-Item -LiteralPath $journal -Force
    return $true
}
if ($Recover -or ($Install -and (Test-Path -LiteralPath $journal))) {
    if ((Test-Path -LiteralPath $journal) -and -not (Undo)) { Fail 'An update was cut off and could not be taken back yet. Close other programs that use this folder and start the launcher again.' }
    if ($Recover) { exit 0 }
}

$vfile = 'source\port\version.txt'
if (-not (Test-Path -LiteralPath "$Root\$vfile") -or (Test-Path -LiteralPath "$Root\.git")) { Fail 'This launcher is not in an unpacked release, so it cannot update itself.' }
$mine = (Get-Content -LiteralPath "$Root\$vfile" -Raw).Trim()
$list = $null
foreach ($f in $Feeds) { try { $list = @(Invoke-RestMethod $f -UseBasicParsing -TimeoutSec 20 -UserAgent 'GauntletLauncher' -Headers @{ Accept = 'application/vnd.github+json' } | ForEach-Object { $_ }); break } catch { } }
if ($null -eq $list) { Fail "Couldn't reach GitHub to look for updates. Check the internet connection and try again later." }
# the highest version, not GitHub's "latest": that one skips pre-releases. A finished version is not moved to a beta.
$best = $null; $bestRank = Rank $mine
foreach ($r in $list) {
    if ($r.draft) { continue }
    $v = "$($r.tag_name)" -replace '^v', ''; $k = Rank $v
    if (-not $k -or ($mine -notmatch '-' -and ($r.prerelease -or $v -match '-'))) { continue }
    $a = @($r.assets | Where-Object { $_.name -eq "GauntletDL-Native-v$v-windows-x64.zip" -and $_.state -eq 'uploaded' })[0]
    if ($a -and (-not $bestRank -or [string]::CompareOrdinal($k, $bestRank) -gt 0)) { $best = @{ V = $v; A = $a }; $bestRank = $k }
}
if (-not $best) { Write-Host 'none'; exit 0 }
if (-not $Install) { Write-Host "new: $($best.V)"; exit 0 }

$a = $best.A; $url = "$($a.browser_download_url)"
if (-not $url.StartsWith($From)) { Fail 'The download is not on GitHub.' }
if ("$($a.digest)" -notmatch '^sha256:([0-9a-f]{64})$') { Fail 'GitHub gave no checksum for the download. Download the new version by hand.' }
$sha = $Matches[1]
if (Test-Path -LiteralPath $up) { Remove-Item -LiteralPath $up -Recurse -Force }
New-Item -ItemType Directory -Force -Path "$up\unzip", $old | Out-Null
Pct 10 "Downloading version $($best.V) ($('{0:N1}' -f ($a.size / 1e6)) MB)"
$zip = "$up\release.zip"
$web = New-Object Net.WebClient; $web.Headers['User-Agent'] = 'GauntletLauncher'     # (Invoke-WebRequest -OutFile takes [ ] in a path for a pattern)
try { $web.DownloadFile($url, $zip) } catch { Fail 'The download failed. Nothing was changed. Check the internet connection and try again.' }
if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne $sha) { Fail 'The download is damaged. Nothing was changed. Try again.' }

Pct 50 'Unpacking'
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::ExtractToDirectory($zip, "$up\unzip")
$src = "$up\unzip\GauntletDL-Native-v$($best.V)-windows-x64"
foreach ($n in 'GauntletLauncher.exe', 'fonts', 'setup\setup.ps1', 'setup\update.ps1', 'source\src', 'source\port\build_pc.py', $vfile) {
    if (-not (Test-Path -LiteralPath "$src\$n")) { Fail 'The new version is incomplete. Nothing was changed.' } }
if ((Get-Content -LiteralPath "$src\$vfile" -Raw).Trim() -ne $best.V) { Fail 'The new version is mislabeled. Nothing was changed.' }
# the launcher comes last, so a swap that is cut off leaves the old one, which takes it back
$names = @(Get-ChildItem -LiteralPath $src -Force | ForEach-Object { $_.Name } | Sort-Object { $_ -eq 'GauntletLauncher.exe' }, { $_ })
foreach ($n in $names) {
    if ($n -in $Keep) { Fail "The new version holds a folder it should not ($n). Nothing was changed." }
    if ((Test-Path -LiteralPath "$Root\$n" -PathType Container) -and @(Get-ChildItem -LiteralPath "$Root\$n" -Recurse -Force -File | Where-Object { $_.Name -eq 'GauntletDL.exe' -or $_.Extension -in '.iso', '.gcm', '.ciso' }).Count) {
        Fail "Your game or disc is inside the launcher's own folder $n, which an update replaces. Move it out first. Nothing was changed." }
}

Pct 80 'Replacing the old files'
Move-Whole $src $new
Copy-Item -LiteralPath $PSCommandPath -Destination "$up\update.ps1"    # for -Recover: setup\ is one of the folders swapped
Set-Content -LiteralPath $journal -Encoding UTF8 -Value @($names | ForEach-Object { "$([int](Test-Path -LiteralPath "$Root\$_")) $_" })
try {
    foreach ($n in $names) {
        if (Test-Path -LiteralPath "$Root\$n") { Move-Whole "$Root\$n" "$old\$n" }
        Move-Whole "$new\$n" "$Root\$n"
    }
} catch {
    $why = $_.Exception.GetBaseException().Message
    if (Undo) { Fail "The old version was kept, because a file could not be replaced: $why" }
    Fail "A file could not be replaced: $why Close the launcher and start it again to get the old version back."
}
Remove-Item -LiteralPath $journal -Force
Remove-Item -LiteralPath $zip, "$up\unzip", $new -Recurse -Force -ErrorAction SilentlyContinue
Pct 100 "Updated to $($best.V)"
exit 0
