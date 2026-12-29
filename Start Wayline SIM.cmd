@echo off
setlocal
powershell.exe -NoLogo -NoProfile -File "%~dp0tools\dhu\replay.ps1"
if errorlevel 1 (
  echo See docs\DesktopHeadUnit.md for the USB test requirements.
  pause
  exit /b 1
)
endlocal
