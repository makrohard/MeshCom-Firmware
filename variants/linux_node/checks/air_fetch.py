"""Proofs of tools/fetch_pin.py, on a small git repository made in the test's folder: no network."""
import subprocess
import sys
import unittest
from pathlib import Path

import softnode

FETCH = Path(__file__).resolve().parents[1] / "tools/fetch_pin.py"


class Fetch(softnode.Case):
    def setUp(self):
        """self.source = a repository with two commits of a.txt ("one", then "two"): self.first, self.tip."""
        super().setUp()
        self.source = self.work / "source"
        self.source.mkdir()
        git = ["git", "-C", self.source, "-c", "user.name=check", "-c", "user.email=check@example.invalid"]
        subprocess.run([*git, "init", "-q"], check=True)
        for text in ("one", "two"):
            (self.source / "a.txt").write_text(text, encoding="utf-8")
            subprocess.run([*git, "add", "a.txt"], check=True)
            subprocess.run([*git, "commit", "-q", "-m", text], check=True)
        ids = subprocess.run([*git, "rev-parse", "HEAD~1", "HEAD"], check=True, capture_output=True, text=True)
        self.first, self.tip = ids.stdout.split()

    def fetch(self, address, commit, folder="got"):
        """One call of the helper. Returns (exit code, what it printed)."""
        done = subprocess.run([sys.executable, FETCH, address, commit, self.work / folder],
                              capture_output=True, text=True, timeout=60, check=False)
        return done.returncode, done.stdout + done.stderr

    def test_the_files_of_the_commit_arrive_and_the_second_call_needs_no_source(self):
        self.assertEqual(self.fetch(self.source, self.tip), (0, ""))
        self.assertEqual((self.work / "got/a.txt").read_text(encoding="utf-8"), "two")
        self.source.rename(self.work / "gone")
        self.assertEqual(self.fetch(self.source, self.tip), (0, ""))
        # Control: without what the first call left, the same call needs the source and says so.
        code, said = self.fetch(self.source, self.tip, folder="other")
        self.assertEqual(code, 1, said)

    def test_a_folder_that_holds_another_commit_gets_the_asked_one(self):
        for commit, text in ((self.first, "one"), (self.tip, "two"), (self.first, "one")):
            self.assertEqual(self.fetch(self.source, commit), (0, ""))
            self.assertEqual((self.work / "got/a.txt").read_text(encoding="utf-8"), text)

    def test_a_failure_is_one_line_with_address_and_reason_and_leaves_nothing_that_looks_done(self):
        wrong = (  # address, commit, words of the reason
            (self.source, "0" * 40, f"from {self.source}: fatal: "),
            (self.work / "none", self.tip, f"from {self.work / 'none'}: fatal: "),
            (self.source, "master", "'master' is not a full commit id"),
        )
        for number, (address, commit, words) in enumerate(wrong):
            with self.subTest(words):
                folder = f"got{number}"
                code, said = self.fetch(address, commit, folder)
                self.assertEqual(code, 1, said)
                self.assertTrue(said.startswith("setup failed: ") and said.count("\n") == 1, said)
                self.assertIn(words, said)
                self.assertEqual(self.fetch(self.source, self.tip, folder), (0, ""), "the good call after it")
                self.assertEqual((self.work / folder / "a.txt").read_text(encoding="utf-8"), "two")


if __name__ == "__main__":
    unittest.main()
