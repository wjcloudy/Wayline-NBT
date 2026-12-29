[CmdletBinding()]
param([switch]$Install,[switch]$ReuseCar)
$ErrorActionPreference="Stop"
Set-Location -LiteralPath (Join-Path $PSScriptRoot "../..")
$py="$HOME/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
if(!(Test-Path -LiteralPath $py)) {$py=(Get-Command python.exe).Source}
if(!(Test-Path "build/dhu/google-2.1/desktop-head-unit.exe")) {throw "Set up the Google DHU first. See docs/DesktopHeadUnit.md."}
if((adb -d get-state) -ne "device"){throw "Connect and authorise one USB debugging phone."}
if (!$ReuseCar) {
    if(!(Test-Path -LiteralPath "build/wayline")){throw "Build the Linux desktop app first. See docs/DesktopHeadUnit.md."}
    & "$PSScriptRoot/start-nbt.ps1"
} else {
    [IO.File]::WriteAllText((Join-Path (Get-Location) "build/dhu/live/profile"),"low")
    [IO.File]::WriteAllText((Join-Path (Get-Location) "build/dhu/live/scene"),"approach")
}
& "$PSScriptRoot/start-host.ps1"
if($Install -or !((adb -d shell pm path dev.wayline.dhu) -match '^package:')){
    & $py tools/dhu/bridge.py install
} else {
    & $py tools/dhu/bridge.py open
}
if($LASTEXITCODE -ne 0){throw "The Wayline SIM app could not be opened."}
& $py tools/dhu/bridge.py project
Start-Sleep -Seconds 4
& $py tools/dhu/bridge.py keys night
& $py tools/dhu/bridge.py status
Write-Host "Select Wayline SIM in Android Auto. Use 1 and 2 to rotate, Enter to select and Backspace to return."
Write-Host "The phone controls change the replay. The map has separate buttons for chargers and battery."
Write-Host "If the DHU is waiting, start the head unit server on the phone and relaunch projection."
