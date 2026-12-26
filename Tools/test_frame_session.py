"""Offline tests. Never contact Steam, a container, or the user's game data."""

import contextlib
import io
import os
from pathlib import Path, PurePosixPath
import struct
import tempfile
import unittest
from unittest.mock import call, patch

import FrameSession as frame


class FrameSessionTests(unittest.TestCase):
    def setUp(self):
        stack = contextlib.ExitStack()
        self.addCleanup(stack.close)
        stack.enter_context(contextlib.redirect_stdout(io.StringIO()))
        self.root = Path(stack.enter_context(tempfile.TemporaryDirectory()))
        stack.enter_context(patch.object(frame, "STEAM", self.root))
        stack.enter_context(patch.object(frame, "APK", PurePosixPath("/devkit/TradDadVR.apk")))
        self.podman = stack.enter_context(patch.object(frame, "podman"))
        self.steam = stack.enter_context(patch.object(frame.subprocess, "Popen"))

    def test_exact_mount_before_force_stop(self):
        other, target = "lepton-steamlaunch-12", "lepton-steamlaunch-34"
        self.podman.side_effect = [
            f"adb\n{other}\n{target}", f"{frame.APK}.bak", f"/other\n{frame.APK}", "", "",
        ]
        frame.ensure_stopped(True)
        self.assertEqual([x for x in self.podman.call_args_list if x.args[0] == "exec"],
                         [call("exec", target, "am", "force-stop", frame.PACKAGE)])
        self.assertEqual(self.podman.call_args.args[0], "ps")

    def test_keep_climb_does_not_close_game(self):
        self.podman.side_effect = ["lepton-steamlaunch-1", str(frame.APK)]
        with self.assertRaisesRegex(SystemExit, "Exit Trad Dad VR"):
            frame.ensure_stopped(False)
        self.assertEqual(self.podman.call_count, 2)

    def test_unique_shortcut_matches_name_and_apk(self):
        path = self.root / "userdata/1/config/shortcuts.vdf"
        path.parent.mkdir(parents=True)

        def entry(app_id, apk):
            return (b'\x02appid\0' + struct.pack("<I", app_id)
                    + b'\x01appname\0Devkit Game: TradDadVR\0\x01exe\0"' + bytes(apk) + b'"\0')

        path.write_bytes(entry(77, PurePosixPath("/other/TradDadVR.apk")) + entry(0x80123456, frame.APK))
        self.assertEqual(frame.shortcut_id(), 0x80123456)
        path.write_bytes(path.read_bytes() + entry(88, frame.APK))
        with self.assertRaisesRegex(SystemExit, "unique"):
            frame.shortcut_id()

    def test_launch_waits_for_a_fresh_main_map_and_live_process(self):
        app_id = 0x80123456
        log = frame.game_data(app_id) / "TradDadVR/Saved/Logs/TradDadVR.log"
        log.parent.mkdir(parents=True)
        line = "LogGlobalStatus: LoadMap Load map complete /Game/Maps/L_Main"
        self.podman.return_value = "4321"

        def verify(check, *args):
            self.assertFalse(check())
            log.write_text(line)
            os.utime(log, (1, 1))
            self.assertFalse(check())
            log.write_text(line + "Menu\n")
            self.assertFalse(check())
            log.write_text(line + "\nLoaded\n")
            self.assertTrue(check())

        name = f"lepton-steamlaunch-{app_id}"
        with patch.object(frame, "game_container", side_effect=[None, name]), \
                patch.object(frame, "wait_until", side_effect=verify), \
                patch.object(frame.time, "time_ns", return_value=2_000_000_000):
            frame.launch(app_id)
        self.assertEqual(self.steam.call_args.args[0], ["steam", f"steam://rungameid/{0x8012345602000000}"])
        self.podman.assert_called_once_with("exec", name, "pidof", frame.PACKAGE)

    def test_interrupted_probe_only_removes_its_own_override(self):
        self.podman.return_value = ""
        data = frame.game_data(34)
        data.mkdir(parents=True)
        command = data / "UECommandLine.txt"
        self.steam.side_effect = OSError("offline")
        for probe in (frame.EXIT_PROBE, frame.automation_probe(), frame.automation_probe(8)):
            command.write_bytes(probe.encode())
            with self.assertRaisesRegex(OSError, "offline"):
                frame.launch(34, probe)
            self.assertFalse(command.exists())
        custom = frame.automation_probe(8).strip().encode() + b" -custom\n"
        command.write_bytes(custom)
        with self.assertRaisesRegex(SystemExit, "override"):
            frame.launch(34, frame.EXIT_PROBE)
        self.assertEqual(command.read_bytes(), custom)

    def test_benchmarks_need_distinct_performance_tests(self):
        trace = (
            "LogAutomationCommandLine: Display: Found 2 automation tests\n"
            "LogAutomationController: Test Completed. Result={Success} Path={TradDadVR.Performance.Contacts}\n"
            "LogAutomationController: Test Completed. Result={Success} Path={TradDadVR.Performance.RopeMesh}\n"
            "LogAutomationCommandLine: Display: **** TEST COMPLETE. EXIT CODE: 0 ****\n"
        )
        frame.check_automation(trace, 0)
        for bad in (trace.replace("RopeMesh", "Contacts"), trace.replace("Performance.", "Climbing.")):
            with self.assertRaises(SystemExit):
                frame.check_automation(bad, 0)

    def test_automation_requires_exact_suite_and_complete_ordered_results(self):
        trace = (
            "LogAutomationCommandLine: Display: Found 1 automation tests\n"
            "LogAutomationController: Benchmark Scene cycle 1: four visits\n"
            "LogAutomationController: Benchmark Scene cycle 2 took 1 ms for six visits\n"
            "LogAutomationController: Display: Test Completed. Result={Success} "
            "Name={SceneChanges} Path={TradDadVR.Soak.SceneChanges}\n"
            "LogAutomationCommandLine: Display: **** TEST COMPLETE. EXIT CODE: 0 ****\n"
        )
        frame.check_automation(trace, 2)
        for bad in (trace.replace("Found 1", "Found 0"), trace.replace("Found 1", "Found 2"),
                    trace.replace("Success", "Fail"), trace.replace("cycle 1", "cycle 2"),
                    trace.replace("SceneChanges", "SceneChangesExtra"), trace.replace("EXIT CODE: 0", "EXIT CODE: 1"),
                    trace + "Ensure condition failed:", trace + "Fatal error:"):
            with self.subTest(trace=bad), self.assertRaises(SystemExit):
                frame.check_automation(bad, 2)


if __name__ == "__main__":
    unittest.main()
