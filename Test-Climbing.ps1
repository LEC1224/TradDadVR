[CmdletBinding()]
param(
    [ValidatePattern('^TradDadVR(?:\.[A-Za-z0-9_]+)*$')]
    [string] $Filter = 'TradDadVR.Climbing',
    [switch] $SkipBuild
)

$ErrorActionPreference = 'Stop'
$root = $env:UE_5_9_ROOT
if (!$root) { $root = Join-Path $env:ProgramFiles 'Epic Games\UE_5.9' }
$editor = Join-Path $root 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project = Join-Path $PSScriptRoot 'TradDadVR.uproject'

if (!$SkipBuild) {
    & (Join-Path $PSScriptRoot 'Play.cmd') build
    if ($LASTEXITCODE) { throw 'Editor build failed.' }
}

# Each run gets its own log. A stale pass must never cover a startup failure.
$logDir = Join-Path $PSScriptRoot 'Saved\Automation'
New-Item -ItemType Directory -Force -Path $logDir | Out-Null
$log = Join-Path $logDir ("{0}-{1}-{2}.log" -f $Filter, (Get-Date -Format 'yyyyMMdd-HHmmssfff'), $PID)
Write-Host "Running $Filter. Log at $log"
& $editor $project -game -NullRHI -NoHMD -Unattended -NoSound -NoSplash -NoCrashDialog -NoRemoteShaderCompile -CoreLimit=4 `
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False' `
    "-ExecCmds=Automation RunTests $Filter; Quit" '-TestExit=Automation Test Queue Empty' "-abslog=$log"
$exitCode = $LASTEXITCODE
if (!(Test-Path -LiteralPath $log)) { throw "Unreal exited with code $exitCode without writing $log" }

$messages = Get-Content -LiteralPath $log
$found = $messages | Select-String 'LogAutomationCommandLine: .*Found (\d+) automation tests' | Select-Object -Last 1
$expected = if ($found) { [int]$found.Matches[0].Groups[1].Value } else { 0 }
$passed = @($messages -match 'LogAutomationController: .*Test Completed\. Result=\{Success\}').Count
$complete = $messages -match 'LogAutomationCommandLine: .*TEST COMPLETE\. EXIT CODE: 0 '
$errors = $messages -match 'LogAutomationController: Error:|Fatal error:|Ensure condition failed:'
if ($exitCode -or !$complete -or $errors -or $passed -eq 0 -or $passed -ne $expected) {
    $messages -match 'Error:|Fatal error:|Ensure condition failed:|Result=\{Fail|No automation tests matched' |
        Select-Object -Last 25 | Write-Host
    throw "Incomplete or failed test run ($passed of $expected passed, process exit $exitCode). See $log"
}
$messages -match 'LogAutomationController: Benchmark ' | ForEach-Object {
    Write-Host ($_ -replace '^.*LogAutomationController: Benchmark ', '')
}
Write-Host "$Filter passed ($passed/$expected)."
