import importlib.util
import io
import os
from pathlib import Path
import stat
import tarfile
from tempfile import TemporaryDirectory
import unittest
import zipfile


SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "validate-plugins.py"
SPEC = importlib.util.spec_from_file_location("validate_plugins", SCRIPT)
validate_plugins = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(validate_plugins)


def _instance_result(name, code, details=None):
    return {
        "test": {"plugin-instance": {"test": name, "path": "nam-grid.clap", "plugin_id": "io.github.fannon.nam-grid"}},
        "status": {"code": code, "details": details},
    }


class ClapReportEvaluationTests(unittest.TestCase):
    def test_accepts_only_transient_noise_learn_deviations(self):
        details = (
            "After reloading the state, these parameter values do not match the previously saved values: \n"
            " - Pre 2 Noise Learn (2372) - off (0.0000) vs on (1.0000)\n"
            " - A 1 Noise Learn (2375) - off (0.0000) vs on (1.0000)\n"
            " - B 4 Noise Learn (2382) - off (0.0000) vs on (1.0000)\n"
            " - Post 2 Noise Learn (2384) - off (0.0000) vs on (1.0000)"
        )
        report = {
            "results": [
                _instance_result("param-conversions", "success"),
                _instance_result("preset-discovery-crawl", "skipped", "not implemented"),
                _instance_result("state-reproducibility-basic", "failed", details),
                _instance_result("state-reproducibility-binary", "failed", details),
                _instance_result("state-reproducibility-buffered", "failed", details),
            ]
        }
        passed, skipped, deviations, failures = validate_plugins.evaluate_clap_report(report)
        self.assertEqual((passed, skipped, deviations), (1, 1, 3))
        self.assertEqual(failures, [])

    def test_rejects_non_noise_learn_parameter_in_state_reproducibility(self):
        details = (
            "After reloading the state, these parameter values do not match the previously saved values: \n"
            " - Pre 2 Noise Learn (2372) - off (0.0000) vs on (1.0000)\n"
            " - A 1 Mix (120) - 0.0000 vs 1.0000"
        )
        report = {
            "results": [
                _instance_result("param-conversions", "success"),
                _instance_result("state-reproducibility-basic", "failed", details),
            ]
        }
        _, _, deviations, failures = validate_plugins.evaluate_clap_report(report)
        self.assertEqual(deviations, 0)
        self.assertEqual(len(failures), 1)
        self.assertIn("state-reproducibility-basic", failures[0])

    def test_rejects_noise_learn_reloading_as_on(self):
        details = (
            "After reloading the state, these parameter values do not match the previously saved values: \n"
            " - Pre 2 Noise Learn (2372) - on (1.0000) vs off (0.0000)"
        )
        report = {
            "results": [
                _instance_result("param-conversions", "success"),
                _instance_result("state-reproducibility-basic", "failed", details),
            ]
        }
        _, _, deviations, failures = validate_plugins.evaluate_clap_report(report)
        self.assertEqual(deviations, 0)
        self.assertEqual(len(failures), 1)

    def test_rejects_other_failed_tests(self):
        report = {
            "results": [
                _instance_result("param-conversions", "failed", "round-trip mismatch"),
                _instance_result("scan-time", "success"),
            ]
        }
        _, _, _, failures = validate_plugins.evaluate_clap_report(report)
        self.assertEqual(len(failures), 1)
        self.assertIn("param-conversions", failures[0])


class Vst3AndExtractionTests(unittest.TestCase):
    def test_vst3_output_evaluation(self):
        self.assertEqual(
            validate_plugins.evaluate_vst3_output(0, "Result: 47 tests passed, 0 tests failed\n", ""),
            (47, 0),
        )
        with self.assertRaises(RuntimeError):
            validate_plugins.evaluate_vst3_output(1, "Result: 46 tests passed, 1 tests failed\n", "")
        with self.assertRaises(RuntimeError):
            validate_plugins.evaluate_vst3_output(0, "Result: 0 tests passed, 0 tests failed\n", "")

    def test_extracts_direct_windows_zip(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            archive = root / "clap-validator-windows.zip"
            with zipfile.ZipFile(archive, "w") as zf:
                zf.writestr("clap-validator.exe", b"MZ")
            binary = validate_plugins.extract_clap_validator(archive, root / "out")
            self.assertEqual(binary.name, "clap-validator.exe")
            self.assertEqual(binary.read_bytes(), b"MZ")

    def test_extracts_nested_unix_tarball_zip(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            tar_buf = io.BytesIO()
            with tarfile.open(fileobj=tar_buf, mode="w:gz") as tar:
                info = tarfile.TarInfo("clap-validator")
                payload = b"#!/bin/sh\nexit 0\n"
                info.size = len(payload)
                tar.addfile(info, io.BytesIO(payload))
            archive = root / "clap-validator-unix.zip"
            with zipfile.ZipFile(archive, "w") as zf:
                zf.writestr("clap-validator-0.3.2-unix.tar.gz", tar_buf.getvalue())
            binary = validate_plugins.extract_clap_validator(archive, root / "out")
            self.assertEqual(binary.name, "clap-validator")
            self.assertEqual(binary.read_bytes(), payload)
            if os.name != "nt":
                self.assertTrue(binary.stat().st_mode & stat.S_IXUSR)


if __name__ == "__main__":
    unittest.main()
