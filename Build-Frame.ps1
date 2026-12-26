[CmdletBinding(DefaultParameterSetName='Library')]
param(
    # Register a persistent Steam library entry on a paired Frame.
    [Parameter(ParameterSetName='Library')]
    [string] $DevkitHost,
    # Use an explicit adb serial so an attached phone is never selected by accident.
    [Parameter(ParameterSetName='Debug')]
    [string] $InstallTo
)

$ErrorActionPreference = 'Stop'
$root = $env:UE_5_9_ROOT
if (!$root) { $root = Join-Path $env:ProgramFiles 'Epic Games\UE_5.9' }
$uat = Join-Path $root 'Engine\Build\BatchFiles\RunUAT.bat'
$project = Join-Path $PSScriptRoot 'TradDadVR.uproject'
$archive = Join-Path $PSScriptRoot 'Saved\Frame'

& (Join-Path $PSScriptRoot 'Test-Climbing.ps1')

# The Android SDK compiles with current tools. The app itself targets Lepton API 30.
& $uat BuildCookRun "-project=$project" -nop4 -NoXGE -NoCompileEditor -skipbuildeditor -utf8output -unattended `
    -platform=Android -cookflavor=ASTC -clientconfig=Development -build -cook -map=/Game/Maps/L_Main `
    -pak -stage -package -archive "-archivedirectory=$archive" "-UbtArgs=-NoXGE -NoUBA -MaxParallelActions=3" `
    "-AdditionalCookerOptions=-NoRemoteShaderCompile -NoXGE -CoreLimit=4 -NoShaderWorkerDebugInfo -NoCrashDialog -NoHMD -NoSound -NoSplash"
if ($LASTEXITCODE) { throw 'Android packaging failed.' }

$apk = Get-Item -LiteralPath (Join-Path $archive 'Android_ASTC\TradDadVR-arm64.apk')
$sdk = $env:ANDROID_HOME
if (!$sdk) { $sdk = $env:ANDROID_SDK_ROOT }
if (!$sdk) { $sdk = Join-Path $env:LOCALAPPDATA 'Android\Sdk' }
$signer = Join-Path $sdk 'build-tools\36.0.0\apksigner.bat'
if (!(Test-Path -LiteralPath $signer)) { throw "Install Android SDK Build Tools 36.0.0 or set ANDROID_HOME. Missing $signer" }
& $signer verify --verbose $apk.FullName
if ($LASTEXITCODE) { throw 'APK signature verification failed.' }
Write-Output $apk.FullName

if ($DevkitHost) {
    & (Join-Path $PSScriptRoot 'Install-Frame.ps1') -DevkitHost $DevkitHost
} elseif ($InstallTo) {
    $model = & adb -s $InstallTo shell getprop ro.product.model
    if ($LASTEXITCODE -or $model -ne 'Lepton') {
        throw 'Connect adb to Lepton Development on the Steam Frame before installing.'
    }
    & adb -s $InstallTo install -r $apk.FullName
    if ($LASTEXITCODE) { throw 'Lepton installation failed.' }
}
