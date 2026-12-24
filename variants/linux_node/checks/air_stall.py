"""A stalled network does not hold the radio: two real nodes that hear each other (meshes/real2.mesh),
the air on the real clock, and a name server that takes a question and never answers.

MeshCom asks for a name from its main loop, and while the PC's resolver waits a frame from the radio
waits too. The net part limits the resolver's wait unless the user set one (RES_OPTIONS, net/src/net_node.cpp).
Here node A asks, node B sends its position at that moment, and the time is taken from B's frame on the
air until A prints it (`--setinfo on`: MeshCom's line for a frame it has taken from its radio)."""
import os
import socket
import subprocess
import time
import unittest
import unittest.mock
from pathlib import Path

import softnode
from air_runner import OURS
from net import NAME_SERVER, in_own_namespace
from page import READY, say

SECONDS = 6  # a node prints a frame within this time while its name server is silent
USERS_LIMIT = {"RES_OPTIONS": "timeout:5 attempts:2"}  # a user's own, longer wait for a name


@unittest.skipUnless(softnode.FULL, "full set only: about 25 s, the control up to 50 s")
class Stall(softnode.Case):
    def air_lines(self, text):
        return [line for line in (self.work / "air/air.log").read_text().splitlines() if text in line]

    def seconds_until_a_prints_the_frame(self, environment, patience):
        """Node A, started with `environment`, waits for a name; then B sends. Returns the seconds from
        B's frame on the air until A prints it, or None when `patience` seconds have passed."""
        (self.work / "air").mkdir()
        # The air's folder by a relative name: a socket's path has room for 107 characters.
        with open(self.work / "air.out", "wb") as out:
            air = subprocess.Popen(
                [Path(softnode.AIR) / "meshcom-air", "--mesh", OURS / "meshes/real2.mesh", "--dir", "air",
                 "--clock", "real"], cwd=self.work, stdout=out, stderr=subprocess.STDOUT)
        self.started.append(air)
        self.assertTrue(self.wait_line("air.out", "air ready", 10), (self.work / "air.out").read_text())
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as server:
            server.bind((NAME_SERVER, 53))
            b = self.start("B", "--net_off=1", "--radio=unix:air/B.radio")
            with unittest.mock.patch.dict(os.environ, environment):
                a = self.start("A", f"--net_addr={softnode.address(1)}", f"--net_port_80={softnode.free_port()}",
                               "--radio=unix:air/A.radio")
            for name in "AB":
                self.assertTrue(self.wait_line(f"{name}.out", READY, 30), name)
            say(self, b, "B", "--setcall XX0AB-1", "--setlat 10.0", "--setlon 20.0", seconds=40)
            say(self, a, "A", "--setcall XX0AA-1", "--setssid linux", "--setpwd linux", "--webserver on", seconds=40)
            # MeshCom starts a node again after these settings: both are back at the air, A is through setup().
            for name in "AB":
                self.assertTrue(self.wait_line("air/air.log", f" UP {name}", 60, count=2), name)
            self.assertTrue(self.wait_line("A.out", READY, 30, count=2))
            say(self, a, "A", "--setinfo on", seconds=40)  # this switch does not outlast a start
            server.setblocking(False)
            try:
                while True:  # the questions of A's start are not the one that is waited for below
                    server.recvfrom(512)
            except BlockingIOError:
                pass
            links_lost = len(self.air_lines(" DOWN A"))
            # An address by name for MeshCom's messages to another program: the main loop asks for it.
            a.stdin.write(b"--extudpip silent.example\n--extudp on\n")
            a.stdin.flush()
            server.settimeout(20)
            try:
                server.recvfrom(512)
            except TimeoutError:
                self.fail("A did not ask for a name within 20 s")
            sent_before = len(self.air_lines(" TX B "))
            printed_before = (self.work / "A.out").read_text(errors="replace").count("RX-LoRa2")
            b.stdin.write(b"--sendpos\n")
            b.stdin.flush()
            self.assertTrue(self.wait_line("air/air.log", " TX B ", 15, count=sent_before + 1), "B did not send")
            sent = time.monotonic()
            printed = self.wait_line("A.out", "RX-LoRa2", patience, count=printed_before + 1)
            waited = time.monotonic() - sent
            self.assertEqual(len(self.air_lines(" DOWN A")), links_lost, "A lost the link to its radio")
            return waited if printed else None

    def test_a_frame_is_printed_within_seconds_while_the_name_server_is_silent(self):
        if not in_own_namespace(self):
            return
        waited = self.seconds_until_a_prints_the_frame({}, 30)
        self.assertTrue(waited is not None and waited < SECONDS, "A printed B's frame after "
                        f"{waited and round(waited, 1)} s (None: not in 30 s), the most is {SECONDS} s")

    def test_control_under_a_users_longer_wait_the_frame_is_not_printed_in_that_time(self):
        if not in_own_namespace(self):
            return
        waited = self.seconds_until_a_prints_the_frame(USERS_LIMIT, SECONDS)
        self.assertIsNone(waited, "control: A printed the frame although it waited for a name under the user's limit")


if __name__ == "__main__":
    unittest.main()
