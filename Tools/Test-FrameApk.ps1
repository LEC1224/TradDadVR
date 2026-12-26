param([Parameter(Mandatory)][string] $Path)

$ErrorActionPreference = 'Stop'
$sdk = $env:ANDROID_HOME
if (!$sdk) { $sdk = $env:ANDROID_SDK_ROOT }
if (!$sdk) { $sdk = Join-Path $env:LOCALAPPDATA 'Android\Sdk' }
$tools = Join-Path $sdk 'build-tools\36.0.0'
$signer = Join-Path $tools 'apksigner.bat'
if (!(Test-Path -LiteralPath $signer)) { throw "Install Android SDK Build Tools 36.0.0 or set ANDROID_HOME. Missing $signer" }
& $signer verify --verbose $Path
if ($LASTEXITCODE) { throw 'APK signature verification failed.' }
$metadata = & (Join-Path $tools 'aapt.exe') dump badging $Path
if ($LASTEXITCODE -or !($metadata -match "^package: name='com\.lec1224\.traddadvr'") -or
    !($metadata -match "^native-code: .*'arm64-v8a'")) {
    throw 'Expected an ARM64 Trad Dad VR package.'
}
