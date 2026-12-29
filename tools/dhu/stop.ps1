[CmdletBinding()]
param()
$ErrorActionPreference="Stop"
Set-Location -LiteralPath (Join-Path $PSScriptRoot "../..")
$py="$HOME/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
if(!(Test-Path -LiteralPath $py)) {$py=(Get-Command python.exe).Source}
& $py tools/dhu/bridge.py stop
if($LASTEXITCODE -ne 0){throw "Could not stop the USB replay host."}
if(Test-Path -LiteralPath "build/dhu/live/state"){
    for($i=0;$i -lt 65;$i++){
        if((Get-Content -LiteralPath "build/dhu/live/state" -Raw).Trim() -eq "stopped"){break}
        Start-Sleep -Milliseconds 200
    }
}
if((Get-Command adb.exe -ErrorAction SilentlyContinue) -and ((adb -d get-state 2>$null) -eq "device")){
    adb -d shell am force-stop dev.wayline.dhu
    Write-Host "Stopped Wayline SIM on the USB phone."
}
Write-Host "The desktop replay has been asked to stop. You can now stop Android Auto's head unit server on the phone."
