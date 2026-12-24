"""Proofs of the core on the built node: every node needs its own folder, a folder takes one node, and
console lines with a time reach the firmware."""
import subprocess
import unittest

import softnode

READY = "[BOOT];ready"  # the firmware's line when setup() is through


class Folder(softnode.Case):
    def test_a_node_without_a_folder_is_refused(self):
        refused = subprocess.run([softnode.NODE], stdin=subprocess.DEVNULL, capture_output=True, timeout=20)
        self.assertEqual(refused.returncode, 64)
        self.assertIn(b"--dir is missing", refused.stderr)

    def test_a_folder_takes_one_node(self):
        first = self.start("first", "--net_off=1", folder="node")
        self.assertTrue(self.wait_line("first.out", READY, 30))
        second = self.start("second", "--net_off=1", folder="node")
        self.assertEqual(second.wait(timeout=20), 73)
        self.assertIsNone(first.poll(), "the first node must not notice the second")
        # Control: the refusal came from the running node, not from the folder: once it has ended,
        # the same folder takes a node again.
        first.kill()
        first.wait()
        third = self.start("third", "--net_off=1", folder="node")
        self.assertTrue(self.wait_line("third.out", READY, 30))
        self.assertIsNone(third.poll())


class ConsoleFromAFile(softnode.Case):
    """Nodes on the simulated clock whose standard input is a file; --deepsleep, the firmware's own
    command, ends such a node with 0."""

    def said(self, name, lines, zone=None):
        """The console output of a node that got `lines` and ended by itself."""
        (self.work / f"{name}.in").write_text(lines)
        with open(self.work / f"{name}.in") as file:
            node = self.start(name, "--clock=sim", "--net_off=1", stdin=file, zone=zone)
            self.assertEqual(node.wait(timeout=120), 0, f"{name}: the node did not end by its --deepsleep line")
        return (self.work / f"{name}.out").read_text(errors="replace")

    def test_the_firmware_answers_a_timed_line_and_the_same_file_gives_the_same_run(self):
        lines = "@3000 --info\n@4000 --deepsleep\n"
        first = self.said("first", lines)
        self.assertIn("Call: <", first, "no answer to --info")
        # Each node starts in a new folder: the first start in a folder writes the settings and says so.
        self.assertEqual(first, self.said("second", lines))

    def test_the_nodes_times_do_not_follow_the_time_zone_of_the_pc(self):
        lines = "--pos\n--deepsleep\n"  # --pos shows the node's date and time
        here = self.said("utc", lines, zone="UTC")
        self.assertIn("DATE: 2000.01.01 00:00:0", here, "the node's own start date, as on a board without GPS")
        self.assertEqual(here, self.said("far", lines, zone="Pacific/Kiritimati"))

    def test_a_restarted_node_reads_on_behind_the_line_that_restarted_it(self):
        said = self.said("node", "--reboot\n@3000 --info\n@4000 --deepsleep\n")
        self.assertEqual(said.count(READY), 2, "the node starts once, and once more by --reboot")
        self.assertEqual(said.count("Call: <"), 1)
        self.assertGreater(said.index("Call: <"), said.rindex(READY), "the answer comes from the second start")


if __name__ == "__main__":
    unittest.main()
