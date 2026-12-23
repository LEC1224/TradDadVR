# Steam Frame testing

For every new build intended for user testing, automatically install it on the paired Steam Frame when the headset is connected. Use the paired address saved on this PC and the project's SteamOS devkit installer.

1. Run the climbing tests and package the current revision with `.\Build-Frame.ps1`. Verify the ARM64 APK signature before installing.
2. Check whether Trad Dad VR is running on the Frame. Close it before switching builds if the user has authorized ending the climb. Otherwise, ask before interrupting an active session.
3. Run `.\Install-Frame.ps1 -DevkitHost $frameHost`. Confirm that Steam registered the library entry and that the SHA-256 of `~/devkit-game/TradDadVR/TradDadVR.apk` matches the new local APK.
4. If the Frame is offline, retry before finishing. Keep the verified APK in `Saved/Frame/Android_ASTC` and report whether it reached the headset.
