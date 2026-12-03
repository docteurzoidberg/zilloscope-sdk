"""Unit tests of the detached instances (tools/zstool/process.py):

    python3 -m unittest discover -s tests/tools
"""
import os
import socket
import sys
import time
import unittest
from pathlib import Path

from helpers import temporary_folder

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))

from zstool import process  # noqa: E402


class Uptime(unittest.TestCase):
    def check(self, seconds, expected):
        file = Path(temporary_folder()) / "server.pid"
        file.write_text("1\n", encoding="utf-8")
        then = time.time() - seconds
        os.utime(file, (then, then))
        self.assertEqual(process.uptime(file), expected)

    def test_formats(self):
        self.check(5, "00:05")
        self.check(3 * 3600 + 4 * 60 + 5, "03:04:05")
        self.check(2 * 86400 + 3600, "2-01:00:00")


class Instance(unittest.TestCase):
    def test_start_running_stop(self):
        directory = Path(temporary_folder())
        pid_file, log = directory / "server.pid", directory / "server.log"
        pid = process.start([sys.executable, "-c", "import time; print('up', flush=True); time.sleep(60)"],
                            directory, dict(os.environ), log, pid_file)
        self.assertEqual(process.running(pid_file), pid)
        for _ in range(50):
            if "up" in log.read_text(encoding="utf-8"):
                break
            time.sleep(0.1)
        started = time.monotonic()
        process.stop(pid)
        self.assertLess(time.monotonic() - started, 5)  # stopped when asked, not forced after the timeout
        for _ in range(40):
            if process.running(pid_file) is None:
                break
            time.sleep(0.1)
        self.assertIsNone(process.running(pid_file))
        self.assertIn("up", log.read_text(encoding="utf-8"))

    def test_pid_taken_by_another_process(self):
        # A pid file left by a restart: the pid now names another process (here this test), which started at
        # another time: not the instance, nothing to stop
        pid_file = Path(temporary_folder()) / "server.pid"
        pid_file.write_text(f"{os.getpid()} 0:1\n", encoding="utf-8")
        self.assertIsNone(process.running(pid_file))
        pid_file.write_text(f"{os.getpid()} {process.identity(os.getpid())}\n", encoding="utf-8")
        self.assertEqual(process.running(pid_file), os.getpid())
        pid_file.write_text(f"{os.getpid()}\n", encoding="utf-8")  # a file of before: the pid alone
        self.assertEqual(process.running(pid_file), os.getpid())

    def test_identity_stays(self):
        self.assertIsNotNone(process.identity(os.getpid()))
        self.assertEqual(process.identity(os.getpid()), process.identity(os.getpid()))

    @unittest.skipUnless(Path("/proc/self/stat").is_file(), "Linux")
    def test_identity_without_the_boot_time(self):
        # From /proc, not psutil's start time: WSL moves the boot time by seconds while it runs
        self.assertRegex(process.identity(os.getpid()), r"^[0-9a-f-]+:\d+$")

    def test_missing_pid_file(self):
        self.assertIsNone(process.running(Path(temporary_folder()) / "none.pid"))


class Ports(unittest.TestCase):
    def test_udp_taken(self):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as holder:
            holder.bind(("0.0.0.0", 0))
            port = holder.getsockname()[1]
            self.assertTrue(process.udp_taken(port)[0])
        self.assertFalse(process.udp_taken(port)[0])

    def test_tcp_listening(self):
        with socket.socket() as server:
            server.bind(("127.0.0.1", 0))
            server.listen()
            port = server.getsockname()[1]
            self.assertTrue(process.tcp_listening(port))
        self.assertFalse(process.tcp_listening(port))


if __name__ == "__main__":
    unittest.main()
