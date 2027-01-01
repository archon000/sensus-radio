#!/usr/bin/env python3
"""Test safe single-instance handling and cooperative service handover."""
import ctypes
import json
import os
import shutil
import socket
import subprocess
import tempfile
import threading
import time
import unittest
from ctypes import wintypes
from urllib.request import urlopen

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SERVICE = os.path.join(HERE, "build", "host", "radiosvc.exe")
CERTS = os.path.join(HERE, "content", "cacert.pem")
VERSION = "0.2.7"
VERSION_MAP_SIZE = 32


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def diagnostics(port):
    with urlopen("http://127.0.0.1:%d/api/diagnostics" % port, timeout=1) as response:
        return json.loads(response.read().decode("utf-8"))


def wait_for_service(process, port, timeout):
    deadline = time.time() + timeout
    while time.time() < deadline and process.poll() is None:
        try:
            return diagnostics(port)
        except OSError:
            time.sleep(0.1)
    return None


def set_service_version(root, version):
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.CreateFileMappingW.argtypes = (
        wintypes.HANDLE,
        wintypes.LPVOID,
        wintypes.DWORD,
        wintypes.DWORD,
        wintypes.DWORD,
        wintypes.LPCWSTR,
    )
    kernel32.CreateFileMappingW.restype = wintypes.HANDLE
    kernel32.MapViewOfFile.argtypes = (
        wintypes.HANDLE,
        wintypes.DWORD,
        wintypes.DWORD,
        wintypes.DWORD,
        ctypes.c_size_t,
    )
    kernel32.MapViewOfFile.restype = wintypes.LPVOID
    kernel32.UnmapViewOfFile.argtypes = (wintypes.LPCVOID,)
    kernel32.UnmapViewOfFile.restype = wintypes.BOOL
    kernel32.CloseHandle.argtypes = (wintypes.HANDLE,)
    kernel32.CloseHandle.restype = wintypes.BOOL

    name = "SensusRadioServiceMetaV1" + root.replace("\\", "/")
    mapping = kernel32.CreateFileMappingW(
        wintypes.HANDLE(-1), None, 0x04, 0, VERSION_MAP_SIZE, name
    )
    if not mapping:
        raise ctypes.WinError(ctypes.get_last_error())
    view = kernel32.MapViewOfFile(mapping, 0xF001F, 0, 0, VERSION_MAP_SIZE)
    if not view:
        error = ctypes.get_last_error()
        kernel32.CloseHandle(mapping)
        raise ctypes.WinError(error)
    try:
        current = ctypes.string_at(view, VERSION_MAP_SIZE).split(b"\0", 1)[0]
        if current != VERSION.encode("ascii"):
            raise AssertionError("service metadata did not contain its running version")
        ctypes.memset(view, 0, VERSION_MAP_SIZE)
        ctypes.memmove(view, version.encode("ascii") + b"\0", len(version) + 1)
    finally:
        kernel32.UnmapViewOfFile(view)
        kernel32.CloseHandle(mapping)


def hold_legacy_service_mutex(root):
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.CreateMutexW.argtypes = (
        wintypes.LPVOID,
        wintypes.BOOL,
        wintypes.LPCWSTR,
    )
    kernel32.CreateMutexW.restype = wintypes.HANDLE
    kernel32.CloseHandle.argtypes = (wintypes.HANDLE,)
    kernel32.CloseHandle.restype = wintypes.BOOL
    name = "SensusRadioServiceV2" + root.replace("\\", "/")
    mutex = kernel32.CreateMutexW(None, False, name)
    if not mutex:
        raise ctypes.WinError(ctypes.get_last_error())
    return kernel32, mutex


class SlowTlsServer:
    def __init__(self):
        self.stopping = threading.Event()
        self.listener = socket.socket()
        self.listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.listener.bind(("127.0.0.1", 0))
        self.listener.listen()
        self.listener.settimeout(0.2)
        self.port = self.listener.getsockname()[1]
        self.thread = threading.Thread(target=self.run, daemon=True)
        self.thread.start()

    def run(self):
        while not self.stopping.is_set():
            try:
                connection, _ = self.listener.accept()
            except socket.timeout:
                continue
            except OSError:
                return
            with connection:
                connection.settimeout(0.2)
                while not self.stopping.is_set():
                    try:
                        if not connection.recv(1024):
                            break
                    except socket.timeout:
                        continue
                    except OSError:
                        break

    def close(self):
        self.stopping.set()
        self.listener.close()
        self.thread.join(timeout=2)


class ServiceHandoverTest(unittest.TestCase):
    def setUp(self):
        if os.name != "nt":
            self.skipTest("named Windows objects are required")
        self.assertTrue(
            os.path.isfile(SERVICE),
            "Build the host service first with: python build.py host",
        )

    def start_service(self, root, port):
        return subprocess.Popen(
            [SERVICE, "--root", root, "--port", str(port)],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )

    def stop_process(self, process):
        if process and process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()

    def test_same_version_duplicate_leaves_running_service_alone(self):
        root = tempfile.mkdtemp(prefix="sensus-radio-handover-same-")
        first = second = None
        try:
            port = free_port()
            first = self.start_service(root, port)
            running = wait_for_service(first, port, 8)
            self.assertIsNotNone(running, "First service did not start")
            self.assertEqual(running["serviceVersion"], VERSION)

            second = self.start_service(root, port)
            self.assertEqual(second.wait(timeout=5), 1)
            self.assertIsNone(first.poll(), "Same-version launch stopped the service")
            self.assertEqual(diagnostics(port)["serviceVersion"], VERSION)
        finally:
            self.stop_process(second)
            self.stop_process(first)
            shutil.rmtree(root)

    def test_new_version_replaces_service_with_cooperative_shutdown(self):
        root = tempfile.mkdtemp(prefix="sensus-radio-handover-upgrade-")
        slow_server = SlowTlsServer()
        first = second = None
        try:
            port = free_port()
            while port == slow_server.port:
                port = free_port()
            app = os.path.join(root, "HDD3", "Qt", "0x000000E7", "app")
            data = os.path.join(root, "HDD3", "Qt", "0x000000E7", "data")
            os.makedirs(app)
            os.makedirs(data)
            shutil.copy2(CERTS, os.path.join(app, "cacert.pem"))
            with open(os.path.join(data, "playlist-url.txt"), "w", encoding="ascii") as f:
                f.write("https://127.0.0.1:%d/playlist.m3u" % slow_server.port)

            first = self.start_service(root, port)
            running = wait_for_service(first, port, 8)
            self.assertIsNotNone(running, "First service did not start")
            self.assertEqual(running["serviceVersion"], VERSION)
            deadline = time.time() + 8
            while time.time() < deadline and first.poll() is None:
                if diagnostics(port)["state"] == "downloading":
                    break
                time.sleep(0.05)
            self.assertEqual(diagnostics(port)["state"], "downloading")

            set_service_version(root, "0.2.6")
            second = self.start_service(root, port)
            self.assertEqual(first.wait(timeout=25), 0)
            replacement = wait_for_service(second, port, 15)
            self.assertIsNotNone(replacement, "New service did not start after handover")
            self.assertEqual(replacement["serviceVersion"], VERSION)
        finally:
            self.stop_process(second)
            self.stop_process(first)
            slow_server.close()
            shutil.rmtree(root)

    def test_legacy_service_without_handover_metadata_is_left_alone(self):
        root = tempfile.mkdtemp(prefix="sensus-radio-handover-legacy-")
        process = None
        kernel32, mutex = hold_legacy_service_mutex(root)
        try:
            process = self.start_service(root, free_port())
            self.assertEqual(process.wait(timeout=5), 1)
        finally:
            self.stop_process(process)
            kernel32.CloseHandle(mutex)
            shutil.rmtree(root)


if __name__ == "__main__":
    unittest.main()
