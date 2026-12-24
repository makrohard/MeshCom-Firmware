"""Proofs of the net part on the built node: each node listens on its own address and ports and says so
when a place is taken, an early-closing browser cannot end it, and one line says whether its network is on.
What needs no whole node is a unit check: test/test_softnode_net and test/test_softnode_net_off.
"""
import re
import socket
import subprocess
import unittest
from pathlib import Path

from page import READY, fetch, say

import softnode


def net_lines(case, name):
    """Every line the net part itself wrote for the node `name` of a test."""
    return [line for line in (case.work / f"{name}.err").read_text().splitlines() if line.startswith("[NET ]")]


def ignores_sigpipe(status):
    """From the text of /proc/<pid>/status: does that process ignore SIGPIPE (signal 13)?"""
    return bool(int(re.search(r"^SigIgn:\s*(\w+)", status, re.MULTILINE).group(1), 16) >> 12 & 1)


class Net(softnode.Case):
    def node(self, name, address, web, *arguments):
        node = self.start(name, f"--net_addr={address}", f"--net_port_80={web}", *arguments)
        self.assertTrue(self.wait_line(f"{name}.out", READY, 30), f"node {name} did not start")
        return node

    def test_two_nodes_keep_the_firmwares_port_each_on_its_own_address(self):
        a, b, web = softnode.address(1), softnode.address(2), softnode.free_port()
        # A web server of the PC that listens on all addresses also answers on a node's: asked before a node runs.
        port_80_is_the_pcs = fetch(a, 80, "/")[0] != 0
        for name, address, call in (("A", a, "XX1AAA-1"), ("B", b, "XX1BBB-2")):
            say(self, self.node(name, address, web), name, f"--setcall {call}")
        self.assertTrue("XX1AAA-1 - Meshcom" in fetch(a, web, "/")[1], "node A does not show its own page")
        self.assertTrue("XX1BBB-2 - Meshcom" in fetch(b, web, "/")[1], "node B does not show its own page")
        # Controls: the firmware's own port 80 and an address of no node stay silent.
        if port_80_is_the_pcs:
            print("not shown on this PC: a web server of the PC answers on port 80 of every address")
        else:
            self.assertEqual(fetch(a, 80, "/")[0], 0, "control: port 80 answers, the port setting is not used")
        self.assertEqual(fetch(softnode.address(3), web, "/")[0], 0, "control: a third address answers")
        # Control: a third node on node A's place says so in one line (the firmware does not look at the
        # result and runs on without a page), and node A is not disturbed.
        self.node("C", a, web)
        self.assertEqual(net_lines(self, "C"), [
            "[NET ]...network on", f"[NET ]...cannot open port {web} (asked 80) on {a}: Address already in use"])
        self.assertEqual(net_lines(self, "A"), ["[NET ]...network on"])
        self.assertTrue("XX1AAA-1 - Meshcom" in fetch(a, web, "/")[1], "node A lost its page to the third node")

    def test_the_node_ignores_sigpipe(self):
        # The firmware sends without MSG_NOSIGNAL (its network stack has no signals). With the signal
        # ignored, a browser that closes early ends that one transfer, not the node.
        a, web = softnode.address(1), softnode.free_port()
        node = self.node("A", a, web)
        self.assertTrue(ignores_sigpipe(Path(f"/proc/{node.pid}/status").read_text()))
        # Control: a program this file starts does not ignore it, so the node did not inherit the setting.
        other = subprocess.run(["cat", "/proc/self/status"], capture_output=True, text=True, check=True)
        self.assertFalse(ignores_sigpipe(other.stdout))
        # What it is for, shown once (no proof by itself: whether the node meets the closed connection in
        # the middle of its answer is a matter of timing).
        with socket.create_connection((a, web), timeout=10) as browser:
            browser.sendall(b"GET / HTTP/1.1\r\n\r\n")
        self.assertEqual(fetch(a, web, "/")[0], 200, "the node does not answer after a browser closed early")

    def test_one_line_says_whether_the_network_is_on(self):
        # A simulated clock means a replay: the network is off unless the run says net_off=0. Other parts
        # match these lines whole (the mesh runner fails a replay whose node says "on"), and a node that is
        # off says nothing else: no "cannot open port" for the ports it does not open.
        web = softnode.free_port()
        said = {}
        for n, (name, arguments) in enumerate({
                "replay": ["--clock=sim"], "replay-on": ["--clock=sim", "--net_off=0"],
                "real": [], "real-off": ["--net_off=1"]}.items(), start=1):
            self.node(name, softnode.address(n), web, *arguments)
            said[name] = net_lines(self, name)
        self.assertEqual(said["replay"], ["[NET ]...network off"])
        self.assertEqual(said["real-off"], ["[NET ]...network off"])
        self.assertEqual(said["replay-on"], ["[NET ]...network on"])
        self.assertEqual(said["real"], ["[NET ]...network on"])


if __name__ == "__main__":
    unittest.main()
