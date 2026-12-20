"""Run against a clean upstream PAL checkout or the revision in PAL_REF."""
from pathlib import Path
import os
import shutil
import subprocess as sp
import tempfile
import unittest

REPO = Path(__file__).resolve().parents[1]
PROJECT = "hardware/qcom-caf/sm8750/audio/pal"
PATCHES = REPO / "patches" / PROJECT.replace("/", "_")


def git(cwd, *args):
    return sp.check_output(["git", *args], cwd=cwd)


class SeriesTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.top = Path(temp.name)
        (self.top / ".repo").mkdir()
        self.repo = self.top / PROJECT
        self.repo.mkdir(parents=True)
        self.series = self.top / "patches" / PATCHES.name
        self.series.mkdir(parents=True)
        self.record = self.repo / ".git" / "piano-patches-patches"

    def apply(self, success=True):
        result = sp.run(["bash", REPO / "patches/apply-patches.sh", "piano-patches",
                         self.series.parent], cwd=self.top, capture_output=True, text=True)
        self.assertEqual(result.returncode == 0, success, result.stderr)

    def test_missing_pal_does_not_advance_state(self):
        state = self.top / ".repo/piano-patches-projects"
        state.write_text("frameworks/base\n")
        for parent_repo in (False, True):
            if parent_repo:
                git(self.top, "init", "-q")
            self.apply(False)
            self.assertEqual(state.read_text(), "frameworks/base\n")

    def test_upgrade_conflict_and_removal(self):
        git(self.repo, "init", "-q")
        source = self.repo / "file"
        source.write_text("old\n")
        git(self.repo, "add", "file")
        git(self.repo, "-c", "user.name=test", "-c", "user.email=test@example.invalid",
            "commit", "-qm", "base")
        def patch(name, old, new):
            (self.series / name).write_text(
                f"--- a/file\n+++ b/file\n@@ -1 +1 @@\n-{old}\n+{new}\n")
        patch("1.patch", "old", "first")
        self.apply()
        patch("2.patch", "first", "second")
        self.apply()
        self.assertEqual(source.read_text(), "second\n")
        patch("3.patch", "unexpected", "third")
        self.apply(False)
        self.assertEqual(source.read_text(), "second\n")
        self.assertEqual(len(list(self.record.glob("*.patch"))), 2)
        shutil.rmtree(self.series)
        self.apply()
        self.assertEqual(source.read_text(), "old\n")

    @unittest.skipUnless(os.environ.get("PAL_SRC"), "set PAL_SRC to test the real series")
    def test_real_pal_prefixes(self):
        git(self.top, "clone", "-q", "--no-checkout", os.environ["PAL_SRC"], PROJECT)
        git(self.repo, "checkout", "-q", "--detach", os.getenv("PAL_REF", "HEAD"))
        patches = sorted(PATCHES.glob("*.patch"))
        for p in patches:
            shutil.copy(p, self.series)
        for count in (0, 3, 7, 12, len(patches)):
            with self.subTest(prefix=count):
                git(self.repo, "reset", "--hard", "HEAD")
                git(self.repo, "clean", "-fdq")
                shutil.rmtree(self.record, ignore_errors=True)
                for p in patches[:count]:
                    git(self.repo, "apply", str(p))
                (self.repo / "local.txt").write_text("preserve me\n")
                git(self.repo, "add", "local.txt")
                staged = git(self.repo, "write-tree")
                self.apply()
                self.apply()
                self.assertEqual(staged, git(self.repo, "write-tree"))
                self.assertEqual((self.repo / "local.txt").read_text(), "preserve me\n")
                git(self.repo, "add", "-A")
                tree = git(self.repo, "write-tree")
                if count == 0:
                    expected = tree
                self.assertEqual(tree, expected)


if __name__ == "__main__":
    unittest.main()
