"""Proofs of the core on the built node: every node needs its own folder, and a folder takes one node."""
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


if __name__ == "__main__":
    unittest.main()
