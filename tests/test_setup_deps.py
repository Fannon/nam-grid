import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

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
        self.repo = self.root / "dependency"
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


class AsioSdkTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        setup_deps.CACHE = self.root / "cache"
        setup_deps.CACHE.mkdir()
        archive = self.root / "ASIO-SDK.zip"
        import zipfile, hashlib
        with zipfile.ZipFile(archive, "w") as contents:
            contents.writestr("ASIOSDK/common/asio.h", "// asio")
        self.url = archive.as_uri()
        self.sha256 = hashlib.sha256(archive.read_bytes()).hexdigest()

    def tearDown(self):
        self.temp.cleanup()

    def test_verified_archive_is_unpacked_and_reused(self):
        destination = setup_deps.prepare_asio_sdk(self.url, self.sha256)
        self.assertTrue((destination / "ASIOSDK" / "common" / "asio.h").is_file())
        # A second run trusts the stamp and does not download again.
        self.assertEqual(setup_deps.prepare_asio_sdk("file:///missing.zip", self.sha256), destination)

    def test_mismatched_archive_is_rejected(self):
        with self.assertRaises(SystemExit):
            setup_deps.prepare_asio_sdk(self.url, "0" * 64)
        self.assertFalse((setup_deps.CACHE / "ASIO_SDK").exists())


if __name__ == "__main__":
    unittest.main()
