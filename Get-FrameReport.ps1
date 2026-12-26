[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9.-]*$')]
    [string] $DevkitHost
)

# Collect a local record without changing the shortcut, process or launch arguments.
$ErrorActionPreference = 'Stop'
$options = & (Join-Path $PSScriptRoot 'Tools\Get-FrameSshOptions.ps1')
$session = Join-Path $PSScriptRoot 'Tools\FrameSession.py'
$report = Get-Content -Raw -LiteralPath $session | & ssh @options "steamos@$DevkitHost" 'python3 - report'
if ($LASTEXITCODE) { throw 'Could not read the paired Steam Frame session.' }
$apk = Join-Path $PSScriptRoot 'Saved\Frame\Android_ASTC\TradDadVR-arm64.apk'
if (Test-Path -LiteralPath $apk -PathType Leaf) {
    $hash = (Get-FileHash -LiteralPath $apk -Algorithm SHA256).Hash.ToLowerInvariant()
    $report += "Local SHA-256 $hash"
    if ($report -notcontains "Installed SHA-256 $hash") {
        $report += 'The installed APK differs from the last local package.'
    }
}
$folder = Join-Path $PSScriptRoot 'Saved\FrameReports'
New-Item -ItemType Directory -Force -Path $folder | Out-Null
$path = Join-Path $folder ("Frame-{0}-{1}.txt" -f (Get-Date -Format 'yyyyMMdd-HHmmssfff'), $PID)
$report | Set-Content -Encoding utf8 -LiteralPath $path
$report
Write-Host "Saved $path"
