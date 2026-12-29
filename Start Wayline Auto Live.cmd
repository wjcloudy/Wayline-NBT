@echo off
setlocal
cd /d "%~dp0"
set "bundled=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if exist "%bundled%" (
  "%bundled%" -I "tools\dhu\live_car.py"
) else (
  where py.exe >nul 2>&1
  if errorlevel 1 (
    python.exe -I "tools\dhu\live_car.py"
  ) else (
    py.exe -3 -I "tools\dhu\live_car.py"
  )
)
if errorlevel 1 (
  echo Check START.html in the Android Auto test kit or docs\AndroidAuto.md in the project.
  pause
  exit /b 1
)
endlocal
