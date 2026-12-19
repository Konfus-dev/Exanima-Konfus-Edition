<#
  Exanima: Konfus Edition - Windows installer. Double-click install.bat, or run:
    powershell -ExecutionPolicy Bypass -File install.ps1 [-GameDir DIR] [-Uninstall] [-Yes] [-Coop | -NoCoop]

  Finds Exanima through Steam, backs up your saves, moves older loaders (Anvil, EMTK)
  into <game>\_konfus-replaced\<date>\ and copies GameFiles\ into the game folder.
  Nothing is deleted.
#>
param(
    [string]$GameDir = '',
    [switch]$Uninstall,
    [switch]$Yes,
    [switch]$Coop,             # also get the co-op mod, without asking
    [switch]$NoCoop,           # do not ask about the co-op mod
    [string]$CoopDir = '',     # where the co-op mod goes (default: Documents\Exanima Co-op)
    [string]$CoopZip = '',     # for tests: use this file, not the download
    [string]$CoopSha256 = '',  # for tests: the hash of -CoopZip
    [string]$SteamRoot = '',   # for tests / unusual setups
    [string]$SaveDir = '',     # for tests / unusual setups
    [string]$BackupRoot = ''   # for tests / unusual setups
)
$ErrorActionPreference = 'Stop'
$Here = $PSScriptRoot
$Files = Join-Path $Here 'GameFiles'
$Stamp = Get-Date -Format 'yyyy-MM-dd_HHmmss'

# The co-op mod (Unofficial Exanima Multiplayer Mod by Veliathon). Not part of Konfus Edition: on request,
# the installer downloads the author's own release. Change these three together, in one commit.
$CoopVersion = '0.7.1'
$CoopUrl = 'https://github.com/Veliathon/UnofficialExanimaMPMod/releases/download/v0.7.1/UEMM-0.7.1.zip'
$CoopHash = '1a19293ba9ff00b9ef27387e5df055cf5fde6ca502619f9ec5d9041a4159eb49'
$CoopPage = 'https://github.com/Veliathon/UnofficialExanimaMPMod'

function Fail($msg) { Write-Host "ERROR: $msg" -ForegroundColor Red; exit 1 }

if (-not (Test-Path (Join-Path $Files 'HearthLoader'))) { Fail 'GameFiles is missing next to this script - download the whole repo.' }

# ---- find Steam libraries and the game ----
function Get-SteamRoots {
    $roots = @()
    if ($SteamRoot) { return @($SteamRoot) }
    try {
        $p = (Get-ItemProperty -Path 'HKCU:\Software\Valve\Steam' -Name SteamPath -ErrorAction Stop).SteamPath
        if ($p) { $roots += ($p -replace '/', '\') }
    } catch { }
    $pf = [Environment]::GetEnvironmentVariable('ProgramFiles(x86)')
    if ($pf) { $roots += (Join-Path $pf 'Steam') }
    return $roots
}
function Get-Libraries {
    $libs = New-Object System.Collections.Generic.List[string]
    foreach ($r in Get-SteamRoots) {
        if (-not (Test-Path $r)) { continue }
        if (-not $libs.Contains($r)) { $libs.Add($r) }
        $vdf = Join-Path $r 'steamapps\libraryfolders.vdf'
        if (Test-Path $vdf) {
            foreach ($line in Get-Content $vdf) {
                if ($line -match '^\s*"path"\s*"(.*)"\s*$') {
                    $p = $Matches[1].Replace('\\', '\')
                    if (-not $libs.Contains($p)) { $libs.Add($p) }
                }
            }
        }
    }
    return $libs
}
if (-not $GameDir) {
    foreach ($lib in Get-Libraries) {
        $g = Join-Path $lib 'steamapps\common\Exanima'
        if (Test-Path (Join-Path $g 'Exanima.exe')) { $GameDir = $g; break }
    }
    if (-not $GameDir) { Fail 'could not find Exanima in your Steam libraries. Run again with -GameDir "C:\path\to\Exanima"' }
}
if (-not (Test-Path (Join-Path $GameDir 'Exanima.exe'))) { Fail "could not find Exanima.exe in $GameDir" }
$GameDir = (Resolve-Path $GameDir).Path

if (Get-Process -Name Exanima -ErrorAction SilentlyContinue) { Fail 'Exanima is running - close it first.' }

Write-Host "Exanima folder: $GameDir"
if (-not $Yes) {
    $what = 'Install'; if ($Uninstall) { $what = 'Uninstall' }
    $a = Read-Host "$what Exanima: Konfus Edition there? [y/N]"
    if ($a -notmatch '^(y|yes)$') { Write-Host 'Nothing changed.'; exit 0 }
}

$Aside = Join-Path $GameDir (Join-Path '_konfus-replaced' $Stamp)
$n = 1
while (Test-Path $Aside) { $n++; $Aside = Join-Path $GameDir (Join-Path '_konfus-replaced' "$($Stamp)_$n") }
function Move-Aside($rel) {
    $src = Join-Path $GameDir $rel
    if (-not (Test-Path $src)) { return }
    $dst = Join-Path $Aside $rel
    New-Item -ItemType Directory -Force (Split-Path $dst -Parent) | Out-Null
    Move-Item -LiteralPath $src -Destination $dst
    Write-Host "  moved aside: $rel"
}
function Same-File($a, $b) {
    if (-not (Test-Path $a) -or -not (Test-Path $b)) { return $false }
    return ((Get-FileHash $a).Hash -eq (Get-FileHash $b).Hash)
}

# Co-op: the co-op launcher puts its own winmm.dll here. Ours chain-loads it as winmm-coop.dll,
# so both mods start. Safe to run any number of times.
# A Hearth loader (ours of any version, or Hearth's own) names HearthLoader\HearthCore.dll in UTF-16.
function Is-Hearth($f) {
    if (-not (Test-Path -LiteralPath $f)) { return $false }
    $s = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($f))
    return $s.Replace([string][char]0, '').Contains('HearthCore.dll')
}
if (-not $CoopDir) { $CoopDir = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Exanima Co-op' }

# File checks by a name written (UTF-16) inside the file: Hearth's winmm.dll loaders (ours of older builds,
# or Hearth's own) name HearthCore.dll; our OpenAL64.dll names OpenAL64-real.dll.
function Has-Text($f, $text) {
    if (-not (Test-Path -LiteralPath $f)) { return $false }
    $s = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($f))
    return $s.Replace([string][char]0, '').Contains($text)
}
function Is-Hearth($f) { return (Has-Text $f 'HearthCore.dll') }
function Is-OurOpenAL($f) { return (Has-Text $f 'OpenAL64-real.dll') }

# Konfus Edition starts Hearth from its own OpenAL64.dll, so winmm.dll is left to the co-op mod (or Windows).
# A Hearth winmm.dll goes; a co-op loader that an older Konfus build renamed to winmm-coop.dll gets its name back.
function Fix-Winmm {
    $w = Join-Path $GameDir 'winmm.dll'; $wc = Join-Path $GameDir 'winmm-coop.dll'
    if ((Is-Hearth $w) -or (Test-Path (Join-Path $GameDir 'AnvilWinmmBase.dll'))) { Move-Aside 'winmm.dll' }
    if (Test-Path $wc) {
        if (Test-Path $w) { Move-Aside 'winmm-coop.dll' }
        else { Move-Item -LiteralPath $wc -Destination $w; Write-Host '  co-op mod: winmm-coop.dll is its winmm.dll again' }
    }
}

# ---- saves ----
if (-not $SaveDir) { $SaveDir = Join-Path $env:APPDATA 'Exanima' }
if (-not $BackupRoot) { $BackupRoot = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Exanima-save-backups' }
if (Test-Path $SaveDir) {
    $b = Join-Path $BackupRoot $Stamp
    New-Item -ItemType Directory -Force $b | Out-Null
    Copy-Item -Recurse -Force (Join-Path $SaveDir '*') $b
    Write-Host "Saves backed up to: $b"
} else {
    Write-Host "No saves found to back up (that's fine for a new install)."
}

# ---- uninstall ----
if ($Uninstall) {
    Fix-Winmm
    $o = Join-Path $GameDir 'OpenAL64.dll'; $r = Join-Path $GameDir 'OpenAL64-real.dll'
    if (Is-OurOpenAL $o) { Move-Aside 'OpenAL64.dll' }
    if ((Test-Path $r) -and -not (Test-Path $o)) { Move-Item -LiteralPath $r -Destination $o; Write-Host '  OpenAL64-real.dll is OpenAL64.dll again' }
    $hl = Join-Path $GameDir 'HearthLoader'
    if (Test-Path $hl) {
        foreach ($e in Get-ChildItem $hl) {
            if ($e.Name -eq 'Config') { continue }
            Move-Aside (Join-Path 'HearthLoader' $e.Name)
        }
    }
    Write-Host "Uninstalled. Your mod settings stay in HearthLoader\Config; removed files are in $Aside."
    exit 0
}

# ---- install ----
Fix-Winmm   # first: it looks for Anvil's files
foreach ($c in 'AnvilLoader', 'AnvilWinmmBase.dll', 'emtk', 'mods\Cruor', 'Play Exanima with Cruor.vbs') { Move-Aside $c }
# Better Controls replaces Hearth Controller, the twin-stick trial and Good Controller (its settings carry over)
foreach ($c in 'HearthController.dll', 'HearthController.hearth.ini', 'TwinStickSpike.dll', 'TwinStickSpike.hearth.ini', 'GoodController.dll', 'GoodController.hearth.ini') { Move-Aside (Join-Path 'HearthLoader\Mods' $c) }
# Blood Galore replaces our Cruor port (its settings carry over)
foreach ($c in 'CruorHearth.dll', 'CruorHearth.hearth.ini', 'Cruor') { Move-Aside (Join-Path 'HearthLoader\Mods' $c) }
$hini = Join-Path $GameDir 'HearthLoader\HearthLoader.ini'
if (Test-Path $hini) {   # forget the replaced mods in the switched-off list (a switched-off Cruor stays off as Blood Galore)
    $txt = [IO.File]::ReadAllText($hini)
    $new = [regex]::Replace($txt, '(?m)^DisabledMods=([^\r\n]*)', {
        param($m)
        $keep = $m.Groups[1].Value -split '[,; ]+' | Where-Object { $_ -and $_ -ne 'HearthController' -and $_ -ne 'TwinStickSpike' -and $_ -ne 'GoodController' } | ForEach-Object { if ($_ -eq 'Cruor') { 'BloodGalore' } else { $_ } }
        'DisabledMods=' + ($keep -join ',')
    })
    if ($new -ne $txt) { [IO.File]::WriteAllText($hini, $new) }
}
$o = Join-Path $GameDir 'OpenAL64.dll'; $r = Join-Path $GameDir 'OpenAL64-real.dll'
if ((Test-Path $o) -and -not (Is-OurOpenAL $o)) {   # the game's own (new install, or put back by Steam's file check)
    Move-Aside 'OpenAL64-real.dll'
    Move-Item -LiteralPath $o -Destination $r
    Write-Host '  the game''s OpenAL64.dll is now OpenAL64-real.dll (ours starts Hearth and passes sound on to it)'
}
foreach ($c in 'HearthLoader\HearthCore.dll') {
    $mine = Join-Path $Files $c; $theirs = Join-Path $GameDir $c
    if ((Test-Path $theirs) -and -not (Same-File $mine $theirs)) { Move-Aside $c }
}
Copy-Item -Recurse -Force (Join-Path $Files '*') $GameDir
Write-Host 'Installed Hearth Loader and the mods.'
if (-not (Test-Path $r)) { Write-Host 'Warning: OpenAL64-real.dll is missing, so the game has no sound. In Steam, use "Verify integrity of game files", then run this installer again.' -ForegroundColor Yellow }

# ---- co-op (optional, third-party) ----
function Install-Coop {
    $verFile = Join-Path $CoopDir 'konfus-coop-version.txt'
    if (Test-Path -LiteralPath $CoopDir) {
        $have = 'an unknown version'
        if (Test-Path -LiteralPath $verFile) { $have = (Get-Content -LiteralPath $verFile -Raw).Trim() }
        if ($have -eq $CoopVersion) { Write-Host "The co-op mod $CoopVersion is already in $CoopDir."; return $true }
        if (-not $Coop) {
            $a = Read-Host "$CoopDir has the co-op mod ($have). Move it aside and put $CoopVersion there? [y/N]"
            if ($a -notmatch '^(y|yes)$') { Write-Host 'The co-op mod did not change.'; return $true }
        }
    }
    $tmp = Join-Path ([IO.Path]::GetTempPath()) ('konfus-coop-' + [Guid]::NewGuid())
    New-Item -ItemType Directory $tmp | Out-Null
    try {
        $zip = Join-Path $tmp "UEMM-$CoopVersion.zip"
        $want = $CoopHash
        if ($CoopZip) { Copy-Item -LiteralPath $CoopZip $zip; if ($CoopSha256) { $want = $CoopSha256 } }
        else {
            Write-Host "Downloading the co-op mod $CoopVersion from $CoopUrl"
            try {
                [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
                $pp = $ProgressPreference; $ProgressPreference = 'SilentlyContinue'
                Invoke-WebRequest -UseBasicParsing -Uri $CoopUrl -OutFile $zip
                $ProgressPreference = $pp
            } catch { Write-Host "Could not download the co-op mod: $($_.Exception.Message)" -ForegroundColor Yellow; return $false }
        }
        if ((Get-FileHash -Algorithm SHA256 $zip).Hash.ToLower() -ne $want.ToLower()) {
            Write-Host 'The downloaded co-op file did not match the expected checksum. It was deleted and not installed.' -ForegroundColor Yellow
            return $false
        }
        if (Test-Path -LiteralPath $CoopDir) {   # nothing is deleted: the old folder is kept beside it
            $old = "$CoopDir.old-$Stamp"
            Move-Item -LiteralPath $CoopDir -Destination $old
            Write-Host "Moved the old co-op folder to $old"
        }
        New-Item -ItemType Directory -Force $CoopDir | Out-Null
        Expand-Archive -LiteralPath $zip -DestinationPath $CoopDir -Force
        Set-Content -LiteralPath $verFile $CoopVersion
        Write-Host "Put the co-op mod $CoopVersion in $CoopDir."
        return $true
    } catch {
        Write-Host "Could not install the co-op mod: $($_.Exception.Message)" -ForegroundColor Yellow; return $false
    } finally {
        Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $tmp
    }
}
$wantCoop = $Coop
if (-not $Coop -and -not $NoCoop -and -not $Yes) {
    Write-Host ''
    Write-Host "Co-op: the Unofficial Exanima Multiplayer Mod by Veliathon ($CoopPage)."
    Write-Host 'It is not part of Konfus Edition. It is unofficial, AI-written, under its own license, and Nexus flags it.'
    $a = Read-Host 'Also download it (co-op, third-party)? [y/N]'
    $wantCoop = $a -match '^(y|yes)$'
}
Write-Host ''
if ($wantCoop -and (Install-Coop)) {
    Write-Host 'Done. To play co-op:'
    Write-Host "  1. Start `"Exanima Co-op.exe`" in $CoopDir and click Install."
    Write-Host '  2. Start co-op games from Exanima Co-op.exe. Start Exanima from Steam to play alone.'
    Write-Host '  Konfus Edition operates in both.'
} else {
    if ($wantCoop) { Write-Host 'Konfus Edition is installed. The co-op mod is not.' }
    Write-Host 'Done. Start Exanima from Steam and press F10 for the mod menu.'
}
exit 0
