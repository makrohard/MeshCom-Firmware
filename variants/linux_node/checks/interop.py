"""Proof that the Linux node and MeshCom on a board understand each other: one Linux node and one emulator node
(MeshCom's ESP32 build in QEMU) on one simulated air, a message to the other's call each way, each
acknowledged. The test runs in a network namespace of its own (net.py), as the gateway proof does.

The emulator is not part of this tree. SOFTNODE_EMULATOR is the path of a program that starts one emulator
node and stays in the foreground: <program> <folder> <index> <web port> <console port> <radio port>. The node's page
then answers on 127.0.0.1:<web port>, and its radio connects to 127.0.0.1:<radio port>.
"""
import http.client
import os
import subprocess
import unittest
import urllib.parse
from pathlib import Path

from gateway import until
from net import in_own_namespace
from page import READY, fetch

import softnode

EMULATOR = os.environ.get("SOFTNODE_EMULATOR", "")
LINUX, BOARD = "XX1LLL-1", "XX1EEE-2"


def get(node, path):
    """The text of one page of a node, "" when no whole answer comes. An emulator node's port is open before
    its page is: a question asked too early is cut off or never answered. A slow node cuts a page short."""
    try:
        return fetch(*node, path)[1]
    except (OSError, http.client.HTTPException):
        return ""


def messages(node):
    return get(node, "/?getmessages")


def acknowledged(node, text):
    """Whether the page of the sender `node` shows its message `text` as acknowledged. MeshCom writes a tick
    in front of an own message (web_functions.cpp, where it prints the message list): data-st="1" = heard,
    "2" = acknowledged."""
    return any(text in message and 'data-st="2"' in message
               for message in messages(node).split('<div class="message '))


@unittest.skipUnless(softnode.FULL, "takes about a minute: in the full set only")
@unittest.skipUnless(EMULATOR, "no emulator starter: set SOFTNODE_EMULATOR to a program that starts one emulator "
                     "node: <folder> <index> <web port> <console port> <radio port>")
class Interop(softnode.Case):
    def test_linux_node_and_emulator_node_exchange_acknowledged_messages(self):
        if not in_own_namespace(self):
            return
        self.air("node L\nnode E\nlink L E rssi=-90 snr=8\n")
        linux, board = (softnode.address(1), softnode.free_port()), ("127.0.0.1", softnode.free_port())
        node = self.start("L", f"--net_addr={linux[0]}", f"--net_port_80={linux[1]}", "--radio=unix:air/L.radio")
        # The starter leaves QEMU and its GPS feeder behind when only its own process is ended, and its
        # next start is then refused. In a process namespace of its own all of it ends with end_all()'s kill.
        radio_port = (self.work / "air/E.port").read_text().strip().rsplit(":", 1)[1]
        with open(self.work / "E.out", "ab") as out:
            starter = subprocess.Popen(
                ["unshare", "-mpf", "--kill-child", "--mount-proc", Path(EMULATOR).resolve(), self.work / "E", "0",
                 str(board[1]), str(softnode.free_port()), radio_port],
                stdout=out, stderr=subprocess.STDOUT, cwd=self.work)
        self.started.append(starter)

        def board_answers():
            self.assertIsNone(starter.poll(), "the starter ended: " + (self.work / "E.out").read_text(errors="replace"))
            return get(board, "/")
        # L repeats nothing: a repeat can fall into the moment in which the other node sends.
        self.seen("L.out", READY, 30)
        self.say(node, "L", f"--setcall {LINUX}", "--mesh off", "--setssid linux", "--setpwd linux", "--webserver on")
        self.seen("L.out", READY, 60, count=2)
        # MeshCom restarts a node 15 s after a new call: nothing is sent before the emulator node's radio
        # has come to the air a second time and its page shows the call.
        until(self, board_answers, 150, "the emulator node's page did not answer")
        get(board, "/setparam/?manualcommand=" + urllib.parse.quote(f"--setcall {BOARD}"))
        self.seen("air/air.log", " UP E ", 120, count=2)
        until(self, lambda: BOARD in get(board, "/"), 60, "the emulator node does not show its new call")

        # An emulator node is slow on a busy PC (its restart took 4 to 52 s in our runs), so the limits are
        # wide; each is below the 300 s that tools/check gives a proof file.
        for sender, receiver, call, name, text in ((linux, board, BOARD, "E", "from linux to the board"),
                                                   (board, linux, LINUX, "L", "from the board to linux")):
            until(self, lambda: (page := messages(receiver)) and text not in page, 60,
                  f"control: {name}'s page does not answer or has the text before it was sent")
            get(sender, "/?sendmessage&" + urllib.parse.urlencode({"tocall": call, "message": text},
                                                                  quote_via=urllib.parse.quote))
            until(self, lambda: text in messages(receiver), 120, f"{name}'s page does not show the message for it")
            until(self, lambda: acknowledged(sender, text), 120, f"the message to {name} is not shown as acknowledged")
            self.assertTrue(self.heard(name, text.encode()), f"{name} did not hear the message on the air")


if __name__ == "__main__":
    unittest.main()
