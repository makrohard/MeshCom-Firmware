"""Proofs of a cable's end in a mesh file (meshes/cable2.mesh): the simulated clock refuses it."""
import subprocess
import unittest
from pathlib import Path

import softnode

MESH = Path(__file__).resolve().parents[1] / "meshes/cable2.mesh"


class Cable(softnode.Case):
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


if __name__ == "__main__":
    unittest.main()
