import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("setup_deps", ROOT / "scripts" / "setup-deps.py")
setup_deps = importlib.util.module_from_spec(spec)
spec.loader.exec_module(setup_deps)


def git(directory, *args):
    return subprocess.run(["git", "-C", str(directory), *args], check=True, capture_output=True, text=True).stdout


class PatchStackTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.repo = self.root / "iPlug2"
        self.repo.mkdir()
        setup_deps.CACHE = self.root / "cache"
        setup_deps.CACHE.mkdir()
        git(self.repo, "init", "-q")
        git(self.repo, "config", "user.email", "test@example.com")
        git(self.repo, "config", "user.name", "Test")
        # Fixtures own their newline policy, independent of personal Git settings.
        git(self.repo, "config", "core.autocrlf", "false")
        git(self.repo, "config", "core.attributesfile", "")
        source = self.repo / "source.txt"
        source.write_bytes(b"one\ntwo\nthree\n")
        git(self.repo, "add", ".")
        git(self.repo, "commit", "-q", "-m", "pin")
        # The second patch rewrites the line the first one changed, as stacked patches do.
        self.patches = []
        for index, text in enumerate(["one\nTWO\nthree\n", "one\nTWO!\nthree\n"]):
            source.write_bytes(text.encode("utf-8"))
            patch = self.root / ("%03d.patch" % index)
            patch.write_bytes(git(self.repo, "diff").encode("utf-8"))
            git(self.repo, "add", ".")
            self.patches.append(patch)
        git(self.repo, "reset", "-q", "--hard")

    def tearDown(self):
        self.temp.cleanup()

    def apply_all(self):
        for patch in self.patches:
            git(self.repo, "apply", str(patch))

    def test_applied_overlapping_stack_is_recognized(self):
        self.apply_all()
        # A per-patch reverse check cannot see the first patch under the second.
        first = subprocess.run(["git", "-C", str(self.repo), "apply", "--reverse", "--check", str(self.patches[0])],
                               capture_output=True)
        self.assertNotEqual(first.returncode, 0)
        self.assertTrue(setup_deps.matches_patched_tree(self.repo, self.patches))

    def test_clean_and_partial_trees_need_patching(self):
        self.assertFalse(setup_deps.matches_patched_tree(self.repo, self.patches))
        git(self.repo, "apply", str(self.patches[0]))
        self.assertFalse(setup_deps.matches_patched_tree(self.repo, self.patches))

    def test_crlf_overlapping_stack_is_recognized(self):
        # Reproduce Git for Windows checkout and Python's native text writes,
        # including CRLF patch context applied against canonical LF index blobs.
        git(self.repo, "config", "core.autocrlf", "true")
        (self.repo / "source.txt").write_bytes(b"one\r\ntwo\r\nthree\r\n")
        for patch in self.patches:
            patch.write_bytes(patch.read_bytes().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n"))
        self.apply_all()
        self.assertTrue(setup_deps.matches_patched_tree(self.repo, self.patches))
        (self.repo / "source.txt").write_bytes(b"one\r\nlocal edit\r\nthree\r\n")
        self.assertFalse(setup_deps.matches_patched_tree(self.repo, self.patches))

    def test_added_files_must_exist(self):
        (self.repo / "added.txt").write_bytes(b"new\n")
        git(self.repo, "add", "-N", "added.txt")
        patch = self.root / "added.patch"
        patch.write_bytes(git(self.repo, "diff").encode("utf-8"))
        git(self.repo, "rm", "-q", "--cached", "added.txt")
        self.assertTrue(setup_deps.matches_patched_tree(self.repo, [patch]))
        (self.repo / "added.txt").unlink()
        self.assertFalse(setup_deps.matches_patched_tree(self.repo, [patch]))

    def install_stack(self, patches):
        patch_dir = self.root / "patches"
        patch_dir.mkdir(exist_ok=True)
        for i, patch in enumerate(patches):
            (patch_dir / f"iplug2-{i:03d}.patch").write_bytes(patch.read_bytes())
        with mock.patch.object(setup_deps, "ROOT", self.root):
            setup_deps.apply_dependency_patches()

    def test_insert_patch_into_an_applied_stack(self):
        self.apply_all()
        # A patch can sort between two already applied, overlapping patches.
        new_file = self.repo / "new file.txt"
        new_file.write_text("new\n", encoding="utf-8")
        git(self.repo, "add", "-N", new_file.name)
        middle = self.root / "middle.patch"
        middle.write_bytes(git(self.repo, "diff", "--", new_file.name).encode("utf-8"))
        git(self.repo, "reset", "--", new_file.name)
        new_file.unlink()
        patches = [self.patches[0], middle, self.patches[1]]
        self.install_stack(patches)
        self.install_stack(patches)
        self.assertTrue(setup_deps.matches_patched_tree(self.repo, patches))
        self.assertEqual(new_file.read_text(encoding="utf-8"), "new\n")
        self.assertEqual(git(self.repo, "diff", "--cached"), "")

    def test_upgrade_preserves_unrelated_local_edits(self):
        git(self.repo, "apply", str(self.patches[0]))
        source = self.repo / "source.txt"
        before = source.read_bytes() + b"local edit\n"
        source.write_bytes(before)
        with self.assertRaisesRegex(SystemExit, "local changes"):
            self.install_stack(self.patches)
        self.assertEqual(source.read_bytes(), before)
        self.assertEqual(git(self.repo, "diff", "--cached"), "")

    def test_upgrade_from_a_crlf_checkout(self):
        git(self.repo, "config", "core.autocrlf", "true")
        git(self.repo, "apply", str(self.patches[0]))
        source = self.repo / "source.txt"
        source.write_bytes(b"one\r\nTWO\r\nthree\r\n")
        self.install_stack(self.patches)
        self.assertEqual(source.read_bytes(), b"one\r\nTWO!\r\nthree\r\n")

    def test_fresh_checkout_gets_full_stack(self):
        self.install_stack(self.patches)
        self.assertTrue(setup_deps.matches_patched_tree(self.repo, self.patches))

    def test_iplug2_linux_patch_applies_cleanly(self):
        iplug2_dir = ROOT / "iPlug2"
        if not (iplug2_dir / ".git").exists():
            self.skipTest("iPlug2 submodule not checked out")
        all_patches = sorted((ROOT / "patches").glob("iplug2-*.patch"))
        linux_patch = ROOT / "patches" / "iplug2-linux-support.patch"
        self.assertIn(linux_patch, all_patches)
        if sys.platform.startswith("linux"):
            self.assertTrue(setup_deps.matches_patched_tree(iplug2_dir, all_patches))
        else:
            non_linux = [p for p in all_patches if not p.name.startswith("iplug2-linux-")]
            self.assertTrue(setup_deps.matches_patched_tree(iplug2_dir, non_linux))
            check = subprocess.run(
                ["git", "-C", str(iplug2_dir), "apply", "--check", str(linux_patch)],
                capture_output=True,
                text=True,
            )
            self.assertEqual(check.returncode, 0, check.stderr)


if __name__ == "__main__":
    unittest.main()
