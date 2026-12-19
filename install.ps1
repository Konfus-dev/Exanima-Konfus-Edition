<#
  Exanima: Konfus Edition - Windows installer. Double-click install.bat, or run:
    powershell -ExecutionPolicy Bypass -File install.ps1 [-GameDir DIR] [-Uninstall] [-Yes]

  Finds Exanima through Steam, backs up your saves, moves older loaders (Anvil, EMTK)
  into <game>\_konfus-replaced\<date>\ and copies GameFiles\ into the game folder.
  Nothing is deleted.
#>
param(
    [string]$GameDir = '',
    [switch]$Uninstall,
    [switch]$Yes,
    [string]$SteamRoot = '',   # for tests / unusual setups
    [string]$SaveDir = '',     # for tests / unusual setups
    [string]$BackupRoot = ''   # for tests / unusual setups
)
$ErrorActionPreference = 'Stop'
$Here = $PSScriptRoot
$Files = Join-Path $Here 'GameFiles'
$Stamp = Get-Date -Format 'yyyy-MM-dd_HHmmss'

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
function Repair-Coop {
    $w = Join-Path $GameDir 'winmm.dll'; $wc = Join-Path $GameDir 'winmm-coop.dll'
    if (Test-Path (Join-Path $GameDir 'exanima_coop.dll')) {
        if ((Test-Path $w) -and -not (Same-File (Join-Path $Files 'winmm.dll') $w)) {
            Move-Aside 'winmm-coop.dll'
            Move-Item -LiteralPath $w -Destination $wc
            Write-Host '  co-op mod found: its winmm.dll is now winmm-coop.dll (our loader starts it)'
        }
    } elseif (Test-Path $wc) {
        Move-Aside 'winmm-coop.dll'   # the co-op mod was removed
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
    Move-Aside 'winmm.dll'
    $wc = Join-Path $GameDir 'winmm-coop.dll'
    if (Test-Path $wc) {   # give the co-op mod its loader back, so co-op still works alone
        Move-Item -LiteralPath $wc -Destination (Join-Path $GameDir 'winmm.dll')
        Write-Host '  co-op mod: winmm-coop.dll is its winmm.dll again'
    }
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
Repair-Coop
foreach ($c in 'winmm.dll', 'HearthLoader\HearthCore.dll') {
    $mine = Join-Path $Files $c; $theirs = Join-Path $GameDir $c
    if ((Test-Path $theirs) -and -not (Same-File $mine $theirs)) { Move-Aside $c }
}
Copy-Item -Recurse -Force (Join-Path $Files '*') $GameDir
Write-Host 'Installed Hearth Loader and the mods.'
Write-Host ''
Write-Host 'Done. Start Exanima from Steam and press F10 for the mod menu.'
exit 0
