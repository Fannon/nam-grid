#!/usr/bin/env python3
"""Fetch pinned SDK headers/sources; preserve iPlug2's tracked placeholder files."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SDK_ROOT = ROOT / "iPlug2" / "Dependencies" / "IPlug"
CACHE = ROOT / "build" / "deps"
PINS = [
    ("CLAP_SDK", "https://github.com/free-audio/clap.git", "a47f6badb49d948fd009998f28309cdab78979c9"),
    ("CLAP_HELPERS", "https://github.com/free-audio/clap-helpers.git", "29389e43489b1af44b654ef5a7b4ee0af4bbc13b"),
    ("VST3_SDK", "https://github.com/steinbergmedia/vst3sdk.git", "3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96"),
]


def git(*args):
    subprocess.run(["git", *map(str, args)], check=True)


def dependency_git(directory, *args, index=None, **options):
    env = dict(os.environ)
    if index is not None:
        env["GIT_INDEX_FILE"] = str(index)
    return subprocess.run(["git", "-c", "core.fsmonitor=false", "-C", str(directory), *args],
                          env=env, **options)


def build_patch_index(directory, index, patches):
    dependency_git(directory, "read-tree", "HEAD", index=index, check=True)
    for patch in patches:
        # Git's index stores LF even when Windows checks out CRLF.
        dependency_git(directory, "apply", "--cached", "-", index=index, input=patch, check=True)


def patch_text(patches):
    return [patch.read_bytes().replace(b"\r\n", b"\n") for patch in patches]


def work_tree_matches(directory, index):
    return dependency_git(directory, "diff", "--quiet", "--ignore-submodules=dirty", index=index).returncode == 0


def matches_patched_tree(directory, patches):
    """Whether the work tree equals HEAD with the whole patch stack applied."""
    with tempfile.TemporaryDirectory(dir=CACHE) as scratch:
        index = Path(scratch) / "expected"
        try:
            build_patch_index(directory, index, patch_text(patches))
        except subprocess.CalledProcessError:
            return False
        return work_tree_matches(directory, index)


def update_patch_stack(directory, patches):
    patches = patch_text(patches)
    with tempfile.TemporaryDirectory(dir=CACHE) as scratch:
        index = Path(scratch) / "patches"
        build_patch_index(directory, index, patches)
        if work_tree_matches(directory, index):
            return

        def result(*args):
            return dependency_git(directory, *args, index=index, capture_output=True, check=True).stdout

        full = result("write-tree").decode().strip()
        paths = result("diff", "--no-renames", "--name-only", "-z", "HEAD", full).split(b"\0")
        # Snapshot only the files managed by the patch stack, including additions.
        # Comparing the rest of the tracked work tree detects edits outside it.
        result("read-tree", "HEAD")
        paths = [os.fsdecode(path) for path in paths if path]
        for path in paths:
            if os.path.lexists(directory / path):
                result("--literal-pathspecs", "add", "-f", "--", path)
            else:
                result("--literal-pathspecs", "update-index", "--force-remove", "--", path)
        if not work_tree_matches(directory, index) or dependency_git(
            directory, "diff", "--cached", "--quiet", "--ignore-submodules=dirty"
        ).returncode != 0:
            raise SystemExit(f"{directory.name} has local changes outside the known patch stack.")
        applied = result("write-tree").decode().strip()
        # Later patches can overlap earlier ones. Peel off known patches in reverse
        # order in the scratch index, leaving the working tree and real index alone.
        for patch in reversed(patches):
            dependency_git(directory, "apply", "--cached", "--reverse", "-", index=index,
                           input=patch, capture_output=True)
        if result("write-tree").strip() != result("rev-parse", "HEAD^{tree}").strip():
            raise SystemExit(f"{directory.name} has local changes outside the known patch stack.")

        update = result("diff", "--no-renames", "--binary", "--full-index", applied, full)
        dependency_git(directory, "apply", "--check", "-", input=update, check=True)
        dependency_git(directory, "apply", "-", input=update, check=True)


def apply_dependency_patches():
    CACHE.mkdir(parents=True, exist_ok=True)
    for dependency, pattern in (("NeuralAmpModelerCore", "nam-core-*.patch"),
                                ("nam-a2-engine", "nam-a2-engine-*.patch"),
                                ("AudioDSPTools", "audio-dsp-*.patch"),
                                ("iPlug2", "iplug2-*.patch"),
                                ("mpc-plugin-sdk", "mpc-sdk-*.patch")):
        directory = ROOT / dependency
        if dependency == "mpc-plugin-sdk" and not (directory / ".git").exists():
            continue  # Desktop-only checkouts can omit the MPC SDK.
        # Platform ports leave the Windows and macOS sources unchanged.
        patches = [patch for patch in sorted((ROOT / "patches").glob(pattern))
                   if not patch.name.startswith("iplug2-linux-") or sys.platform.startswith("linux")]
        if patches:
            update_patch_stack(directory, patches)


def main():
    if not (ROOT / "iPlug2" / "iPlug2.cmake").is_file():
        raise SystemExit("Initialize the pinned git submodules first (see docs/build.md).")
    apply_dependency_patches()
    CACHE.mkdir(parents=True, exist_ok=True)
    for name, url, revision in PINS:
        source = CACHE / name
        if not source.exists():
            git("clone", "--no-checkout", "--filter=blob:none", url, source)
        git("-C", source, "fetch", "--depth", "1", "origin", revision)
        git("-C", source, "checkout", "--detach", revision)
        if name == "VST3_SDK":
            git("-C", source, "submodule", "update", "--init", "base", "pluginterfaces", "public.sdk", "cmake")
        destination = SDK_ROOT / name
        destination.mkdir(exist_ok=True)
        for item in source.iterdir():
            if item.name in (".git", ".gitmodules", "README.md", "readme.txt"):
                continue
            if item.is_dir():
                shutil.copytree(item, destination / item.name, dirs_exist_ok=True,
                                ignore=shutil.ignore_patterns(".git"))
            else:
                shutil.copy2(item, destination / item.name)
        print(f"Prepared {name} @ {revision}")


if __name__ == "__main__":
    main()
