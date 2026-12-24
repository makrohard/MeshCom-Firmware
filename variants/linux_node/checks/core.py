"""Proofs of the core on the built node: every node needs its own folder, a folder takes one node,
console lines with a time reach the firmware, and the node restarts before its 32-bit clock is full."""
import subprocess
import unittest

import softnode

READY = "[BOOT];ready"  # the firmware's line when setup() is through


class Folder(softnode.Case):
    def test_a_node_without_a_folder_is_refused(self):
        refused = subprocess.run([softnode.NODE], stdin=subprocess.DEVNULL, capture_output=True, timeout=20)
        self.assertEqual(refused.returncode, 64)
        self.assertIn(b"--dir is missing", refused.stderr)

    def test_an_option_no_part_reads_ends_the_start_with_its_name(self):
        misspelt = self.start("misspelt", "--net_off=1", "--sead=5")
        self.assertEqual(misspelt.wait(timeout=20), 64)
        self.assertIn("node: unknown option: sead (", (self.work / "misspelt.err").read_text())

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

    def test_a_timed_line_that_restarts_the_node_is_read_once(self):
        said = self.said("timed", "@1000 --reboot\n@3000 --info\n@4000 --deepsleep\n")
        self.assertEqual(said.count(READY), 2, "the node starts once, and once more by the timed --reboot")
        self.assertEqual(said.count("Call: <"), 1)

    def test_a_line_held_when_the_firmware_restarts_later_is_read_by_the_new_start(self):
        # The firmware restarts 15 s after --setcall; the console has collected the next line long before.
        # --pos shows the node's time: the new start reads the line when its own clock shows 20 s.
        said = self.said("later", "--setcall XX0AA-1\n@20000 --pos\n@21000 --deepsleep\n")
        self.assertEqual(said.count(READY), 2, "the node starts once, and once more after --setcall")
        self.assertEqual(said.count("DATE: 2000.01.01 "), 1, "the held --pos line is read once")
        self.assertIn("DATE: 2000.01.01 00:00:20", said, "and at its time")


class RestartBeforeTheWrap(softnode.Case):
    """One hour before millis() would start again at 0 the node restarts itself (core/src/main.cpp).
    --clock_start_ms puts a node close to that time; the firmware's ready line shows its millis()."""
    RESTART_MS = 2**32 - 3600 * 1000
    RESTARTS = "node: restart before the 32-bit clock wrap"

    def ready_ms(self, name, count):
        line = self.wait_line(f"{name}.out", READY, 60, count)
        self.assertIsNotNone(line, f"{name}: no ready line number {count}")
        return int(line.split(";")[3])

    def test_a_node_ten_seconds_before_that_time_restarts_once_and_its_clock_starts_at_0(self):
        start = self.RESTART_MS - 10000
        # The start value comes from an argument or from node.conf; the restarted node gets neither.
        (self.work / "conf").mkdir()
        (self.work / "conf/node.conf").write_text(f"clock_start_ms={start}\n")
        nodes = {"argument": self.start("argument", "--net_off=1", f"--clock_start_ms={start}"),
                 "conf": self.start("conf", "--net_off=1")}
        for name, node in nodes.items():
            with self.subTest(name):
                ready = self.ready_ms(name, 1)
                if ready >= start:  # the usual order; on a slow PC the restart comes before the node is ready
                    ready = self.ready_ms(name, 2)
                self.assertLess(ready, 60000, "after the restart the node's time starts at 0, not at the start value")
                self.assertEqual((self.work / f"{name}.err").read_text().count(self.RESTARTS), 1)
                node.stdin.write(b"--info\n")
                node.stdin.flush()
                self.assertIsNotNone(self.wait_line(f"{name}.out", "Call: <", 20), "the restarted node answers")

    def test_a_node_an_hour_earlier_does_not_restart(self):
        start = self.RESTART_MS - 3600 * 1000 - 10000
        self.start("node", "--net_off=1", f"--clock_start_ms={start}")
        self.assertGreaterEqual(self.ready_ms("node", 1), start)
        self.assertIsNone(self.wait_line("node.err", self.RESTARTS, 15))
        self.assertIsNone(self.wait_line("node.out", READY, 0, count=2))


if __name__ == "__main__":
    unittest.main()
