# Run the test and guide build locally with Windows Android tools and Ubuntu in WSL.
[CmdletBinding()]
param(
    [string] $Gradle = '',
    [string] $TestJars = '',
    [string] $UkZip = '',
    [string] $RegionalMaps = '',
    [switch] $OfflineGradle
)
$ErrorActionPreference = 'Stop'
function Invoke-WaylineCheck([string] $Program, [string[]] $Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program exited with $LASTEXITCODE" }
}
Push-Location (Join-Path $PSScriptRoot '../..')
$priorPW = $env:PW
try {
    if (-not $env:ANDROID_HOME) { throw 'Set ANDROID_HOME to the Windows Android SDK folder' }
    $tools = Join-Path $env:ANDROID_HOME 'build-tools/34.0.0'
    foreach ($file in @("$tools/apksigner.bat", "$tools/zipalign.exe", "$env:ANDROID_HOME/platforms/android-35/android.jar")) {
        if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file" }
    }
    if (-not $Gradle) { $Gradle = (Resolve-Path -LiteralPath './android-auto/gradlew.bat').Path }
    $wrapper = (Get-FileHash -LiteralPath './android-auto/gradle/wrapper/gradle-wrapper.jar' -Algorithm SHA256).Hash
    if ($wrapper -ne '498495120a03b9a6ab5d155f5de3c8f0d986a449153702fb80fc80e134484f17') { throw 'Unexpected Gradle wrapper' }

    # Keep optional full-data test inputs outside version control.
    $build = @('-p', 'android-auto', '--max-workers=3', '--console=plain', '--rerun-tasks')
    if ($OfflineGradle) { $build += '--offline' }
    if ($TestJars) { $build += "-PautoTestJars=$((Resolve-Path -LiteralPath $TestJars).Path)" }
    if ($UkZip) { $build += "-PwaylineUk=$((Resolve-Path -LiteralPath $UkZip).Path)" }
    if ($RegionalMaps) { $build += "-PwaylineRegions=$((Resolve-Path -LiteralPath $RegionalMaps).Path)" }
    $build += @(':app:testDebugUnitTest', ':app:lintDebug', ':app:assembleDebug')

    # Install the locked browser test dependency unless an existing copy was supplied.
    if (-not $env:PW) {
        Invoke-WaylineCheck npm.cmd @('ci','--prefix','tools/ci','--ignore-scripts','--no-audit','--no-fund')
        $env:PW = (Resolve-Path -LiteralPath 'tools/ci/node_modules/playwright').Path
    }
    if (-not $env:CHROME) { Invoke-WaylineCheck node.exe @((Join-Path $env:PW 'cli.js'),'install','chromium') }

    Invoke-WaylineCheck wsl.exe @('--exec','bash','tools/ci/native.sh')
    Invoke-WaylineCheck $Gradle $build
    $apk = 'android-auto/app/build/outputs/apk/debug/app-debug.apk'
    Invoke-WaylineCheck "$tools/apksigner.bat" @('verify',$apk)
    Invoke-WaylineCheck "$tools/zipalign.exe" @('-c','4',$apk)
    Invoke-WaylineCheck node.exe @('android-auto/tests/nbt.cjs')
    Invoke-WaylineCheck node.exe @('android-auto/tests/auto.cjs')
    Invoke-WaylineCheck node.exe @('tools/ci/header.cjs')
    Invoke-WaylineCheck wsl.exe @('--exec','python3','-B','tools/ci/test_guide.py')
    Invoke-WaylineCheck wsl.exe @('--exec','python3','-B','tools/guide.py')
    Invoke-WaylineCheck wsl.exe @('--exec','python3','-B','tools/guide.py','--check')
    Write-Output "PASS local build, tests and illustrated guide with both banners. Phone APK at $apk"
} finally {
    $env:PW = $priorPW
    Pop-Location
}
