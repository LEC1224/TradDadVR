"""Offline tests. Never contact Steam, a container, or the user's game data."""

import base64
import contextlib
import io
import os
from pathlib import Path, PurePosixPath
import struct
import tempfile
import unittest
from unittest.mock import call, patch

import FrameLibrary as library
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

    def register(self, app_id=0x80123456, name=frame.DEVKIT_TITLE, apk=None, account=1, append=False):
        path = self.root / f"userdata/{account}/config/shortcuts.vdf"
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("ab" if append else "wb") as file:
            file.write(b'\x02appid\0' + struct.pack("<I", app_id)
                       + b'\x01AppName\0' + name.encode()
                       + b'\0\x01Exe\0"' + bytes(apk or frame.APK) + b'"\0')
        return path.parent

    def test_unique_shortcut_matches_name_and_apk(self):
        for name in (frame.DEVKIT_TITLE, frame.TITLE):
            self.register(app_id=77, name=name, apk=PurePosixPath("/other/TradDadVR.apk"))
            self.register(app_id=78, name="Unrelated", append=True)
            self.register(name=name, append=True)
            self.assertEqual(frame.shortcut_id(), 0x80123456)
            self.register(app_id=88, append=True)
            with self.assertRaisesRegex(SystemExit, "unique"):
                frame.shortcut_id()

    def test_ambiguous_account_does_not_change_the_library(self):
        self.register()
        self.register(account=2)
        with patch.object(library, "publish") as publish, self.assertRaisesRegex(SystemExit, "unique"):
            library.install(self.root)
        publish.assert_not_called()

    def test_library_migrates_in_place_and_only_repairs_changed_art(self):
        grid = self.register() / "grid"
        grid.mkdir()
        images = {name: b"\x89PNG\r\n\x1a\n" + name.encode() for _, name, _ in library.ART}
        for name, image in images.items():
            (self.root / name).write_bytes(image)

        async def steam(shortcut, changes):
            self.assertEqual(shortcut.app_id, 0x80123456)
            self.register(name=frame.TITLE)
            for slot, filename, suffix in library.ART:
                if slot in changes:
                    self.assertEqual(base64.b64decode(changes[slot]), images[filename])
                    (grid / f"{shortcut.app_id}{suffix}.png").write_bytes(images[filename])

        with patch.object(library, "publish", side_effect=steam) as publish:
            library.install(self.root)
            self.assertEqual(set(publish.call_args.args[1]), {0, 1, 2, 3})
            self.assertEqual(frame.find_shortcut().name, "Trad Dad VR")
            library.install(self.root)
            self.assertEqual(publish.call_count, 1)
            (grid / f"{0x80123456}_hero.png").write_bytes(b"old")
            library.install(self.root)
            self.assertEqual(set(publish.call_args.args[1]), {1})

    def test_wrong_shortcut_after_rename_is_not_success(self):
        self.register()

        async def changed_id(*args):
            self.register(app_id=73, name=frame.TITLE)

        def verify(check, *args, **kwargs):
            self.assertFalse(check())
            raise SystemExit("not saved")

        with patch.object(library, "changes", return_value={}), \
                patch.object(library, "publish", side_effect=changed_id), \
                patch.object(frame, "wait_until", side_effect=verify), self.assertRaisesRegex(SystemExit, "not saved"):
            library.install(self.root)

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
