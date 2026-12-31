# Updating the Bohuslän scenery

The game loads the baked assets in `Content/Materials`. Playing or packaging a checkout with Git LFS assets requires no Python art tools. Rebuild a bake when its inputs change.

| Change | Regenerate in order |
| --- | --- |
| Sky or cloud density | `BakeDaylight.py`, then `BuildDaylight.py` |
| Granite grain or mineral masks | `BakeGranite.py`, then `BuildGranite.py` |
| Captain Rock rock shader or hand shadow decoding | `BuildElCap.py` after the shared granite and ledge materials exist |
| Indian Creek sandstone grain, bedding or hand shadow decoding | `BuildWingate.py` after `M_ElCap` exists |
| Field layout, farm footprints or water ripples | `BakeValley.py`, then `BuildValley.py` |
| Foliage cutouts | `BakeFoliage.py`, then `BuildFoliage.py`, then the approach shadows below |
| Forest floor, static trees, boulders or cliff geometry | Rebuild the approach shadows below |
| Hand detail | `BuildHands.py` generates its own tile |

Use Python 3 with NumPy and Pillow for the `Bake` scripts. Run the `Build` scripts in Unreal's Python commandlet. They update existing material assets in place. The commandlet reads the generated images from `Saved`. The valley bake also writes `Source/TradDadVR/BohusSites.inl` so the buildings and driveways line up.

Yosemite uses the same `T_Granite` texture with a separate `M_ElCap` material. If the palm coordinates change, keep `ShadePalms` and both granite shaders in sync. Captain Rock stores the 64 cm interval number in blue and the remaining centimetres in alpha so a hand at 900 m fits in the mobile parameters. A zero alpha hides that hand.

[Indian Creek](IndianCreek.md) uses `M_Wingate`. Its shader samples the shared texture masks at a finer scale for sand grains and stretches the weathering field along the bedding planes. It uses the smaller crags’ palm encoding with the height of the last 8 cm boundary in blue and the remainder in alpha.

## Rebuild approach shadows

Run these commands from the project root in PowerShell. Use the same editor installation as the project. Build the editor first so the export includes any geometry changes.

```powershell
$root = $env:UE_5_9_ROOT
if (!$root) { $root = Join-Path $env:ProgramFiles 'Epic Games\UE_5.9' }
$editor = Join-Path $root 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project = (Resolve-Path .\TradDadVR.uproject).Path
$common = @($project, '-NoHMD', '-DisablePlugins=OpenXR', '-NoSound', '-NoSplash', '-Unattended', '-NullRHI')

.\Play.cmd build
if ($LASTEXITCODE) { throw 'Editor build failed' }
python .\Tools\BakeFoliage.py
if ($LASTEXITCODE) { throw 'Foliage bake failed' }
python .\Tools\BakeForestFloor.py
if ($LASTEXITCODE) { throw 'Forest floor bake failed' }
& $editor @common -game -ExportApproach '-ExecCmds=Automation RunTests TradDadVR.Climbing.SloperSurface; Quit' '-TestExit=Automation Test Queue Empty'
if ($LASTEXITCODE) { throw 'Approach export failed' }
python .\Tools\BakeApproach.py
if ($LASTEXITCODE) { throw 'Approach bake failed' }
foreach ($script in 'BuildFoliage.py', 'BuildForestFloor.py') {
    $path = (Resolve-Path ".\Tools\$script").Path
    & $editor @common -NoP4 -NoShaderCompile -EnablePlugins=PythonScriptPlugin -run=pythonscript "-script=$path"
    if ($LASTEXITCODE) { throw "Unreal import failed for $script" }
}
```

The editor exports `Saved/Approach-0.bin`, `Approach-1.bin` and `Approach-2.bin`. Confirm that all three were refreshed and that the sloper test passed. The red, green and blue channels of `T_Approach` hold Lindhallen, Birch Slab and Raven's Edge respectively. Alpha carries the repeating variation in the forest floor. Check each crag from the approach with cascaded shadows off.

`AClimbingCrag::BuildLevel` sets `WeatheringPhase` to `CragOf(ClimbLevel)` on the shared `M_Stone` and `M_Granite` instances. This selects the baked shadow channel on mobile and the mineral pattern on the forest crags. The lesson shares Birch Slab's value. Keep this scalar on the material instances. Reading it from custom primitive data on Frame allowed small head turns to switch both effects.

For shader-only edits, use `-KeepFloorTextures` with `BuildForestFloor.py` and `-KeepGraniteTexture` with `BuildGranite.py` to reuse the imported masks.

## Keep the lighting consistent

The sun in `ClimbingGameMode.cpp` points along `(0.53, 0.65, -0.75)`. The daylight bake and sky material use the reverse direction to look toward the light. If the sun moves, update the projection in both `BakeApproach.py` and `BuildForestFloor.py` before rebuilding. Also check the valley bake, water glints, canopy colours and gear highlights. Changing just the directional light can leave shadows pointing the wrong way.

Verify the cooked Android build as well as the editor preview. Check the transition from the shaded approach to the wall, the fingers and neighbouring crack at arm's length, and the distant fields and inlet from the top. The PC mobile preview cannot measure stereo frame pacing or thermal limits on the headset.
