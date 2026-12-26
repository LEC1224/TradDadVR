[CmdletBinding(DefaultParameterSetName='Scenes')]
param(
    [ValidatePattern('^TradDadVR(?:\.[A-Za-z0-9_]+)*$')]
    [string] $Filter = 'TradDadVR.Climbing',
    [switch] $SkipBuild,
    [switch] $Render,
    [switch] $ProfileMemory,
    [Parameter(ParameterSetName='Scenes')]
    [ValidateRange(1, 300)]
    [int] $SoakCycles,
    [Parameter(ParameterSetName='Menu')]
    [switch] $VanShots
)

$ErrorActionPreference = 'Stop'
$root = $env:UE_5_9_ROOT
if (!$root) { $root = Join-Path $env:ProgramFiles 'Epic Games\UE_5.9' }
$editor = Join-Path $root 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project = Join-Path $PSScriptRoot 'TradDadVR.uproject'
$specific = if ($SoakCycles) { 'TradDadVR.Soak.SceneChanges' } elseif ($VanShots) { 'TradDadVR.Climbing.Menu' }
if ($specific) {
    if ($PSBoundParameters.ContainsKey('Filter') -and $Filter -ne $specific) {
        throw "This option runs $specific. Omit -Filter."
    }
    $Filter = $specific
}

if (!$SkipBuild) {
    & (Join-Path $PSScriptRoot 'Play.cmd') build
    if ($LASTEXITCODE) { throw 'Editor build failed.' }
}

# Each run gets its own log. A stale pass must never cover a startup failure.
# Multiprocess prevents test clients from saving editor settings, cleaning
# other jobs' shader directories or launching another SDK validation build.
$logDir = Join-Path $PSScriptRoot 'Saved\Automation'
New-Item -ItemType Directory -Force -Path $logDir | Out-Null
$run = Join-Path $logDir ("{0}-{1}-{2}" -f $Filter, (Get-Date -Format 'yyyyMMdd-HHmmssfff'), $PID)
$log = "$run.log"
$options = @('-NullRHI')
$commands = "Automation RunTests $Filter; Quit"
if ($Render -or $VanShots) {
    $options = @('-RenderOffscreen', '-windowed', '-ResX=1152', '-ResY=816', '-NoScreenMessages')
    $commands = "t.MaxFPS 60, $commands"
}
if ($SoakCycles) { $options += "-ClimbSoakCycles=$SoakCycles" }
if ($ProfileMemory -or $VanShots) {
    # Redirect profiling and screenshots so parallel runs keep their own data.
    $options += "-UserDir=$run"
}
if ($ProfileMemory) {
    $options += @('-LLM', '-LLMCSV')
    $profile = Join-Path $run 'Saved\Profiling\LLM'
    Write-Host "Low-level memory reports in $profile"
}
if ($VanShots) {
    $options += '-VanShots'
    $shots = Join-Path $run 'Saved\Screenshots\WindowsEditor'
    Write-Host "Menu captures in $shots"
}
Write-Host "Running $Filter. Log at $log"
# A desktop test can initialize the OpenXR loader even with -NoHMD.
# Leave the active VR runtime and any ongoing standalone climb alone.
& $editor $project -game -Multiprocess @options -NoHMD -DisablePlugins=OpenXR -Unattended -NoSound -NoSplash -NoCrashDialog -NoRemoteShaderCompile -CoreLimit=4 `
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False' `
    "-ExecCmds=$commands" '-TestExit=Automation Test Queue Empty' "-abslog=$log"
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
if ($ProfileMemory) {
    foreach ($pattern in 'LLM_*.csv', 'LLMPlatform_*.csv') {
        if (!(Get-ChildItem -LiteralPath $profile -Filter $pattern -File -ErrorAction SilentlyContinue)) {
            throw "Missing $pattern in $profile. See $log"
        }
    }
}
if ($VanShots) {
    foreach ($name in 'VanInterior.png', 'TopoOpen0.png', 'Arrival.png') {
        if (!(Test-Path -LiteralPath (Join-Path $shots $name) -PathType Leaf)) {
            throw "Missing $name in $shots. See $log"
        }
    }
}
if ($SoakCycles -and @($messages -match 'LogAutomationController: Benchmark Scene cycle ').Count -ne $SoakCycles) {
    throw "Expected $SoakCycles complete scene cycles. See $log"
}
$messages -match 'LogAutomationController: Benchmark ' | ForEach-Object {
    Write-Host ($_ -replace '^.*LogAutomationController: Benchmark ', '')
}
Write-Host "$Filter passed ($passed/$expected)."
