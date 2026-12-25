"""Proofs of a cable's end in a mesh file (meshes/cable2.mesh): the simulated clock refuses it, and on
the real clock frames cross the cable both ways between the real node and our bridge, but none from a
time when the cable or the bridge was not there. The cable refuses an address that cannot work."""
import subprocess
import unittest
from pathlib import Path

import softnode
from radio import FRAME_OF_A, READY, Bridges

MESH = Path(__file__).resolve().parents[1] / "meshes/cable2.mesh"
# FRAME_OF_A with the call sign XX0CCC-3 written in: a frame that reaches the daemon before the cable is there.
FRAME_OF_C = FRAME_OF_A.replace(b"AAA-1".hex(), b"CCC-3".hex())


class Cable(Bridges):
    def air(self, clock):
        """The air alone on the mesh with a cable, started in the test's folder; returns the finished call."""
        return subprocess.run(
            [Path(softnode.AIR) / "meshcom-air", "--mesh", MESH, "--dir", ".", "--clock", clock, "--until", "300"],
            capture_output=True, text=True, timeout=60, cwd=self.work, check=False)

    def test_a_mesh_with_a_cable_is_refused_on_the_simulated_clock(self):
        done = self.air("sim")
        self.assertEqual(done.returncode, 2, done.stderr)
        self.assertEqual(done.stderr, f"air: {MESH}: line 8: node X is a cable's end; a cable cannot follow "
                                      "--clock sim, run this mesh with --clock real\n")
        self.assertEqual((done.stdout, list(self.work.iterdir())), ("", []))  # refused before anything is made
        # Control: the same file on the PC's clock starts and runs to its end.
        done = self.air("real")
        self.assertEqual((done.returncode, done.stderr), (0, ""))
        self.assertIn("air ready clock=real nodes=2", done.stdout)
        self.assertTrue((self.work / "air.log").exists())

    def test_an_address_that_cannot_work_is_refused_and_a_side_that_is_not_up_says_why(self):
        cable = Path(softnode.AIR) / "meshcom-air-cable"
        nobody = f"127.0.0.1:{softnode.free_port()}"
        # A name, a port over 65535, a port with a letter, a path one byte longer than a socket's name takes.
        for bad in ("localhost:7000", "127.0.0.1:70000", "127.0.0.1:7000x", "unix:" + "x" * 108):
            for sides, side in ((("--a", bad, "--b", nobody), "a"), (("--a", nobody, "--b", bad), "b")):
                done = subprocess.run([cable, *sides], capture_output=True, text=True, timeout=10, cwd=self.work,
                                      check=False)
                self.assertEqual((done.returncode, done.stdout, done.stderr),
                                 (2, "", f"cable: side {side}: bad address '{bad}'\n"))
        # Control: the longest path that fits and a port nobody listens on are taken. The cable runs on and
        # says for each side why it is not up, in the radio client's words, and not again in every round.
        running = self.program("cable", [cable, "--a", "unix:" + "x" * 107, "--b", nobody])
        self.seen("cable.out", " a NOT UP why=connect-failed", 20)
        self.seen("cable.out", " b NOT UP why=remote-closed", 20)
        self.assertEqual(self.count("cable.out", " NOT UP "), 2)
        self.assertIsNone(running.poll())

    def sent_by_b(self, node, line):
        """The bytes (hex) of the frame that node B puts on the air for the console line `line`."""
        frames = self.count("air/air.log", " TX B ")
        self.say(node, "B", line)
        return self.seen("air/air.log", " TX B ", 15, count=frames + 1).split(" hex=")[1]

    def test_frames_cross_the_cable_both_ways_and_none_without_it(self):
        # The real parts: a simulated LoRaHAM daemon X, our bridge on it, the air with the real node B, and
        # the cable between the air's socket of X and the bridge. Every program runs in the test's folder
        # and names the air's sockets as seen from there, so a deep folder does no harm.
        (self.work / "air").mkdir()
        daemons, options = self.daemons("X")
        port = self.bridge("bridge", *options["X"])
        bridge = self.started[-1]
        self.program("air", [Path(softnode.AIR) / "meshcom-air", "--mesh", MESH, "--dir", "air", "--clock", "real"])
        self.seen("air.out", "air ready", 10)
        b = self.start("B", "--net_off=1", "--radio=unix:air/B.radio")
        self.seen("B.out", READY, 30)
        self.say(b, "B", "--setcall XX0BBB-2", "--setlat 10.0", "--setlon 20.0")
        self.seen("B.out", READY, 40, count=2)
        self.seen("air/air.log", " UP B", 20, count=2)

        # Control first, no cable yet: a frame from each side. B sends one by itself when it starts again (its HEY).
        before_the_cable = self.seen("air/air.log", " TX B ", 20).split(" hex=")[1]
        daemons.stdin.write(f"rx X {FRAME_OF_C} -77 4\n".encode())
        daemons.stdin.flush()
        # The bridge goes to its daemon only while a client is linked to it: the daemon has nobody to hand to.
        self.seen("daemons.out", "lost X: no bridge is connected", 15)

        self.program("cable", [Path(softnode.AIR) / "meshcom-air-cable", "--a", "unix:air/X.radio",
                               "--b", f"127.0.0.1:{port}"])
        self.seen("cable.out", " a UP", 20)
        self.seen("cable.out", " b UP", 20)

        # Mesh to board: a text of B reaches the daemon with the same bytes.
        text = self.sent_by_b(b, "::hello over the cable")
        self.seen("daemons.out", f"tx X {text}", 20)
        self.seen("cable.out", " a>b SENT", 10)

        # Board to mesh: a frame the daemon hears goes on the air as X's and B takes it. The signal values B
        # shows are those of the mesh file's link: the cable carries none.
        daemons.stdin.write(f"rx X {FRAME_OF_A} -77 4\n".encode())
        daemons.stdin.flush()
        self.assertIn(" TX X ", self.seen("air/air.log", f" hex={FRAME_OF_A}", 20))
        self.assertIn(" from=X ", self.seen("air/air.log", " RX B ", 20))
        self.seen("cable.out", " b>a SENT", 10)
        self.say(b, "B", "--mheard")
        self.assertIn("rssi=-83dBm", self.seen("B.out", "[MH] call=XX0AAA-1 ", 10))

        # The bridge ends and starts again on its port: a text of B from the time between is dropped. The
        # control is the text after it: it crosses, and the cable sends in the order it heard.
        self.end(bridge)
        self.seen("cable.out", " b DOWN", 30)
        self.seen("cable.out", " b NOT UP why=remote-closed", 10)
        during_the_outage = self.sent_by_b(b, "::nobody on the far side")
        # The text's own frame, by its length: B also passes on what it heard, and the cable drops that first.
        # The bridge comes back only after the cable has heard the text to its end.
        dropped = self.seen("cable.out", f" a>b DROPPED len={len(during_the_outage) // 2} ", 10)
        self.assertIn(" why=down", dropped)
        self.assertEqual(self.bridge("again", *options["X"], port=port), port)
        self.seen("cable.out", " b UP", 60, count=2)
        self.seen("daemons.out", f"tx X {self.sent_by_b(b, '::the far side is back')}", 20)

        # The control's end, by the bytes and not by a time: later frames crossed both ways, the two from
        # before the cable and the one from the outage never did.
        self.assertNotIn(during_the_outage, (self.work / "daemons.out").read_text())
        self.assertNotIn(before_the_cable, (self.work / "daemons.out").read_text())
        log = (self.work / "air/air.log").read_text()
        self.assertNotIn(FRAME_OF_C, log)

        # The bridge ends once more: the cable names the reason again, though it is the same as last time.
        self.end(self.started[-1])
        self.seen("cable.out", " b DOWN", 30, count=2)
        self.seen("cable.out", " b NOT UP why=remote-closed", 10, count=2)


if __name__ == "__main__":
    unittest.main()
