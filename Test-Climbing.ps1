[CmdletBinding(DefaultParameterSetName='Scenes')]
param(
    [ValidatePattern('^TradDadVR(?:\.[A-Za-z0-9_]+)*$')]
    [string] $Filter = 'TradDadVR.Climbing',
    [switch] $SkipBuild,
    [switch] $Isolated,
    [switch] $Render,
    [switch] $ProfileMemory,
    [switch] $ProfileCPU,
    [Parameter(ParameterSetName='Scenes')]
    [ValidateRange(1, 300)]
    [int] $SoakCycles,
    [Parameter(ParameterSetName='Scenes')]
    [switch] $SoakAllCrags,
    [Parameter(ParameterSetName='Menu')]
    [switch] $VanShots,
    [Parameter(ParameterSetName='Routes')]
    [switch] $RouteShots,
    [Parameter(ParameterSetName='Routes')]
    [switch] $HallerShots,
    [Parameter(ParameterSetName='Ascent', Mandatory)]
    [ValidateRange(30, 144)]
    [int] $ElCapReplayHz,
    [Parameter(ParameterSetName='Ascent')]
    [ValidateRange(1, 20)]
    [int] $ElCapPitch,
    [Parameter(ParameterSetName='Ascent')]
    [switch] $Unpaced,
    [Parameter(ParameterSetName='Ascent')]
    [Alias('FreeRider')]
    [switch] $SlowRider
)

$ErrorActionPreference = 'Stop'
if ($HallerShots) { $RouteShots = $true }
$root = $env:UE_5_9_ROOT
if (!$root) { $root = Join-Path $env:ProgramFiles 'Epic Games\UE_5.9' }
$editor = Join-Path $root 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project = Join-Path $PSScriptRoot 'TradDadVR.uproject'
if ($SoakAllCrags -and !$SoakCycles) { $SoakCycles = 1 }
$specific = if ($SoakCycles) { 'TradDadVR.Soak.SceneChanges' } elseif ($VanShots) { 'TradDadVR.Climbing.Menu' }
    elseif ($RouteShots) { 'TradDadVR.Climbing.Routes.Travel' }
    elseif ($ElCapReplayHz) {
        if ($SlowRider) { 'TradDadVR.Endurance.ElCapitan.FreeRider' } else { 'TradDadVR.Endurance.ElCapitan.Nose' }
    }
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
# Exercise the listener without opening a device or playing sound on the PC.
# Leave the mixer out of timings and long controller replays.
if ($Filter -in 'TradDadVR', 'TradDadVR.Climbing', 'TradDadVR.Climbing.Soundscape', 'TradDadVR.Soak', 'TradDadVR.Soak.SceneChanges') {
    $options += '-DeterministicAudio'
} else {
    $options += '-NoSound'
}
$commands = "Automation RunTests $Filter; Quit"
if ($Render -or $VanShots -or $RouteShots) {
    $width, $height = 1152, 816
    if ($HallerShots) { $width, $height = 1376, 925 }
    $options = @('-RenderOffscreen', '-windowed', "-ResX=$width", "-ResY=$height", '-NoScreenMessages')
    $commands = "t.MaxFPS 60, $commands"
}
if ($ElCapReplayHz) {
    # Match the ascent exactly, excluding the separate full gear sweep.
    # Keep one sample per tick and the same simulation dt when running
    # as fast as the machine allows. Only change the real-time frame cap.
    $cap = if ($Unpaced) { 0 } else { $ElCapReplayHz }
    $commands = "t.MaxFPS $cap, Automation RunTests $Filter`$; Quit"
    $options += @('-NoVSync', '-ElCapReplay', "-ElCapRate=$ElCapReplayHz")
    if ($ElCapPitch) { $options += "-ElCapPitch=$ElCapPitch" }
}
if ($SoakCycles) { $options += "-ClimbSoakCycles=$SoakCycles" }
if ($SoakAllCrags) { $options += '-ClimbSoakAllCrags' }
if ($ProfileCPU) {
    $trace = "$run.utrace"
    $options += @('-trace=cpu,frame,bookmark', "-tracefile=$trace")
    Write-Host "Unreal Insights CPU trace at $trace"
}
if ($ProfileMemory -or $VanShots -or $RouteShots -or $Isolated) {
    # Redirect profiling and screenshots so parallel runs keep their own data.
    $options += "-UserDir=$run"
}
if ($ProfileMemory) {
    $options += @('-LLM', '-LLMCSV')
    $profile = Join-Path $run 'Saved\Profiling\LLM'
    Write-Host "Low-level memory reports in $profile"
}
if ($VanShots -or $RouteShots) {
    $options += if ($RouteShots) { '-RouteShots' } else { '-VanShots' }
    if ($HallerShots) { $options += '-HallerShots' }
    $shots = Join-Path $run 'Saved\Screenshots\WindowsEditor'
    Write-Host "Menu captures in $shots"
}
Write-Host "Running $Filter. Log at $log"
$snapshot = $null
try {
    if ($Isolated) {
        # A long run holds its loaded DLL open on Windows. Copy the built
        # game, including its assets and symbols, before launching Unreal.
        $snapshot = New-Item -ItemType Directory -Path (Join-Path $run 'Project')
        $bin = New-Item -ItemType Directory -Path (Join-Path $snapshot.FullName 'Binaries')
        Copy-Item -LiteralPath $project, (Join-Path $PSScriptRoot 'Config'), (Join-Path $PSScriptRoot 'Content') `
            -Destination $snapshot.FullName -Recurse
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Binaries\Win64') -Destination $bin.FullName -Recurse
        $project = Join-Path $snapshot.FullName 'TradDadVR.uproject'
        Write-Host "Running isolated project at $project"
    }
    # A desktop test can initialize the OpenXR loader even with -NoHMD.
    # Leave the active VR runtime and any ongoing standalone climb alone.
    & $editor $project -game -Multiprocess @options -NoHMD -DisablePlugins=OpenXR -Unattended -NoSplash -NoCrashDialog -NoRemoteShaderCompile -CoreLimit=4 `
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False' `
        "-ExecCmds=$commands" '-TestExit=Automation Test Queue Empty' "-abslog=$log"
    $exitCode = $LASTEXITCODE
} finally {
    if ($snapshot) {
        $path = (Resolve-Path -LiteralPath $snapshot.FullName).ProviderPath
        if ($path -ne (Join-Path $run 'Project') -or ((Get-Item -LiteralPath $path).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Unexpected test project path. Leaving $path untouched."
        }
        Remove-Item -LiteralPath $path -Recurse -Force
    }
}
if (!(Test-Path -LiteralPath $log)) { throw "Unreal exited with code $exitCode without writing $log" }

$messages = Get-Content -LiteralPath $log
$found = $messages | Select-String 'LogAutomationCommandLine: .*Found (\d+) automation tests' | Select-Object -Last 1
$expected = if ($found) { [int]$found.Matches[0].Groups[1].Value } else { 0 }
$passed = @($messages -match 'LogAutomationController: .*Test Completed\. Result=\{Success\}').Count
$complete = $messages -match 'LogAutomationCommandLine: .*TEST COMPLETE\. EXIT CODE: 0 '
$errors = $messages -match 'LogAutomationController: Error:|Fatal error:|Ensure condition failed:'
# A crashed replay is also short of landings. Show the engine failure first.
if ($exitCode -or !$complete -or $errors -or $passed -eq 0 -or $passed -ne $expected) {
    if ($ElCapReplayHz) {
        $messages -match 'Captain Rock playback P[0-9]+ reached ' | Select-Object -Last 1 | Write-Host
    }
    $messages -match 'Error:|Fatal error:|Ensure condition failed:|Result=\{Fail|No automation tests matched' |
        Select-Object -Last 25 | Write-Host
    $crashes = Join-Path $run 'Saved\Crashes'
    if (Test-Path -LiteralPath $crashes -PathType Container) { Write-Host "Crash files at $crashes" }
    throw "Incomplete or failed test run ($passed of $expected passed, process exit $exitCode). See $log"
}
if ($ElCapReplayHz) {
    $stances = @($messages | Select-String 'Captain Rock playback P([0-9]+) reached ')
    $stances | ForEach-Object { Write-Host $_.Line }
    $reached = @($stances | ForEach-Object { [int]$_.Matches[0].Groups[1].Value })
    $required = if ($ElCapPitch) { $ElCapPitch } else { 1..20 }
    if (($reached -join ',') -ne ($required -join ',')) {
        throw "Expected pitches $($required -join ', '). Reached [$($reached -join ', ')]. See $log"
    }
}
if ($ProfileCPU -and !(Get-Item -LiteralPath $trace -ErrorAction SilentlyContinue).Length) {
    throw "Missing or empty CPU trace at $trace. See $log"
}
if ($ProfileMemory) {
    foreach ($pattern in 'LLM_*.csv', 'LLMPlatform_*.csv') {
        if (!(Get-ChildItem -LiteralPath $profile -Filter $pattern -File -ErrorAction SilentlyContinue)) {
            throw "Missing $pattern in $profile. See $log"
        }
    }
}
if ($VanShots -or $RouteShots) {
    # The menu can revisit a view. Check every distinct request, including
    # new cameras added in C++, even if the renderer logged no screenshot.
    $requests = @($messages | Select-String 'LogAutomationController: Requested (?:van|route) capture ([A-Za-z0-9_-]+\.png)' |
        ForEach-Object { $_.Matches[0].Groups[1].Value } | Sort-Object -Unique)
    if (!$requests.Count) { throw "No menu captures requested. Rebuild the editor and see $log" }
    Add-Type -AssemblyName System.Drawing
    foreach ($name in $requests) {
        $path = Join-Path $shots $name
        $image = $null
        try {
            $image = [Drawing.Image]::FromFile($path)
            if ($image.Width -ne $width -or $image.Height -ne $height) {
                throw "Unexpected size $($image.Width) x $($image.Height)"
            }
            # A material parameter can reach 1 even when the mask is clipped.
            # Check the rendered centre and edges on both sides of placement.
            if ($name -in 'SummitBlack.png', 'BaseBlack.png') {
                foreach ($x in 0, ($width / 2), ($width - 1)) {
                    foreach ($y in 0, ($height / 2), ($height - 1)) {
                        $pixel = $image.GetPixel($x, $y)
                        if ($pixel.R -gt 1 -or $pixel.G -gt 1 -or $pixel.B -gt 1) {
                            throw "Summit return still visible at ($x, $y)"
                        }
                    }
                }
            }
        } catch {
            throw "Invalid menu capture $path. $($_.Exception.Message)"
        } finally {
            if ($image) { $image.Dispose() }
        }
    }
    Write-Host "Verified $($requests.Count) menu captures."
}
if ($SoakCycles -and @($messages -match 'LogAutomationController: Benchmark Scene cycle ').Count -ne $SoakCycles) {
    throw "Expected $SoakCycles complete scene cycles. See $log"
}
if ($SoakAllCrags -and @($messages -match 'LogAutomationController: Benchmark Scene cycle .* for 10 visits,').Count -ne $SoakCycles) {
    throw "Expected ten visits per cycle with all crags enabled. See $log"
}
$messages -match 'LogAutomationController: Benchmark ' | ForEach-Object {
    Write-Host ($_ -replace '^.*LogAutomationController: Benchmark ', '')
}
Write-Host "$Filter passed ($passed/$expected)."
