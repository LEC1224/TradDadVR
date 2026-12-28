@echo off
setlocal
if not defined UE_5_9_ROOT set "UE_5_9_ROOT=%ProgramFiles%\Epic Games\UE_5.9"
set "engine=%UE_5_9_ROOT%\Engine"
set "project=%~dp0TradDadVR.uproject"
if not exist "%engine%\Binaries\Win64\UnrealEditor.exe" (
    echo Set UE_5_9_ROOT to your Unreal Engine 5.9 installation directory.
    goto failed
)
set "content=%~dp0Content"
for %%F in (
    "%content%\Maps\L_Main.umap"
    "%content%\Audio\Woods.uasset" "%content%\Audio\Wind.uasset" "%content%\Audio\Raven.uasset"
    "%content%\Audio\BreathCalm.uasset" "%content%\Audio\BreathEffort.uasset" "%content%\Audio\BreathFear.uasset"
    "%content%\Audio\GrabEdge.uasset" "%content%\Audio\GrabPalm.uasset" "%content%\Audio\GrabJam.uasset"
    "%content%\Audio\NutRock.uasset" "%content%\Audio\CamRock.uasset"
    "%content%\Audio\Clip.uasset" "%content%\Audio\Trigger.uasset"
    "%content%\Audio\RopeClip.uasset" "%content%\Audio\RopeCatch.uasset"
    "%content%\Audio\Tension.uasset" "%content%\Audio\Strain.uasset"
    "%content%\Audio\SlipGasp.uasset" "%content%\Audio\FallScream.uasset"
    "%content%\Audio\CliffGust.uasset" "%content%\Audio\Songbirds.uasset"
    "%content%\Input\IA_LeftGrab.uasset" "%content%\Input\IA_RightGrab.uasset" "%content%\Input\IMC_Climb.uasset"
    "%content%\Input\IA_LeftTrigger.uasset" "%content%\Input\IA_RightTrigger.uasset"
    "%content%\Input\IA_LeftGearSize.uasset" "%content%\Input\IA_RightGearSize.uasset"
    "%content%\Input\IA_WalkForward.uasset"
    "%content%\Materials\M_RouteChalk.uasset" "%content%\Materials\T_RouteChalk.uasset"
    "%content%\Materials\M_GearPreview.uasset"
    "%content%\Materials\M_Protection.uasset" "%content%\Materials\M_Belay.uasset"
    "%content%\Materials\M_Camper.uasset" "%content%\Materials\T_Camper.uasset"
    "%content%\Materials\M_Rope.uasset" "%content%\Materials\T_RopeSheath.uasset"
    "%content%\Input\IA_Menu.uasset" "%content%\Input\IA_Select.uasset"
    "%content%\Input\IA_Navigate.uasset" "%content%\Input\IA_Topo.uasset" "%content%\Input\IMC_Menu.uasset"
    "%content%\Materials\M_Hands.uasset" "%content%\Materials\T_HandDetail.uasset" "%content%\Materials\M_Stone.uasset"
    "%content%\Materials\T_ForestFloor.uasset" "%content%\Materials\T_Approach.uasset"
    "%content%\Materials\T_Valley.uasset"
    "%content%\Materials\M_ElCap.uasset"
    "%content%\Materials\M_Granite.uasset" "%content%\Materials\T_Granite.uasset"
    "%content%\Materials\M_Foliage.uasset" "%content%\Materials\T_Boughs.uasset"
    "%content%\Materials\M_ClimbMenu.uasset"
    "%content%\Materials\M_TopoPrint.uasset"
    "%content%\Materials\M_Fear.uasset" "%content%\Materials\MPC_Ledge.uasset"
    "%content%\Materials\M_Daylight.uasset" "%content%\Materials\T_Daylight.uasset" "%content%\Materials\T_Grit.uasset"
) do (
    set "asset=%%~fF"
    if not exist "%%~fF" goto assets
    if %%~zF LSS 256 goto assets
)
call "%engine%\Build\BatchFiles\Build.bat" TradDadVREditor Win64 Development -Project="%project%" -WaitMutex -NoXGE -MaxParallelActions=3
if errorlevel 1 (
    echo Close any running copy of Trad Dad VR and check the build output above.
    goto failed
)
if /i "%~1"=="build" exit /b 0
set "mode=-vr"
rem A graphics device can initialize SteamVR even with -NoHMD alone.
if /i "%~1"=="desktop" set "mode=-NoHMD -DisablePlugins=OpenXR"
start "Trad Dad VR" "%engine%\Binaries\Win64\UnrealEditor.exe" "%project%" -game %mode% -NoRemoteShaderCompile
exit /b 0

:assets
echo Missing or incomplete asset "%asset%". Run git lfs pull in the project folder.

:failed
if /i not "%~1"=="build" pause
exit /b 1
