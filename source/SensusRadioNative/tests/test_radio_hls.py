#!/usr/bin/env python3
"""Compile and run focused host tests for HLS playlist parsing."""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(HERE, "ihu"))
import toolchain


class RadioHlsTest(unittest.TestCase):
    def test_parser(self):
        with tempfile.TemporaryDirectory(prefix="sensus-radio-hls-") as temp:
            exe = os.path.join(temp, "radio_hls_test.exe")
            command = (
                toolchain.zig("cc")
                + [
                    "-std=c99",
                    "-Wall",
                    "-Wextra",
                    "-I",
                    os.path.join(HERE, "core"),
                    "-o",
                    exe,
                    os.path.join(HERE, "tests", "radio_hls_test.c"),
                    os.path.join(HERE, "core", "radio", "radio_hls.c"),
                ]
            )
            subprocess.run(command, check=True, capture_output=True, text=True)
            result = subprocess.run(
                [exe], check=True, capture_output=True, text=True
            )
            self.assertIn("HLS parser tests passed", result.stdout)


if __name__ == "__main__":
    unittest.main()
