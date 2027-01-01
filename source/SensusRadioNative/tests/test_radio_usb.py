#!/usr/bin/env python3
"""Verify the host service imports playlist config from a discovered UH drive."""
import json
import os
import shutil
import socket
import subprocess
import tempfile
import time
import unittest
from urllib.request import Request, urlopen

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SERVICE = os.path.join(HERE, "build", "host", "radiosvc.exe")
TEST_URL = "https://127.0.0.1:1/playlist.m3u"


class RadioUsbTest(unittest.TestCase):
    def test_imports_config_from_dynamic_mount(self):
        self.assertTrue(
            os.path.isfile(SERVICE),
            "Build the host service first with: python build.py host",
        )

        root = tempfile.mkdtemp(prefix="sensus-radio-usb-")
        process = None
        try:
            usb_config = os.path.join(root, "UH3", "SensusRadio", "playlist-url.txt")
            os.makedirs(os.path.dirname(usb_config))
            with open(usb_config, "w", encoding="utf-8", newline="") as f:
                f.write(TEST_URL)

            with socket.socket() as sock:
                sock.bind(("127.0.0.1", 0))
                port = sock.getsockname()[1]

            process = subprocess.Popen(
                [SERVICE, "--root", root, "--port", str(port)],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            data = os.path.join(root, "HDD3", "Qt", "0x000000E7", "data")
            saved = os.path.join(data, "playlist-url.txt")
            log = os.path.join(data, "radio-v2.log")
            deadline = time.time() + 8
            while time.time() < deadline and not os.path.isfile(saved):
                if process.poll() is not None:
                    break
                time.sleep(0.1)

            self.assertTrue(os.path.isfile(saved), "USB config was not imported")
            with open(saved, encoding="utf-8") as f:
                self.assertEqual(f.read(), TEST_URL)
            with open(log, encoding="utf-8", errors="replace") as f:
                text = f.read()
            self.assertIn("Radio USB: discovered 1 USB drive(s).", text)
            self.assertIn("Radio USB: checking \\UH3\\SensusRadio\\playlist-url.txt", text)
            self.assertIn("Radio USB: playlist URL imported.", text)

            with urlopen(
                "http://127.0.0.1:%d/api/diagnostics" % port, timeout=3
            ) as response:
                diagnostics = json.loads(response.read().decode("utf-8"))
            self.assertEqual(diagnostics["audioTestState"], "idle")
            self.assertEqual(diagnostics["audioTestError"], "")
            self.assertEqual(diagnostics["serviceVersion"], "0.2.6")
            self.assertEqual(diagnostics["usbDriveCount"], 1)
            self.assertEqual(diagnostics["usbStatus"], "imported")

            request = Request(
                "http://127.0.0.1:%d/api/audio-test" % port,
                data=b"",
                method="POST",
            )
            with urlopen(request, timeout=3) as response:
                result = json.loads(response.read().decode("utf-8"))
            self.assertFalse(result["ok"])
            self.assertIn("worker is not ready", result["error"])

            stop_request = Request(
                "http://127.0.0.1:%d/api/audio-test/stop" % port,
                data=b"",
                method="POST",
            )
            with urlopen(stop_request, timeout=3) as response:
                stop_result = json.loads(response.read().decode("utf-8"))
            self.assertFalse(stop_result["ok"])
            self.assertIn("worker is not ready", stop_result["error"])

            playlist = os.path.join(data, "stations.m3u")
            with open(playlist, "w", encoding="utf-8", newline="\n") as f:
                f.write(
                    "#EXTM3U\n"
                    "#EXTINF:-1,Station One\n"
                    "https://127.0.0.1:1/one.m3u8\n"
                    "#EXTINF:-1,Station Two\n"
                    "https://127.0.0.1:1/two.m3u8\n"
                )

            play_request = Request(
                "http://127.0.0.1:%d/api/play?index=1" % port,
                data=b"",
                method="POST",
            )
            with urlopen(play_request, timeout=8) as response:
                play_result = json.loads(response.read().decode("utf-8"))
            self.assertTrue(play_result["ok"])

            with urlopen(
                "http://127.0.0.1:%d/api/player" % port, timeout=3
            ) as response:
                player = json.loads(response.read().decode("utf-8"))
            self.assertEqual(player["index"], 1)
            self.assertEqual(player["station"], "Station Two")

            with urlopen(
                "http://127.0.0.1:%d/api/stations" % port, timeout=3
            ) as response:
                stations = json.loads(response.read().decode("utf-8"))
            self.assertEqual(stations["selected"], 1)

            selection = os.path.join(data, "station-selection.txt")
            with open(selection, encoding="utf-8") as f:
                self.assertEqual(f.read(), "https://127.0.0.1:1/two.m3u8")

            stop_playback = Request(
                "http://127.0.0.1:%d/api/playback/stop" % port,
                data=b"",
                method="POST",
            )
            with urlopen(stop_playback, timeout=8) as response:
                playback_stop_result = json.loads(response.read().decode("utf-8"))
            self.assertTrue(playback_stop_result["ok"])

            with urlopen(
                "http://127.0.0.1:%d/api/player" % port, timeout=3
            ) as response:
                stopped = json.loads(response.read().decode("utf-8"))
            self.assertEqual(stopped["state"], "stopped")
            self.assertEqual(stopped["error"], "")
        finally:
            if process and process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
            shutil.rmtree(root)

    def test_detects_mounted_drive_when_playlist_url_is_already_saved(self):
        self.assertTrue(
            os.path.isfile(SERVICE),
            "Build the host service first with: python build.py host",
        )

        root = tempfile.mkdtemp(prefix="sensus-radio-usb-configured-")
        process = None
        try:
            data = os.path.join(root, "HDD3", "Qt", "0x000000E7", "data")
            os.makedirs(data)
            saved = os.path.join(data, "playlist-url.txt")
            with open(saved, "w", encoding="utf-8") as f:
                f.write("https://127.0.0.1:1/saved.m3u")

            usb_config = os.path.join(
                root, "UH3", "SensusRadio", "playlist-url.txt"
            )
            os.makedirs(os.path.dirname(usb_config))
            with open(usb_config, "w", encoding="utf-8") as f:
                f.write("https://127.0.0.1:1/usb.m3u")

            with socket.socket() as sock:
                sock.bind(("127.0.0.1", 0))
                port = sock.getsockname()[1]

            process = subprocess.Popen(
                [SERVICE, "--root", root, "--port", str(port)],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            deadline = time.time() + 8
            diagnostics = None
            while time.time() < deadline and process.poll() is None:
                try:
                    with urlopen(
                        "http://127.0.0.1:%d/api/diagnostics" % port,
                        timeout=1,
                    ) as response:
                        diagnostics = json.loads(
                            response.read().decode("utf-8")
                        )
                    break
                except OSError:
                    time.sleep(0.1)

            self.assertIsNotNone(diagnostics, "Service API did not start")
            self.assertEqual(diagnostics["usbDriveCount"], 1)
            self.assertEqual(diagnostics["usbStatus"], "config-present")
            with open(saved, encoding="utf-8") as f:
                self.assertEqual(f.read(), "https://127.0.0.1:1/saved.m3u")
        finally:
            if process and process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
            shutil.rmtree(root)


if __name__ == "__main__":
    unittest.main()
