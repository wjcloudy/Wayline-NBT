$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Join-Path $PSScriptRoot '../..')
New-Item -Path "build/dhu/live" -ItemType Directory -Force | Out-Null
$token = [guid]::NewGuid().ToString('N')
$base = (Resolve-Path 'build/dhu/live').Path
[IO.File]::WriteAllText("$base/run.id",$token)
[IO.File]::WriteAllText("$base/profile","low")
[IO.File]::WriteAllText("$base/scene","approach")
$p=Start-Process -FilePath "wsl.exe" -ArgumentList @('--','bash','tools/dhu/nbt.sh') -WindowStyle Hidden -WorkingDirectory (Get-Location).Path -PassThru -RedirectStandardOutput "$base/nbt-$token.log" -RedirectStandardError "$base/nbt-$token.err"
[IO.File]::WriteAllText("$base/nbt.pid",[string]$p.Id)
for ($i=0; $i -lt 105; $i++) {
    Start-Sleep -Milliseconds 200
    if ($p.HasExited) {break}
    if (Select-String -Quiet -LiteralPath "$base/nbt-$token.log" -SimpleMatch "Wayline service active") {
        Write-Output "Linux NBT simulation is supplying battery data."
        return
    }
}
if ((Get-Content -LiteralPath "$base/run.id" -Raw).Trim() -eq $token) {
    [IO.File]::WriteAllText("$base/run.id","stopped")
}
Get-Content -LiteralPath "$base/nbt-$token.err" -Tail 8
throw "The WSL Wayline worker did not supply simulated readings. See docs/DesktopHeadUnit.md."
