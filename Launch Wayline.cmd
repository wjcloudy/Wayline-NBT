@echo off
cd /d "%~dp0"
wsl.exe -- bash run.sh %*
if errorlevel 1 pause

