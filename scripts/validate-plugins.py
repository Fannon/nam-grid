#!/usr/bin/env python3
"""Run CLAP and VST3 host validators with an isolated NAM_GRID_HOME.

Enforces the documented release-checklist rule for clap-validator: the three
state-reproducibility-* checks may report only transient Noise Learn parameters
reloading as off (0.0000) vs on (1.0000). Any other failure or parameter mismatch
exits non-zero.
"""
import argparse
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tarfile
from tempfile import TemporaryDirectory
import zipfile


ALLOWED_CLAP_DEVIATION_TESTS = frozenset({
    "state-reproducibility-basic",
    "state-reproducibility-binary",
    "state-reproducibility-buffered",
})
STATE_MISMATCH_HEADER = (
    "After reloading the state, these parameter values do not match the previously saved values:"
)
NOISE_LEARN_DIFF_RE = re.compile(
    r"^\s*-\s+(?:Pre|A|B|Post)\s+[1-4]\s+Noise Learn\s+\(\d+\)\s+-\s+off\s+\(0\.0+\)\s+vs\s+on\s+\(1\.0+\)\s*$"
)
VST3_RESULT_RE = re.compile(r"Result:\s+(\d+)\s+tests passed,\s+(\d+)\s+tests failed")


def extract_clap_validator(archive: Path, dest: Path) -> Path:
    """Extract clap-validator from a GitHub release zip (direct or nested tar.gz)."""
    dest.mkdir(parents=True, exist_ok=True)
    binary_names = {"clap-validator", "clap-validator.exe"}

    def _safe_extract_tar(tar: tarfile.TarFile, target: Path) -> Path:
        for member in tar.getmembers():
            name = Path(member.name).name
            if member.isfile() and name in binary_names:
                out = target / name
                with tar.extractfile(member) as src:
                    out.write_bytes(src.read())
                if name == "clap-validator":
                    out.chmod(out.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
                return out
        raise FileNotFoundError(f"No clap-validator executable inside nested tarball in {archive}")

    with zipfile.ZipFile(archive) as zf:
        for info in zf.infolist():
            name = Path(info.filename).name
            if not info.is_dir() and name in binary_names:
                out = dest / name
                out.write_bytes(zf.read(info))
                if name == "clap-validator":
                    out.chmod(out.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
                return out
        for info in zf.infolist():
            if not info.is_dir() and info.filename.endswith(".tar.gz"):
                with TemporaryDirectory(prefix="clap-validator-tar-") as tmp:
                    tar_path = Path(tmp) / Path(info.filename).name
                    tar_path.write_bytes(zf.read(info))
                    with tarfile.open(tar_path, "r:gz") as tar:
                        return _safe_extract_tar(tar, dest)

    raise FileNotFoundError(f"No clap-validator binary or .tar.gz found in {archive}")


def _extract_test_name(entry: dict) -> str:
    test = entry.get("test", {})
    if isinstance(test, dict):
        for section in test.values():
            if isinstance(section, dict) and isinstance(section.get("test"), str):
                return section["test"]
    return "<unknown>"


def is_allowed_noise_learn_deviation(test_name: str, details) -> bool:
    """Return True iff details reports only transient Noise Learn off-vs-on differences."""
    if test_name not in ALLOWED_CLAP_DEVIATION_TESTS or not isinstance(details, str):
        return False
    lines = [line.strip() for line in details.splitlines() if line.strip()]
    if len(lines) < 2 or lines[0] != STATE_MISMATCH_HEADER:
        return False
    return all(NOISE_LEARN_DIFF_RE.match(line) is not None for line in lines[1:])


def evaluate_clap_report(report: dict) -> tuple[int, int, int, list[str]]:
    """Evaluate a clap-validator --json report.

    Returns (passed, skipped, accepted_deviations, unexpected_failures).
    """
    results = report.get("results")
    if not isinstance(results, list) or not results:
        return 0, 0, 0, ["clap-validator produced no test results"]

    passed = skipped = deviations = 0
    failures: list[str] = []
    for entry in results:
        name = _extract_test_name(entry)
        status = entry.get("status") or {}
        code = status.get("code")
        details = status.get("details")
        if code == "success":
            passed += 1
        elif code == "skipped":
            skipped += 1
        elif code == "failed" and is_allowed_noise_learn_deviation(name, details):
            deviations += 1
        else:
            failures.append(f"{name} ({code}): {details or 'no details'}")
    if passed == 0:
        failures.append("clap-validator reported 0 passed tests")
    return passed, skipped, deviations, failures


def run_clap_validator(validator: Path, plugin: Path) -> None:
    with TemporaryDirectory(prefix="nam-clap-validate-") as home:
        env = dict(os.environ, NAM_GRID_HOME=home)
        proc = subprocess.run(
            # The denormal test times two runs end to end. Keep other validator
            # workers from competing with either timed window.
            [str(validator), "validate", "--json", "--jobs", "1", str(plugin)],
            env=env,
            capture_output=True,
            text=True,
            check=False,
        )
    try:
        report = json.loads(proc.stdout)
    except json.JSONDecodeError as exc:
        raise RuntimeError(
            f"clap-validator did not emit valid JSON (exit {proc.returncode}): {exc}\n"
            f"stdout:\n{proc.stdout}\nstderr:\n{proc.stderr}"
        ) from exc

    passed, skipped, deviations, failures = evaluate_clap_report(report)
    print(
        f"CLAP validator: {passed} passed, {skipped} skipped, "
        f"{deviations} expected Noise Learn state-reproducibility deviations"
    )
    if failures:
        detail = "\n".join(f"  - {item}" for item in failures)
        raise RuntimeError(f"CLAP validation failed:\n{detail}")


def resolve_vst3_validator(path: Path) -> Path:
    if path.is_file():
        return path
    candidates = [
        path / "bin" / "Release" / "validator.exe",
        path / "bin" / "Release" / "validator",
        path / "bin" / "validator.exe",
        path / "bin" / "validator",
    ]
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise FileNotFoundError(f"Could not find VST3 validator binary at {path}")


def evaluate_vst3_output(returncode: int, stdout: str, stderr: str) -> tuple[int, int]:
    matches = VST3_RESULT_RE.findall(stdout)
    if returncode != 0 or not matches:
        raise RuntimeError(
            f"VST3 validator failed (exit {returncode}).\nstdout:\n{stdout}\nstderr:\n{stderr}"
        )
    passed, failed = map(int, matches[-1])
    if passed <= 0 or failed != 0:
        raise RuntimeError(
            f"VST3 validator reported {passed} passed, {failed} failed.\nstdout:\n{stdout}\nstderr:\n{stderr}"
        )
    return passed, failed


def run_vst3_validator(validator_or_dir: Path, plugin: Path) -> None:
    validator = resolve_vst3_validator(validator_or_dir)
    with TemporaryDirectory(prefix="nam-vst3-validate-") as home:
        env = dict(os.environ, NAM_GRID_HOME=home)
        proc = subprocess.run(
            [str(validator), str(plugin)],
            env=env,
            capture_output=True,
            text=True,
            check=False,
        )
    passed, failed = evaluate_vst3_output(proc.returncode, proc.stdout, proc.stderr)
    print(f"VST3 validator: {passed} passed, {failed} failed")


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--extract-clap-validator", type=Path, help="Archive to extract clap-validator from")
    parser.add_argument("--dest", type=Path, help="Destination directory for --extract-clap-validator")
    parser.add_argument("--clap", type=Path, help="Path to nam-grid.clap")
    parser.add_argument("--clap-validator", type=Path, help="Path to clap-validator executable")
    parser.add_argument("--vst3", type=Path, help="Path to nam-grid.vst3")
    parser.add_argument("--vst3-validator", type=Path, help="Path to VST3 validator binary or build directory")
    args = parser.parse_args(argv)

    if args.extract_clap_validator:
        if not args.dest:
            parser.error("--extract-clap-validator requires --dest")
        binary = extract_clap_validator(args.extract_clap_validator, args.dest)
        print(binary)
        return 0

    if not args.clap and not args.vst3:
        parser.error("Specify --clap, --vst3, or --extract-clap-validator")

    if args.clap:
        if not args.clap_validator:
            parser.error("--clap requires --clap-validator")
        run_clap_validator(args.clap_validator, args.clap)

    if args.vst3:
        if not args.vst3_validator:
            parser.error("--vst3 requires --vst3-validator")
        run_vst3_validator(args.vst3_validator, args.vst3)

    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"error: {exc}", file=sys.stderr)
        raise SystemExit(1)
