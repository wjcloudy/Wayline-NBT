$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Join-Path $PSScriptRoot '../..')
$py = "$HOME/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
if(!(Test-Path -LiteralPath $py)) {$py=(Get-Command python.exe).Source}
New-Item -Path 'build/dhu/live/controller' -ItemType Directory -Force | Out-Null
$base=(Resolve-Path 'build/dhu/live').Path
$token=[guid]::NewGuid().ToString('N')
if ((Test-Path "$base/host.id") -and (Test-Path "$base/state") -and ((Get-Content "$base/state" -Raw).Trim() -ne "stopped")) {
    [IO.File]::WriteAllText("$base/host.id","stopped")
    for ($i=0; $i -lt 48; $i++) {
        if ((Get-Content "$base/state" -Raw).Trim() -eq "stopped") {break}
        Start-Sleep -Milliseconds 200
    }
}
[IO.File]::WriteAllText("$base/host.id",$token)
$p=Start-Process -FilePath $py -ArgumentList @('-u','tools/dhu/bridge.py','host') -WindowStyle Hidden -WorkingDirectory (Get-Location).Path -PassThru -RedirectStandardOutput "$base/host-$token.log" -RedirectStandardError "$base/host-$token.err"
[IO.File]::WriteAllText("$base/host.pid",[string]$p.Id)
for ($i=0; $i -lt 60; $i++) {
    Start-Sleep -Milliseconds 200
    if ($p.HasExited -or ((Test-Path "$base/state") -and (Get-Content "$base/state" -Raw).Trim() -eq "waiting")) {break}
}
Get-Content "$base/host-$token.log" -Tail 5
if($p.HasExited){Get-Content "$base/host-$token.err" -Tail 12;throw 'DHU bridge exited'}
