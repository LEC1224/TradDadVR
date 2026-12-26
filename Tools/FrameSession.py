"""Runs on the paired Frame via the PowerShell installer or diagnostics."""

import argparse
import re
import struct
import subprocess
import time
from pathlib import Path


STEAM = Path.home() / ".steam/steam"
APK = Path.home() / "devkit-game/TradDadVR/TradDadVR.apk"
PACKAGE = "com.lec1224.traddadvr"
EXIT_PROBE = ('-project="../../../TradDadVR/TradDadVR.uproject" -vr '
              '-FrameExitProbe -ExecCmds="TradDadVR.TestXRExit"\n')


def podman(*args):
    return subprocess.check_output(["podman", *args], text=True, timeout=12).strip()


def game_container():
    # A user can have several Lepton titles, including a separate adb copy.
    # Only the Steam launch with this exact mounted APK belongs to us.
    names = podman("ps", "--format", "{{.Names}}").splitlines()
    for name in names:
        if not name.startswith("lepton-steamlaunch-"):
            continue
        try:
            mounts = podman("inspect", "-f", "{{range .Mounts}}{{println .Source}}{{end}}", name)
        except subprocess.CalledProcessError:
            # Steam removes exited containers between ps and inspect.
            if name in podman("ps", "--format", "{{.Names}}").splitlines():
                raise
            continue
        if str(APK) in mounts.splitlines():
            return name
    return None


def wait_until(check, message, seconds=45):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if check():
            return
        time.sleep(0.5)
    raise SystemExit(message)


def ensure_stopped(close_game):
    name = game_container()
    if name:
        if not close_game:
            raise SystemExit("Exit Trad Dad VR first or run the installer with -Launch to end the climb.")
        print(f"Closing {PACKAGE} in {name}", flush=True)
        podman("exec", name, "am", "force-stop", PACKAGE)
        wait_until(lambda: not game_container(), "Trad Dad VR did not exit. Upload cancelled.")


def shortcut_id():
    # Steam stores a little-endian uint32 immediately before the app name
    # in shortcuts.vdf. Require the registered name AND executable path.
    entry = re.compile(rb'\x02appid\x00(.{4})\x01appname\x00Devkit Game: TradDadVR\x00'
                       rb'\x01exe\x00"?' + re.escape(bytes(APK)) + rb'"?\x00', re.I | re.S)
    matches = {struct.unpack("<I", m[1])[0]
               for file in STEAM.glob("userdata/*/config/shortcuts.vdf")
               for m in entry.finditer(file.read_bytes())}
    if len(matches) != 1:
        raise SystemExit("Cannot identify a unique Steam shortcut for TradDadVR.apk.")
    return matches.pop()


def game_data(app_id):
    return (STEAM / f"steamapps/compatdata/{app_id}/external/Android/data"
            / PACKAGE / "files/UnrealGame/TradDadVR")


def report(app_id):
    print(time.strftime("Frame time %Y-%m-%d %H:%M:%S %z"))
    print(f"Steam shortcut {app_id}")
    print("Installed SHA-256", subprocess.check_output(["sha256sum", APK], text=True).split()[0])
    name = game_container()
    print("Mounted container", name or "none")
    if name:
        try:
            print("Process IDs", podman("exec", name, "pidof", PACKAGE))
            for line in podman("exec", name, "dumpsys", "meminfo", PACKAGE).splitlines():
                if "TOTAL PSS:" in line:
                    print(line.strip())
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
            print("Live stats unavailable. The game may be starting or stopping.")

    print("\nRecent Unreal sessions (UTC, newest first)")
    logs = game_data(app_id) / "TradDadVR/Saved/Logs"
    files = sorted(logs.glob("TradDadVR*.log"), key=lambda f: f.stat().st_mtime, reverse=True)
    if not files:
        print("No game logs retained.")
    for file in files[:10]:
        # A forced stop, suspension or an active session can also have no exit marker.
        markers = []
        with file.open(errors="replace") as log:
            for line in log:
                if "Load map complete /Game/Maps/L_Main" in line:
                    markers.append("L_Main")
                elif "FrameOpenXR: GPU work drained" in line:
                    markers.append("GPU drained")
                elif "LogAndroid: Exiting is over" in line:
                    markers.append("clean exit")
                elif "Fatal error:" in line or "Ensure condition failed:" in line:
                    markers.append(line.strip()[:180])
        timestamp = time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime(file.stat().st_mtime))
        print(timestamp, file.name, " | ".join(markers[:8]) or "no markers")

    print("\nNative signal reports in the last seven days (Frame local time)")
    result = subprocess.run(["journalctl", "--quiet", "--no-pager", "-o", "short-iso",
                             "--since", "7 days ago", "-n", "20",
                             "--grep", r"c1224\.traddadvr\).*signal"],
                            text=True, stdout=subprocess.PIPE, timeout=30)
    if result.returncode not in (0, 1):
        raise SystemExit("Unable to query the Frame journal.")
    print(result.stdout.strip() or "No matching records retained.")


def launch(app_id, test_exit):
    if game_container():
        raise SystemExit("Trad Dad VR is already running.")
    data = game_data(app_id)
    log = data / "TradDadVR/Saved/Logs/TradDadVR.log"
    override = data / "UECommandLine.txt"
    # Recover only our own override if SteamOS restarted mid-test.
    def clear_probe():
        if override.is_file() and override.read_bytes() == EXIT_PROBE.encode():
            override.unlink()

    clear_probe()
    if test_exit:
        if not data.is_dir() or override.exists() or (data / "uecommandline.txt").exists():
            raise SystemExit("Exit tests need a previously launched build with no command-line override.")
        with override.open("x") as file:
            file.write(EXIT_PROBE)

    def loaded():
        try:
            return (log.stat().st_mtime_ns >= started
                    and "Load map complete /Game/Maps/L_Main" in log.read_text(errors="replace"))
        except FileNotFoundError:
            return False

    started = time.time_ns()
    try:
        game_id = (app_id << 32) | 0x02000000
        subprocess.Popen(["steam", f"steam://rungameid/{game_id}"], start_new_session=True,
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        wait_until(loaded, f"Steam did not load L_Main. Check {log}.", 90)
    finally:
        if test_exit:
            clear_probe()

    name = game_container()
    if name != f"lepton-steamlaunch-{app_id}" or not podman("exec", name, "pidof", PACKAGE):
        raise SystemExit("Steam loaded the map but the game is no longer running.")
    print(f"Steam game {game_id} loaded /Game/Maps/L_Main", flush=True)
    if test_exit:
        wait_until(lambda: not game_container(), f"OpenXR exit timed out. Check {log}.")
        trace = log.read_text(errors="replace")
        for marker in ("TestXRExit xrRequestExitSession returned 0", "FrameOpenXR: GPU work drained",
                       "LogAndroid: Exiting is over"):
            if marker not in trace:
                raise SystemExit(f"Exit test failed. Missing '{marker}' in {log}.")
        print("OpenXR exit completed.", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["check", "stop", "launch", "report"])
    parser.add_argument("--exit-cycles", type=int, default=0)
    args = parser.parse_args()
    if args.action == "report":
        report(shortcut_id())
    elif args.action != "launch":
        ensure_stopped(args.action == "stop")
    else:
        app_id = shortcut_id()
        for _ in range(args.exit_cycles):
            launch(app_id, test_exit=True)
            # Steam can still be removing tracked processes after Lepton exits.
            time.sleep(5)
        launch(app_id, test_exit=False)
