# Trad Dad VR

Trad Dad VR is a traditional climbing game for Steam Frame. The first prototype will explore how the quality of a gear placement and the distance climbed above it affect fear, grip and stamina.

This repository currently contains an empty Unreal Engine 5.9 Blueprint project. The startup level, `L_Main`, has only a Player Start. A black game view is expected until the scene has geometry and lighting. There are no climbing mechanics or controller bindings yet.

## Open the project

Install Unreal Engine 5.9 and [Git LFS](https://git-lfs.com/). Maps and Unreal assets use LFS.

```sh
git lfs install
git clone https://github.com/LEC1224/TradDadVR.git
cd TradDadVR
```

Open `TradDadVR.uproject` in Unreal Editor. You can edit the level without a headset or a C++ toolchain.

## Preview on Steam Frame

1. Set SteamVR as the active OpenXR runtime on the Windows PC.
2. Connect Steam Frame to the PC for streaming and confirm SteamVR sees the headset.
3. Open the project and select **Play → VR Preview**.

The PC renders both eyes using forward shading, instanced stereo and MSAA. Steam Frame handles [foveated streaming](https://store.steampowered.com/hardware/steamframe) automatically.

Standalone play is untested. [Valve's Unreal Engine guide](https://partner.steamgames.com/doc/steamhardware/steamframe/engines/unreal) covers packaging an Android build with Vulkan for the headset.
