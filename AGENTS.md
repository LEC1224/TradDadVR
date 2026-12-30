# Game structure

At the start of a new chat, skim through GAME_STRUCTURE.md to understand the game, terminology, where in the code to find what and how to devlop. If you add any new features or significant changes to the codebase that makes the game structure document outdated, you should edit it to include your changes.

# Steam Frame testing

For every new build intended for user testing, automatically install it on the paired Steam Frame when the headset is connected. Use the paired address saved on this PC and the project's SteamOS devkit installer.

1. Run the climbing tests and package the current revision with `.\Build-Frame.ps1`. Verify the ARM64 APK signature before installing.
2. Before updating, check whether Trad Dad VR is running on the Frame. By default, the user authorizes ending the current climb for an update. Close only Trad Dad VR without asking again and wait for it to exit. If the user asks to keep a climb running, defer the update. For Lepton, match the running container to `TradDadVR.apk` before using `am force-stop com.lec1224.traddadvr` inside it.
3. Run `.\Install-Frame.ps1 -DevkitHost $frameHost`. Confirm that Steam registered the library entry and that the SHA-256 of `~/devkit-game/TradDadVR/TradDadVR.apk` matches the new local APK.
4. After verification, launch Trad Dad VR through its Steam library entry by default, even if it was previously closed. Use the shortcut's current game ID for `steam://rungameid/<game-id>`. Confirm the game is running and Unreal loaded `/Game/Maps/L_Main`. Respect requests to install without launching.
5. If the first connection attempt cannot reach the Frame, do not retry during the task or ask the user to wake it. Keep the verified APK in `Saved/Frame/Android_ASTC` and simply note in the final summary that the Frame update is pending. If the Frame is reachable, report whether installation and launch succeeded.
