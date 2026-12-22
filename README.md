# Trad Dad VR

Climb a ten-metre rock wall using a continuous crack and 12 protruding holds. The game starts facing the rock. The hands, cliff and surrounding valley are generated when play starts, so the level looks empty in the editor until you press Play.

## Set up the project

On Windows, install Unreal Engine 5.9, Visual Studio 2022 with **Game development with C++**, and [Git LFS](https://git-lfs.com/). Maps and Unreal assets use LFS.

```sh
git lfs install
git clone https://github.com/LEC1224/TradDadVR.git
cd TradDadVR
```

If you already cloned the repository, run `git lfs pull` after installing LFS.

## Play on Steam Frame

1. Connect Steam Frame to the PC, start SteamVR and make it your active OpenXR runtime.
2. Stand facing the direction you want to climb and open **Play.cmd**. It builds the project and starts the game in VR. The first launch can take several minutes while Unreal compiles shaders.

The launcher looks for the standard Epic installation. For a custom location, set `UE_5_9_ROOT` to the directory containing the `Engine` folder. You can also run `Play.cmd build`, open `TradDadVR.uproject` and choose **VR Preview**.

## Climb

- Reach for a hold or into the crack and squeeze the grip or trigger. The hand locks to the rock and the controller gives a short pulse. A jug curls the fingers over its lip. The crack uses a hand jam below 8 cm wide and a fist jam in wider sections.
- Keep squeezing and pull your controller down to raise yourself. Grab higher with the other hand before releasing. If both hands let go for longer than 0.32 seconds, the view fades and you return to the base.
- Pull until the rim is below your chest while holding the rim or the last high hold. The view fades onto the summit. To climb again, release both hands, then squeeze both for one second.

The poses animate from controller input and local rock shape. No finger-tracking hardware is required. This prototype targets PC streaming through SteamVR using DirectX 11, forward shading, instanced stereo and MSAA. Standalone play is untested. [Valve's Unreal Engine guide](https://partner.steamgames.com/doc/steamhardware/steamframe/engines/unreal) covers packaging for the headset.

## Desktop testing

Run `Play.cmd desktop` from the project folder. Move the left hand with **WASD** and the right hand with the **arrow keys**. Hold the corresponding mouse button to grip, then move that hand down. Press **R** to reset.

To test the route without rendering, build the editor target and run this from PowerShell in the project folder.

```powershell
$editor = "$env:ProgramFiles\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
& $editor "$PWD\TradDadVR.uproject" -game -NullRHI -NoHMD -Unattended -NoSound -NoSplash '-ExecCmds=Automation RunTests TradDadVR.Climbing; Quit' '-TestExit=Automation Test Queue Empty'
```

The test checks the live input mapping, two-hand transfers, tracking interruptions, missed catches, a simulated ascent using both jam poses, the rim and the summit restart.
