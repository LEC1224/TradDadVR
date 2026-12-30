[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9.-]*$')]
    [string] $DevkitHost,
    # End the current climb and start the updated game through Steam.
    [switch] $Launch,
    # Exercise OpenXR session destruction before the final normal launch.
    [ValidateRange(0, 20)]
    [int] $ExitCycles = 0,
    # Run development tests on the headset before the final normal launch.
    [switch] $Benchmarks,
    [ValidateRange(0, 300)]
    [int] $SoakCycles = 0
)

# Publish the last completed build to the paired headset's Steam library.
$ErrorActionPreference = 'Stop'
$apk = Join-Path $PSScriptRoot 'Saved\Frame\Android_ASTC\TradDadVR-arm64.apk'
if (!(Test-Path -LiteralPath $apk -PathType Leaf)) { throw 'Run Build-Frame.ps1 first.' }
if (($ExitCycles -or $Benchmarks -or $SoakCycles) -and !$Launch) { throw 'Headset tests require -Launch.' }
& (Join-Path $PSScriptRoot 'Tools\Test-FrameApk.ps1') -Path $apk
$options = & (Join-Path $PSScriptRoot 'Tools\Get-FrameSshOptions.ps1')
$target = "steamos@$DevkitHost"
$folder = '/home/steamos/devkit-game/TradDadVR'
$hash = (Get-FileHash -LiteralPath $apk -Algorithm SHA256).Hash.ToLowerInvariant()
$session = Join-Path $PSScriptRoot 'Tools\FrameSession.py'
$library = Join-Path $PSScriptRoot 'Tools\FrameLibrary.py'
$art = foreach ($name in 'Cover', 'Header', 'Hero', 'Logo') {
    $file = Get-Item -LiteralPath (Join-Path $PSScriptRoot "Build\Steam\$name.png")
    if ($file.Length -lt 256) { throw "Missing or incomplete Steam artwork: $file" }
    $file.FullName
}

# Leave the previous playable build intact until the whole file has arrived.
$prepare = "test -x ~/devkit-utils/steam-client-create-shortcut && mkdir -p $folder && cd $folder"
$current = & ssh @options $target "$prepare && if test -f TradDadVR.apk; then sha256sum TradDadVR.apk; fi"
if ($LASTEXITCODE) { throw 'Cannot access the paired Steam Frame devkit. Use its paired address.' }
$action = if ($Launch) { 'stop' } else { 'check' }
Get-Content -Raw -LiteralPath $session | & ssh @options $target "python3 - $action"
if ($LASTEXITCODE) { throw 'Cannot confirm that Trad Dad VR stopped. Upload cancelled.' }
if (($current -split '\s+')[0] -ne $hash) {
    $partial = '.upload-' + [guid]::NewGuid().ToString('N')
    try {
        & scp @options $apk "${target}:$folder/$partial"
        if ($LASTEXITCODE) { throw 'Steam Frame upload failed.' }
        & ssh @options $target "cd $folder && echo '$hash  $partial' | sha256sum -c - && mv -f $partial TradDadVR.apk"
        if ($LASTEXITCODE) { throw 'Could not verify and publish the uploaded APK.' }
    } catch {
        & ssh @options $target "rm -f $folder/$partial"
        throw
    }
}

# Register through Valve's devkit utility. Pass JSON as one argument via
# stdin so PowerShell and the remote shell do not reinterpret its quotes.
$request = @{
    gameid = 'TradDadVR'
    directory = $folder
    argv = @('TradDadVR.apk')
    settings = @{ steam_play = '0'; compat_tool = 'lepton' }
    lepton_args = '-vr'
    force_appid = ''
    env = @{}
} | ConvertTo-Json -Compress
$reply = $request | & ssh @options $target 'xargs -0 ~/devkit-utils/steam-client-create-shortcut --parms'
if ($LASTEXITCODE) { throw 'Steam shortcut registration failed.' }
$result = $reply | ConvertFrom-Json
if ($result.error) { throw $result.error }
if ($null -eq $result.success) { throw 'Steam did not confirm registration.' }
& ssh @options $target "cd $folder && echo '$hash  TradDadVR.apk' | sha256sum -c -"
if ($LASTEXITCODE) { throw 'The registered APK does not match the local build.' }
Write-Output "Verified SHA-256 $hash"

# Let the live Steam client rename its own shortcut and install the four
# images. Do not edit shortcuts.vdf or replace the existing Lepton app ID.
$stage = '/tmp/TradDadVR-' + [guid]::NewGuid().ToString('N')
& ssh @options $target "mkdir -m 700 $stage"
if ($LASTEXITCODE) { throw 'Could not stage Steam library artwork.' }
try {
    & scp @options $session $library @art "${target}:$stage/"
    if ($LASTEXITCODE) { throw 'Steam library artwork upload failed.' }
    & ssh @options $target "python3 -B $stage/FrameLibrary.py"
    if ($LASTEXITCODE) { throw 'Steam library title or artwork verification failed.' }
} finally {
    & ssh @options $target "cd $stage && rm -f FrameSession.py FrameLibrary.py Cover.png Header.png Hero.png Logo.png && rmdir $stage"
}
Write-Output 'Ready in Library > Non-Steam > Trad Dad VR'
if ($Launch) {
    # A resting Frame can suspend between launches, then continue the same
    # test session on wake. Allow up to four minutes to reconnect.
    $argsRemote = "launch --exit-cycles $ExitCycles --soak-cycles $SoakCycles"
    if ($Benchmarks) { $argsRemote += ' --benchmarks' }
    Get-Content -Raw -LiteralPath $session | & ssh -o ServerAliveCountMax=48 @options $target "python3 - $argsRemote"
    if ($LASTEXITCODE) { throw 'Steam Frame session verification failed.' }
}
