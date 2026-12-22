# Trad Dad VR

Climb a ten-metre wall by following a crack or finding edges in the rock. The game starts at the base facing the cliff. The hands, cliff and valley are generated when play starts, so the level looks empty in the editor until you press Play.

## Climb

- Reach into the crack or up to the lip of a shelf. Squeeze the grip or trigger to catch it. A short pulse confirms contact. Keep squeezing and pull your controller down to raise yourself. Catch the next hold before letting go.
- Look for a shelf deep enough to curl your fingers over. The game measures the ledge under each finger, so moving sideways along the same shelf can turn a fingertip crimp into a resting jug. The fingers and wrist adjust to its depth and angle.
- The crack narrows and widens between about 3.5 and 7.5 cm. The avatar tucks the thumb and cups the hand in narrower sections, then rolls into a fist at 6 cm. These dimensions are tuned to the model. The poses use controller input and need no finger tracking.
- Each cuff has five stamina marks. A crimp drains that arm. Sharing the load slows fatigue. Rest on a deep jug or let an arm hang to recover. The last mark turns red and the controller pulses before the hand slips. After a slip, release the grip and let the hand recover before squeezing again.
- If neither hand holds for 0.32 seconds above the ground, the view fades and you return to the base. Pull the rim below chest height while gripping it or a high edge to reach the summit. To restart there, release both hands, then squeeze both for one second.

## Set up the project

On Windows, install Unreal Engine 5.9, Visual Studio 2022 with **Game development with C++**, and [Git LFS](https://git-lfs.com/). Maps and Unreal assets use LFS.

```sh
git lfs install
git clone https://github.com/LEC1224/TradDadVR.git
cd TradDadVR
```

If you already cloned the repository, run `git lfs pull` after installing LFS.

## Stream from a Windows PC

1. Connect Steam Frame to the PC, start SteamVR and make it your active OpenXR runtime.
2. Stand facing the direction you want to climb and open **Play.cmd**. It builds the project and starts the game in VR. The first launch can take several minutes while Unreal compiles shaders.

The launcher looks for the standard Epic installation. For a custom location, set `UE_5_9_ROOT` to the directory containing the `Engine` folder. You can also run `Play.cmd build`, open `TradDadVR.uproject` and choose **VR Preview**.

## Desktop testing

Run `Play.cmd desktop` from the project folder. Move the left hand with **WASD** and the right hand with the **arrow keys**. Hold the corresponding mouse button to grip, then move that hand down. Press **R** to reset.

To test the route without rendering, build the editor target and run this from PowerShell in the project folder.

```powershell
$editor = "$env:ProgramFiles\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
& $editor "$PWD\TradDadVR.uproject" -game -NullRHI -NoHMD -Unattended -NoSound -NoSplash '-ExecCmds=Automation RunTests TradDadVR.Climbing; Quit' '-TestExit=Automation Test Queue Empty'
```

The tests check the input mapping, contact against both crack faces, fingertip reach, stamina, fatigue slips, hand transfers, tracking interruptions, a simulated ascent and the summit restart.
