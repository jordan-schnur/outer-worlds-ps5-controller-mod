@echo off
rem Double-click uninstaller: runs install.ps1 -Uninstall from this folder.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" -Uninstall %*
echo.
pause
