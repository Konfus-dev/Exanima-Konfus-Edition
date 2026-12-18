@echo off
rem Exanima: Konfus Edition - Windows installer. Double-click to install.
rem Options: -GameDir "D:\Games\Exanima"   -Uninstall   -Yes
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" %*
pause
