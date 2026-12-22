[CmdletBinding()]
param(
    # Use an explicit adb serial so an attached phone is never selected by accident.
    [string] $InstallTo
)

$ErrorActionPreference = 'Stop'
$root = $env:UE_5_9_ROOT
if (!$root) { $root = Join-Path $env:ProgramFiles 'Epic Games\UE_5.9' }
$uat = Join-Path $root 'Engine\Build\BatchFiles\RunUAT.bat'
$project = Join-Path $PSScriptRoot 'TradDadVR.uproject'
$archive = Join-Path $PSScriptRoot 'Saved\Frame'

& (Join-Path $PSScriptRoot 'Play.cmd') build
if ($LASTEXITCODE) { throw 'Editor build failed.' }

# The Android SDK compiles with current tools. The app itself targets Lepton API 30.
& $uat BuildCookRun "-project=$project" -nop4 -NoXGE -NoCompileEditor -skipbuildeditor -utf8output -unattended `
    -platform=Android -cookflavor=ASTC -clientconfig=Development -build -cook -map=/Game/Maps/L_Main `
    -pak -stage -package -archive "-archivedirectory=$archive" "-UbtArgs=-NoXGE -NoUBA -MaxParallelActions=3" `
    "-AdditionalCookerOptions=-NoRemoteShaderCompile -NoXGE -CoreLimit=4 -NoShaderWorkerDebugInfo -NoCrashDialog -NoHMD -NoSound -NoSplash"
if ($LASTEXITCODE) { throw 'Android packaging failed.' }

$apk = Get-ChildItem -LiteralPath $archive -Recurse -Filter 'TradDadVR*arm64.apk' |
    Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (!$apk) { throw 'The packaged ARM64 APK was not found.' }
Write-Output $apk.FullName

if ($InstallTo) {
    $model = & adb -s $InstallTo shell getprop ro.product.model
    if ($LASTEXITCODE -or $model -ne 'Lepton') {
        throw 'Connect adb to Lepton Development on the Steam Frame before installing.'
    }
    & adb -s $InstallTo install -r $apk.FullName
    if ($LASTEXITCODE) { throw 'Lepton installation failed.' }
}
