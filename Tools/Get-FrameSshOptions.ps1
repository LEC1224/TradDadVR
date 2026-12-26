# Use the existing SteamOS pairing for both uploads and read-only reports.
$keys = Join-Path $env:LOCALAPPDATA 'steamos-devkit\steamos-devkit'
$key = Join-Path $keys 'devkit_rsa'
$hosts = Join-Path $keys 'known_hosts'
if (!(Test-Path -LiteralPath $key) -or !(Test-Path -LiteralPath $hosts)) {
    throw 'Pair the headset with the SteamOS Devkit Client first.'
}
@('-o','BatchMode=yes','-o','IdentitiesOnly=yes','-o','StrictHostKeyChecking=yes',
  '-o',"UserKnownHostsFile=$hosts",'-i',$key,'-o','ConnectTimeout=8',
  '-o','ServerAliveInterval=5','-o','ServerAliveCountMax=3')
