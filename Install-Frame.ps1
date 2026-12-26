[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9.-]*$')]
    [string] $DevkitHost,
    # End the current climb and start the updated game through Steam.
    [switch] $Launch,
    # Exercise OpenXR session destruction before the final normal launch.
    [ValidateRange(0, 20)]
    [int] $ExitCycles = 0
)

# Publish the last completed build to the paired headset's Steam library.
$ErrorActionPreference = 'Stop'
$apk = Join-Path $PSScriptRoot 'Saved\Frame\Android_ASTC\TradDadVR-arm64.apk'
if (!(Test-Path -LiteralPath $apk -PathType Leaf)) { throw 'Run Build-Frame.ps1 first.' }
if ($ExitCycles -and !$Launch) { throw 'Exit cycles require -Launch.' }
& (Join-Path $PSScriptRoot 'Tools\Test-FrameApk.ps1') -Path $apk
$keys = Join-Path $env:LOCALAPPDATA 'steamos-devkit\steamos-devkit'
$key = Join-Path $keys 'devkit_rsa'
$hosts = Join-Path $keys 'known_hosts'
if (!(Test-Path -LiteralPath $key) -or !(Test-Path -LiteralPath $hosts)) {
    throw 'Pair the headset with the SteamOS Devkit Client first.'
}
$options = @('-o','BatchMode=yes','-o','IdentitiesOnly=yes','-o','StrictHostKeyChecking=yes',
    '-o',"UserKnownHostsFile=$hosts",'-i',$key,'-o','ConnectTimeout=8',
    '-o','ServerAliveInterval=5','-o','ServerAliveCountMax=3')
$target = "steamos@$DevkitHost"
$folder = '/home/steamos/devkit-game/TradDadVR'
$hash = (Get-FileHash -LiteralPath $apk -Algorithm SHA256).Hash.ToLowerInvariant()
$session = Join-Path $PSScriptRoot 'Tools\FrameSession.py'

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
Write-Output 'Ready in Library > Non-Steam > Devkit Game: TradDadVR'
if ($Launch) {
    # A resting Frame can suspend between launches, then continue the same
    # test session on wake. Allow up to four minutes to reconnect.
    Get-Content -Raw -LiteralPath $session | & ssh -o ServerAliveCountMax=48 @options $target "python3 - launch --exit-cycles $ExitCycles"
    if ($LASTEXITCODE) { throw 'Steam Frame session verification failed.' }
}
