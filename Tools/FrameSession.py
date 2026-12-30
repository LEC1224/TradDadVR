"""Runs on the paired Frame via the PowerShell installer or diagnostics."""

import argparse
from collections import namedtuple
import re
import struct
import subprocess
import time
from pathlib import Path


STEAM = Path.home() / ".steam/steam"
APK = Path.home() / "devkit-game/TradDadVR/TradDadVR.apk"
TITLE = "Trad Dad VR"
DEVKIT_TITLE = "Devkit Game: TradDadVR"
Shortcut = namedtuple("Shortcut", "app_id name config")
PACKAGE = "com.lec1224.traddadvr"
PROJECT = '-project="../../../TradDadVR/TradDadVR.uproject" -vr '
EXIT_PROBE = PROJECT + '-FrameExitProbe -ExecCmds="TradDadVR.TestXRExit"\n'


def automation_probe(cycles=0):
    suite = "Soak.SceneChanges" if cycles else "Performance"
    return (PROJECT + f'-FrameTestProbe -ClimbSoakCycles={cycles} '
            f'-ExecCmds="Automation RunTests TradDadVR.{suite}; Quit"\n')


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


def wait_until(check, message, seconds=45, interval=0.5):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if check():
            return
        time.sleep(interval)
    raise SystemExit(message)


def ensure_stopped(close_game):
    name = game_container()
    if name:
        if not close_game:
            raise SystemExit("Exit Trad Dad VR first or run the installer with -Launch to end the climb.")
        print(f"Closing {PACKAGE} in {name}", flush=True)
        podman("exec", name, "am", "force-stop", PACKAGE)
        wait_until(lambda: not game_container(), "Trad Dad VR did not exit. Upload cancelled.")


def find_shortcut():
    # Keep Valve's devkit ID and the existing Lepton save directory. A new
    # registration can still have Valve's generated name until we rename it.
    entry = re.compile(rb'\x02appid\x00(.{4})\x01appname\x00([^\x00]*)\x00'
                       rb'\x01exe\x00"?' + re.escape(bytes(APK)) + rb'"?\x00', re.I | re.S)
    matches = [Shortcut(struct.unpack("<I", m[1])[0], m[2].decode(), file.parent)
               for file in STEAM.glob("userdata/*/config/shortcuts.vdf")
               for m in entry.finditer(file.read_bytes())
               if m[2] in (DEVKIT_TITLE.encode(), TITLE.encode())]
    if len(matches) != 1:
        raise SystemExit("Cannot identify a unique Steam shortcut for TradDadVR.apk.")
    return matches[0]


def shortcut_id():
    return find_shortcut().app_id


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


def check_automation(trace, cycles):
    # A queue can empty without finding a single test. Check discovery,
    # per-test results, requested scene count and the command-line exit.
    found = re.search(r"LogAutomationCommandLine: .*Found (\d+) automation tests", trace)
    expected = int(found[1]) if found else 0
    passed = re.findall(r"LogAutomationController: .*Test Completed\. Result=\{Success\} .*Path=\{([^}]+)\}", trace)
    matches = (passed == ["TradDadVR.Soak.SceneChanges"] if cycles else
               all(path.startswith("TradDadVR.Performance.") for path in passed))
    completed = [int(i) for i in re.findall(r"LogAutomationController: Benchmark Scene cycle (\d+)\b", trace)]
    errors = [line for line in trace.splitlines() if any(marker in line for marker in
              ("LogAutomationController: Error:", "Fatal error:", "Ensure condition failed:", "No automation tests matched"))]
    for measurement in re.findall(r"LogAutomationController: Benchmark (.*)", trace):
        print(measurement)
    if (not expected or len(passed) != expected or len(set(passed)) != expected
            or not matches or errors
            or completed != list(range(1, cycles + 1))
            or not re.search(r"LogAutomationCommandLine: .*TEST COMPLETE\. EXIT CODE: 0 ", trace)):
        for line in errors[:8]:
            print(line)
        raise SystemExit(f"Failed or incomplete headset run ({len(passed)}/{expected} passed).")
    print(f"Headset tests passed ({expected}/{expected}).", flush=True)


def launch(app_id, probe=None, cycles=0):
    if game_container():
        raise SystemExit("Trad Dad VR is already running.")
    data = game_data(app_id)
    log = data / "TradDadVR/Saved/Logs/TradDadVR.log"
    override = data / "UECommandLine.txt"
    # Recover only our own override if SteamOS restarted mid-test.
    def clear_probe(owned=None):
        if override.is_file():
            contents = override.read_bytes()
            if owned and contents != owned.encode():
                return
            match = re.search(rb"-ClimbSoakCycles=(\d{1,3}) ", contents)
            if contents == EXIT_PROBE.encode() or (match and contents == automation_probe(int(match[1])).encode()):
                override.unlink()

    clear_probe()
    if probe:
        if not data.is_dir() or override.exists() or (data / "uecommandline.txt").exists():
            raise SystemExit("Tests need a previously launched build with no command-line override.")
        with override.open("xb") as file:
            file.write(probe.encode())

    def loaded():
        try:
            return (log.stat().st_mtime_ns >= started
                    and re.search(r"Load map complete /Game/Maps/L_Main\s*$",
                                  log.read_text(errors="replace"), re.MULTILINE) is not None)
        except FileNotFoundError:
            return False

    started = time.time_ns()
    try:
        game_id = (app_id << 32) | 0x02000000
        subprocess.Popen(["steam", f"steam://rungameid/{game_id}"], start_new_session=True,
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        wait_until(loaded, f"Steam did not load L_Main. Check {log}.", 90)
    finally:
        if probe:
            clear_probe(probe)

    name = game_container()
    if name != f"lepton-steamlaunch-{app_id}" or not podman("exec", name, "pidof", PACKAGE):
        raise SystemExit("Steam loaded the map but the game is no longer running.")
    print(f"Steam game {game_id} loaded /Game/Maps/L_Main", flush=True)
    if probe == EXIT_PROBE:
        wait_until(lambda: not game_container(), f"OpenXR exit timed out. Check {log}.")
        trace = log.read_text(errors="replace")
        for marker in ("TestXRExit xrRequestExitSession returned 0", "FrameOpenXR: GPU work drained",
                       "LogAndroid: Exiting is over"):
            if marker not in trace:
                raise SystemExit(f"Exit test failed. Missing '{marker}' in {log}.")
        print("OpenXR exit completed.", flush=True)
    elif probe:
        wait_until(lambda: not game_container(), f"Headset tests timed out. Check {log}.", 120 + 90 * cycles, interval=3)
        check_automation(log.read_text(errors="replace"), cycles)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["check", "stop", "launch", "report"])
    parser.add_argument("--exit-cycles", type=int, default=0)
    parser.add_argument("--soak-cycles", type=int, default=0)
    parser.add_argument("--benchmarks", action="store_true")
    args = parser.parse_args()
    if not 0 <= args.soak_cycles <= 300 or not 0 <= args.exit_cycles <= 20:
        parser.error("Choose up to 300 scene cycles and 20 exit cycles.")
    if args.action == "report":
        report(shortcut_id())
    elif args.action != "launch":
        ensure_stopped(args.action == "stop")
    else:
        app_id = shortcut_id()
        probes = [(EXIT_PROBE, 0)] * args.exit_cycles
        if args.benchmarks:
            probes.append((automation_probe(), 0))
        if args.soak_cycles:
            probes.append((automation_probe(args.soak_cycles), args.soak_cycles))
        for probe, cycles in probes:
            launch(app_id, probe, cycles)
            # Steam can still be removing tracked processes after Lepton exits.
            time.sleep(5)
        launch(app_id)
