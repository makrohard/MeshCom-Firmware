"""softnode.py: what the proofs in checks/*.py share: the built programs, a folder, start, wait, end.

tools/check runs every checks/*.py as a unittest file and says where things are, in the environment:
  SOFTNODE_NODE    the built meshcom-node
  SOFTNODE_AIR     the folder with meshcom-air and meshcom-air-cable
  SOFTNODE_WORK    a folder for this run; each proof file gets its own folder below it
  SOFTNODE_BRIDGE  a meshcom-loraham-bridge binary; only `check full --bridge` gives it
  SOFTNODE_SET     quick or full: a long proof runs in full only (@unittest.skipUnless(softnode.FULL, ...))

A proof file uses it like this:

    import softnode

    class Page(softnode.Case):
        def test_the_page_answers(self):
            node = self.start("A", f"--net_addr={softnode.address(1)}")
            self.assertTrue(self.wait_line("A.out", "[BOOT];ready", 30))

Every program a test starts is ended when the test ends, whatever happened in it.
"""
import os
import shutil
import socket
import subprocess
import sys
import time
import unittest
from pathlib import Path

NODE = os.environ.get("SOFTNODE_NODE", "")
AIR = os.environ.get("SOFTNODE_AIR", "")
BRIDGE = os.environ.get("SOFTNODE_BRIDGE", "")
FULL = os.environ.get("SOFTNODE_SET") == "full"


def address(n):
    """The n-th loopback address of this run (n = 1..254): no two runs on one PC share one, so two
    windows can run the same proof at the same time and every node keeps the firmware's own ports."""
    pid = os.getpid()
    return f"127.{1 + pid // 256 % 254}.{pid % 256}.{n}"


def free_port():
    """A TCP port nobody listens on right now, for a stand-in server of a proof."""
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class Case(unittest.TestCase):
    """A test with its own empty folder self.work and programs that end with it."""

    def setUp(self):
        base = Path(os.environ.get("SOFTNODE_WORK") or self.skipTest("SOFTNODE_WORK is not set: run tools/check"))
        self.work = base / Path(sys.modules[type(self).__module__].__file__).stem / self._testMethodName
        shutil.rmtree(self.work, ignore_errors=True)
        self.work.mkdir(parents=True)
        self.started = []
        self.addCleanup(self.end_all)

    def start(self, name, *arguments, program=None, folder=None, stdin=subprocess.PIPE):
        """Start a node (or `program`) with the folder self.work/<folder or name>; its output goes to
        self.work/<name>.out and <name>.err. Returns the process; write console lines to its stdin."""
        with open(self.work / f"{name}.out", "ab") as out, open(self.work / f"{name}.err", "ab") as err:
            process = subprocess.Popen(
                [str(program or NODE), f"--dir={self.work / (folder or name)}", *map(str, arguments)],
                stdin=stdin, stdout=out, stderr=err, cwd=self.work)
        self.started.append(process)
        return process

    def wait_line(self, file, text, seconds, count=1):
        """The `count`-th line of self.work/<file> that holds `text`, or None when `seconds` have passed.
        Waits for the line, never for a fixed time."""
        end = time.monotonic() + seconds
        while True:
            try:
                lines = [line for line in (self.work / file).read_text(errors="replace").splitlines() if text in line]
                if len(lines) >= count:
                    return lines[count - 1]
            except FileNotFoundError:
                pass
            if time.monotonic() > end:
                return None
            time.sleep(0.1)

    def end_all(self):
        for process in self.started:
            if process.poll() is None:
                process.kill()
            process.wait()
            if process.stdin:
                process.stdin.close()
