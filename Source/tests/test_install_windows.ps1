# Tests install.ps1 against fake Steam folders. Runs on Windows PowerShell 5.1 or pwsh (also on Linux).
$ErrorActionPreference = 'Stop'
$Repo = if ($env:INSTALL_ROOT) { $env:INSTALL_ROOT } else { (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path }   # INSTALL_ROOT: an unpacked release instead
$Inst = Join-Path $Repo 'install.ps1'
$Files = Join-Path $Repo 'GameFiles'
$T = Join-Path ([IO.Path]::GetTempPath()) ("konfus-test-" + [Guid]::NewGuid())
New-Item -ItemType Directory $T | Out-Null
$script:pass = 0; $script:fail = 0; $script:case = ''
function Ok { $script:pass++ }
function Bad($m) { Write-Host "FAIL [$($script:case)]: $m"; $script:fail++ }

function New-Game($lib) {
    $g = Join-Path $lib 'steamapps\common\Exanima'
    New-Item -ItemType Directory -Force $g | Out-Null
    New-Item -ItemType File -Force (Join-Path $g 'Exanima.exe') | Out-Null
    return $g
}
function New-Saves {
    $s = Join-Path $T ("saves" + [Guid]::NewGuid())
    New-Item -ItemType Directory -Force $s | Out-Null
    Set-Content (Join-Path $s 'Exanima001.rsg') 'save'
    return $s
}
function Same($a, $b) {
    if (-not (Test-Path $b)) { return $false }
    return ((Get-FileHash $a).Hash -eq (Get-FileHash $b).Hash)
}
function Check-Installed($g) {
    foreach ($f in Get-ChildItem -Recurse -File $Files) {
        $rel = $f.FullName.Substring($Files.Length + 1)
        if (-not (Same $f.FullName (Join-Path $g $rel))) { Bad "not installed: $rel"; return }
    }
    Ok
}
function Run([string[]]$extra) {
    $script:backups = Join-Path $T ("backups" + [Guid]::NewGuid())
    $a = @('-NoProfile', '-File', $Inst, '-Yes', '-SteamRoot', $script:root, '-SaveDir', $script:saves, '-BackupRoot', $script:backups, '-CoopDir', $script:coopDir) + $extra
    $exe = (Get-Process -Id $PID).Path
    & $exe @a *> (Join-Path $T 'out.txt')
    return $LASTEXITCODE
}

$script:coopDir = Join-Path $T 'no co-op here'   # never the real Documents
function New-CoopDir($name, $text) {   # a stand-in co-op folder: only the file our installer compares
    $d = Join-Path $T $name; New-Item -ItemType Directory -Force (Join-Path $d 'gui\game-files') | Out-Null
    Set-Content (Join-Path $d 'gui\game-files\winmm.dll') $text; return $d
}
try {
    # (a) default library, (e) saves backed up
    $script:case = 'a'; $script:root = Join-Path $T 'Steam A'; $g = New-Game $script:root; $script:saves = New-Saves
    if ((Run @()) -eq 0) { Check-Installed $g } else { Bad (Get-Content (Join-Path $T 'out.txt') -Raw) }
    $script:case = 'e'; if (Get-ChildItem -Recurse -File $script:backups -Filter 'Exanima001.rsg') { Ok } else { Bad 'no save backup' }
    # (f) second run
    $script:case = 'f'; Start-Sleep 1; if ((Run @()) -eq 0) { Check-Installed $g } else { Bad 'second run failed' }

    # (b) second library with spaces, listed in libraryfolders.vdf with escaped backslashes
    $script:case = 'b'; $script:root = Join-Path $T 'Steam B'; New-Item -ItemType Directory -Force (Join-Path $script:root 'steamapps') | Out-Null
    $lib = Join-Path $T 'Other Drive\Steam Library'; $g = New-Game $lib
    $esc = $lib.Replace('\', '\\')
    Set-Content (Join-Path $script:root 'steamapps\libraryfolders.vdf') "`"libraryfolders`"`n{`n`t`"1`"`n`t{`n`t`t`"path`"`t`t`"$esc`"`n`t}`n}`n"
    if ((Run @()) -eq 0) { Check-Installed $g } else { Bad (Get-Content (Join-Path $T 'out.txt') -Raw) }

    # (d) conflicts moved aside
    $script:case = 'd'; $script:root = Join-Path $T 'Steam D'; $g = New-Game $script:root
    New-Item -ItemType Directory -Force (Join-Path $g 'AnvilLoader'), (Join-Path $g 'emtk'), (Join-Path $g 'mods\Cruor') | Out-Null
    Set-Content (Join-Path $g 'winmm.dll') 'foreign'; Set-Content (Join-Path $g 'AnvilWinmmBase.dll') 'x'
    if ((Run @()) -ne 0) { Bad (Get-Content (Join-Path $T 'out.txt') -Raw) }
    foreach ($f in 'AnvilLoader', 'emtk', 'winmm.dll', 'AnvilWinmmBase.dll', 'mods\Cruor') {
        if (Get-ChildItem (Join-Path $g '_konfus-replaced') | Where-Object { Test-Path (Join-Path $_.FullName $f) }) { Ok } else { Bad "$f not moved aside" }
    }
    if (Test-Path (Join-Path $g 'AnvilLoader')) { Bad 'AnvilLoader still there' } else { Ok }
    Check-Installed $g

    # (m) Better Controls replaces Hearth Controller and Good Controller
    $script:case = 'm'; $script:root = Join-Path $T 'Steam M'; $g = New-Game $script:root
    $mods = Join-Path $g 'HearthLoader\Mods'; $gcc = Join-Path $g 'HearthLoader\Config\GoodController'
    New-Item -ItemType Directory -Force $mods, $gcc | Out-Null
    $old = 'HearthController.dll', 'HearthController.hearth.ini', 'TwinStickSpike.dll', 'TwinStickSpike.hearth.ini', 'GoodController.dll', 'GoodController.hearth.ini'
    foreach ($f in $old) { Set-Content (Join-Path $mods $f) 'old' }
    $bind = Join-Path $gcc 'Bindings.ini'
    [IO.File]::WriteAllText($bind, "[GoodController]`r`nVersion=1`r`n[Explore]`r`nA=Crouch,tap`r`n")
    $bindHash = (Get-FileHash $bind).Hash
    $hini = Join-Path $g 'HearthLoader\HearthLoader.ini'
    [IO.File]::WriteAllText($hini, "[Loader]`r`nModsFolder=HearthLoader\Mods`r`nDisabledMods=HearthController,GoodController,Cruor`r`nLogsToKeep=10`r`n")
    if ((Run @()) -ne 0) { Bad (Get-Content (Join-Path $T 'out.txt') -Raw) }
    foreach ($f in $old) {
        $aside = Get-ChildItem -ErrorAction SilentlyContinue (Join-Path $g '_konfus-replaced') | Where-Object { Test-Path (Join-Path $_.FullName "HearthLoader\Mods\$f") }
        if (-not (Test-Path (Join-Path $mods $f)) -and $aside) { Ok } else { Bad "$f not moved aside" }
    }
    if ((Get-FileHash $bind).Hash -eq $bindHash) { Ok } else { Bad 'Bindings.ini changed' }
    if ([IO.File]::ReadAllText($hini) -match "DisabledMods=BloodGalore`r`n") { Ok } else { Bad "DisabledMods not cleaned: $([IO.File]::ReadAllText($hini))" }
    if (Test-Path (Join-Path $mods 'BetterControls.dll')) { Ok } else { Bad 'BetterControls.dll not installed' }

    # (n) Blood Galore replaces our Cruor port
    $script:case = 'n'; $script:root = Join-Path $T 'Steam N'; $g = New-Game $script:root
    $mods = Join-Path $g 'HearthLoader\Mods'; New-Item -ItemType Directory -Force (Join-Path $mods 'Cruor') | Out-Null
    foreach ($f in 'CruorHearth.dll', 'CruorHearth.hearth.ini', 'Cruor\cruor.dll') { Set-Content (Join-Path $mods $f) 'old' }
    if ((Run @()) -ne 0) { Bad (Get-Content (Join-Path $T 'out.txt') -Raw) }
    foreach ($f in 'CruorHearth.dll', 'CruorHearth.hearth.ini', 'Cruor\cruor.dll') {
        $aside = Get-ChildItem -ErrorAction SilentlyContinue (Join-Path $g '_konfus-replaced') | Where-Object { Test-Path (Join-Path $_.FullName "HearthLoader\Mods\$f") }
        if (-not (Test-Path (Join-Path $mods $f)) -and $aside) { Ok } else { Bad "$f not moved aside" }
    }
    if ((Test-Path (Join-Path $mods 'BloodGalore.dll')) -and (Test-Path (Join-Path $mods 'BloodGalore\cruor.dll'))) { Ok } else { Bad 'Blood Galore not installed' }

    # (k) two runs in the same second keep both moved-aside files
    $script:case = 'k'; Set-Content (Join-Path $g 'winmm.dll') 'first'; Run @() | Out-Null; Set-Content (Join-Path $g 'winmm.dll') 'second'
    if ((Run @()) -ne 0) { Bad 'second quick run failed' }
    $got = (Get-ChildItem -Recurse -File (Join-Path $g '_konfus-replaced') -Filter 'winmm.dll' | ForEach-Object { (Get-Content $_.FullName).Trim() }) -join ','
    if ($got -match 'first' -and $got -match 'second') { Ok } else { Bad "moved-aside files lost: $got" }

    # (h) uninstall keeps Config
    $script:case = 'h'; $cfg = Join-Path $g 'HearthLoader\Config\X'; New-Item -ItemType Directory -Force $cfg | Out-Null; Set-Content (Join-Path $cfg 'x.ini') 'k'
    if ((Run @('-Uninstall')) -ne 0) { Bad 'uninstall failed' }
    if (Test-Path (Join-Path $cfg 'x.ini')) { Ok } else { Bad 'Config lost' }
    if ((Test-Path (Join-Path $g 'winmm.dll')) -or (Test-Path (Join-Path $g 'HearthLoader\HearthCore.dll'))) { Bad 'loader still installed' } else { Ok }

    # (c1-c5) co-op: the co-op launcher's winmm.dll becomes winmm-coop.dll; ours stays winmm.dll
    function Txt($f) { if (Test-Path $f) { (Get-Content $f -Raw).Trim() } else { '<none>' } }
    function Aside-Texts($g, $name) { (Get-ChildItem -Recurse -File -ErrorAction SilentlyContinue (Join-Path $g '_konfus-replaced') -Filter $name | ForEach-Object { (Get-Content $_.FullName -Raw).Trim() }) -join ',' }
    $ours = Join-Path $Files 'winmm.dll'
    $script:case = 'c1 co-op installed'; $script:root = Join-Path $T 'Steam C'; $g = New-Game $script:root
    Run @() | Out-Null
    $script:coopDir = New-CoopDir 'Co-op C' 'coop-winmm'; Set-Content (Join-Path $g 'winmm.dll') 'coop-winmm'
    if ((Run @()) -ne 0) { Bad (Get-Content (Join-Path $T 'out.txt') -Raw) }
    if (Same $ours (Join-Path $g 'winmm.dll')) { Ok } else { Bad 'winmm.dll is not ours' }
    if ((Txt (Join-Path $g 'winmm-coop.dll')) -eq 'coop-winmm') { Ok } else { Bad "winmm-coop.dll: $(Txt (Join-Path $g 'winmm-coop.dll'))" }
    if (-not (Aside-Texts $g 'winmm*.dll')) { Ok } else { Bad "winmm moved aside: $(Aside-Texts $g 'winmm*.dll')" }
    $script:case = 'c2 rerun is a no-op'; $before = @(Get-ChildItem -Recurse -File -ErrorAction SilentlyContinue (Join-Path $g '_konfus-replaced')).Count
    if ((Run @()) -ne 0) { Bad 'rerun failed' }
    if ((Same $ours (Join-Path $g 'winmm.dll')) -and (Txt (Join-Path $g 'winmm-coop.dll')) -eq 'coop-winmm') { Ok } else { Bad 'files changed' }
    if (@(Get-ChildItem -Recurse -File -ErrorAction SilentlyContinue (Join-Path $g '_konfus-replaced')).Count -eq $before) { Ok } else { Bad 'files were moved aside' }
    $script:case = 'c3 co-op reinstalled'; Set-Content (Join-Path $g 'winmm.dll') 'coop-winmm-2'
    if ((Run @()) -ne 0) { Bad 'run failed' }
    if ((Same $ours (Join-Path $g 'winmm.dll')) -and (Txt (Join-Path $g 'winmm-coop.dll')) -eq 'coop-winmm-2') { Ok } else { Bad "winmm-coop.dll: $(Txt (Join-Path $g 'winmm-coop.dll'))" }
    if ((Aside-Texts $g 'winmm-coop.dll') -eq 'coop-winmm') { Ok } else { Bad "old winmm-coop.dll not moved aside: $(Aside-Texts $g 'winmm-coop.dll')" }
    $script:case = 'c4 uninstall keeps co-op working'
    if ((Run @('-Uninstall')) -ne 0) { Bad 'uninstall failed' }
    if ((Txt (Join-Path $g 'winmm.dll')) -eq 'coop-winmm-2' -and -not (Test-Path (Join-Path $g 'winmm-coop.dll'))) { Ok } else { Bad "winmm.dll: $(Txt (Join-Path $g 'winmm.dll'))" }
    $script:case = 'c5 co-op uninstalled'; $script:coopDir = Join-Path $T 'no co-op here'; $script:root = Join-Path $T 'Steam C5'; $g = New-Game $script:root
    Run @() | Out-Null; Set-Content (Join-Path $g 'winmm-coop.dll') 'left-over'
    if ((Run @()) -ne 0) { Bad 'run failed' }
    if (-not (Test-Path (Join-Path $g 'winmm-coop.dll')) -and (Aside-Texts $g 'winmm-coop.dll') -eq 'left-over') { Ok } else { Bad 'winmm-coop.dll not moved aside' }
    if (Same $ours (Join-Path $g 'winmm.dll')) { Ok } else { Bad 'winmm.dll is not ours' }

    # (c6) an older Hearth/Konfus winmm.dll (not this package's) with the co-op mod: replaced, not taken for the co-op loader
    function Old-Hearth($f) { [IO.File]::WriteAllBytes($f, [Text.Encoding]::Unicode.GetBytes('old build HearthLoader\HearthCore.dll')) }
    $script:case = 'c6 update with co-op'; $script:root = Join-Path $T 'Steam C6'; $g = New-Game $script:root
    Run @() | Out-Null
    $script:coopDir = New-CoopDir 'Co-op C6' 'coop-winmm'; Set-Content (Join-Path $g 'winmm.dll') 'coop-winmm'; Run @() | Out-Null
    Old-Hearth (Join-Path $g 'winmm.dll')
    if ((Run @()) -ne 0) { Bad 'run failed' }
    if ((Same $ours (Join-Path $g 'winmm.dll')) -and (Txt (Join-Path $g 'winmm-coop.dll')) -eq 'coop-winmm') { Ok } else { Bad "winmm-coop.dll: $(Txt (Join-Path $g 'winmm-coop.dll'))" }
    # (c7) co-op reinstalled, then uninstall without our repair: the co-op mod's new loader stays
    $script:case = 'c7 uninstall after co-op reinstall'; Set-Content (Join-Path $g 'winmm.dll') 'coop-winmm-new'
    if ((Run @('-Uninstall')) -ne 0) { Bad 'uninstall failed' }
    if ((Txt (Join-Path $g 'winmm.dll')) -eq 'coop-winmm-new' -and -not (Test-Path (Join-Path $g 'winmm-coop.dll'))) { Ok } else { Bad "winmm.dll: $(Txt (Join-Path $g 'winmm.dll')), winmm-coop.dll: $(Txt (Join-Path $g 'winmm-coop.dll'))" }
    # (c8) uninstall with a left-over winmm-coop.dll and no co-op mod: not put back
    $script:case = 'c8 uninstall left-over'; $script:coopDir = Join-Path $T 'no co-op here'; $script:root = Join-Path $T 'Steam C8'; $g = New-Game $script:root
    Run @() | Out-Null; Set-Content (Join-Path $g 'winmm-coop.dll') 'left-over'
    if ((Run @('-Uninstall')) -ne 0) { Bad 'uninstall failed' }
    if (-not (Test-Path (Join-Path $g 'winmm.dll')) -and -not (Test-Path (Join-Path $g 'winmm-coop.dll'))) { Ok } else { Bad "winmm.dll: $(Txt (Join-Path $g 'winmm.dll'))" }

    # (d1-d4) co-op download step, with a local stand-in zip (never the network)
    $zsrc = Join-Path $T 'coopzip'; New-Item -ItemType Directory -Force (Join-Path $zsrc 'gui\game-files') | Out-Null
    Set-Content (Join-Path $zsrc 'Exanima Co-op.exe') 'stand-in'
    Set-Content (Join-Path $zsrc 'gui\game-files\winmm.dll') 'coop-winmm'; Set-Content (Join-Path $zsrc 'gui\game-files\exanima_coop.dll') 'coop-dll'
    $zip = Join-Path $T 'coop-fake.zip'; Compress-Archive -Path (Join-Path $zsrc '*') -DestinationPath $zip
    $zsha = (Get-FileHash -Algorithm SHA256 $zip).Hash.ToLower()
    $script:root = Join-Path $T 'Steam DL'; $g = New-Game $script:root
    $cdir = Join-Path $T 'My Docs\Exanima Co-op'
    $script:case = 'd1 coop default no'; $script:coopDir = $cdir
    if ((Run @()) -ne 0) { Bad 'run failed' }
    $out = Get-Content (Join-Path $T 'out.txt') -Raw
    if (-not (Test-Path $cdir) -and $out -notmatch 'Downloading') { Ok } else { Bad 'co-op step ran without -Coop' }
    $script:case = 'd2 coop yes'
    if ((Run @('-Coop', '-CoopZip', $zip, '-CoopSha256', $zsha)) -ne 0) { Bad (Get-Content (Join-Path $T 'out.txt') -Raw) }
    $out = Get-Content (Join-Path $T 'out.txt') -Raw
    if (Test-Path (Join-Path $cdir 'Exanima Co-op.exe')) { Ok } else { Bad "not unzipped: $out" }
    if ($out -match 'Exanima Co-op\.exe' -and $out -match 'Install' -and $out -match 'install\.bat') { Ok } else { Bad "no next steps: $out" }
    # the co-op launcher will not install next to our loader: ours is moved aside until the next run
    if (-not (Test-Path (Join-Path $g 'winmm.dll'))) { Ok } else { Bad 'our winmm.dll is still in the game folder' }
    $script:case = 'd2b after the co-op Install'; Copy-Item (Join-Path $cdir 'gui\game-files\winmm.dll') (Join-Path $g 'winmm.dll')
    if ((Run @()) -ne 0) { Bad 'run failed' }
    if ((Same $ours (Join-Path $g 'winmm.dll')) -and (Txt (Join-Path $g 'winmm-coop.dll')) -eq 'coop-winmm') { Ok } else { Bad "winmm-coop.dll: $(Txt (Join-Path $g 'winmm-coop.dll'))" }
    $script:case = 'd3 same version present'; $stamp = (Get-Item (Join-Path $cdir 'Exanima Co-op.exe')).LastWriteTimeUtc
    Start-Sleep 1
    if ((Run @('-Coop', '-CoopZip', $zip, '-CoopSha256', $zsha)) -ne 0) { Bad 'run failed' }
    $out = Get-Content (Join-Path $T 'out.txt') -Raw
    if ($out -match 'already' -and (Get-Item (Join-Path $cdir 'Exanima Co-op.exe')).LastWriteTimeUtc -eq $stamp) { Ok } else { Bad "unzipped again: $out" }
    if ((Same $ours (Join-Path $g 'winmm.dll')) -and (Test-Path (Join-Path $g 'winmm-coop.dll'))) { Ok } else { Bad 'set-up co-op was undone' }
    $script:case = 'd4 bad checksum'; $cdir2 = Join-Path $T 'My Docs\Co-op 2'; $script:coopDir = $cdir2
    $tmpBefore = @(Get-ChildItem ([IO.Path]::GetTempPath()) -Filter 'konfus-coop-*' -ErrorAction SilentlyContinue).Count
    if ((Run @('-Coop', '-CoopZip', $zip, '-CoopSha256', ('0' * 64))) -ne 0) { Bad 'bad checksum gave an error exit' }
    $out = Get-Content (Join-Path $T 'out.txt') -Raw
    if (-not (Test-Path $cdir2) -and $out -match 'did not match' -and $out -match 'Done') { Ok } else { Bad "bad checksum not handled: $out" }
    if (@(Get-ChildItem ([IO.Path]::GetTempPath()) -Filter 'konfus-coop-*' -ErrorAction SilentlyContinue).Count -eq $tmpBefore) { Ok } else { Bad 'temp files left' }
    Check-Installed $g

    # (d5) a co-op folder that the installer did not make: moved aside, not deleted
    $script:case = 'd5 own co-op folder'; $cdir3 = Join-Path $T 'My Docs\Own Co-op'; $script:coopDir = $cdir3; New-Item -ItemType Directory -Force $cdir3 | Out-Null
    Set-Content (Join-Path $cdir3 'mine.txt') 'keep'
    if ((Run @('-Coop', '-CoopZip', $zip, '-CoopSha256', $zsha)) -ne 0) { Bad 'run failed' }
    $old = Get-ChildItem (Join-Path $T 'My Docs') -Directory -Filter 'Own Co-op.old-*'
    if ($old -and (Test-Path (Join-Path $old[0].FullName 'mine.txt')) -and (Test-Path (Join-Path $cdir3 'Exanima Co-op.exe'))) { Ok } else { Bad "old folder not kept: $(Get-Content (Join-Path $T 'out.txt') -Raw)" }

    # (j) -GameDir and a missing game
    $script:case = 'j'; $g = New-Game (Join-Path $T 'manual'); $script:root = Join-Path $T 'NoSteam'
    if ((Run @('-GameDir', $g)) -eq 0) { Check-Installed $g } else { Bad '-GameDir failed' }
    if (((Run @()) -ne 0) -and ((Get-Content (Join-Path $T 'out.txt') -Raw) -match 'not find')) { Ok } else { Bad 'missing game not reported' }
}
finally {
    Remove-Item -Recurse -Force $T
}
Write-Host "install.ps1: $($script:pass) passed, $($script:fail) failed"
if ($script:fail -ne 0) { exit 1 }
exit 0   # not the last installer run's code (some runs are meant to fail)
