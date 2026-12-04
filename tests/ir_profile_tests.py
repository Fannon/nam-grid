"""Run the offline WAV profiler through the public profile-capture.py wrapper."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
import wave

ROOT = Path(__file__).resolve().parents[1]


class IRProfileTests(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.directory = Path(scratch.name)

    def write_wav(self, name, rate, frames):
        path = self.directory / name
        channels = len(frames[0])
        with wave.open(str(path), "wb") as stream:
            stream.setparams((channels, 2, rate, len(frames), "NONE", "not compressed"))
            stream.writeframes(b"".join(struct.pack("<" + "h" * channels, *frame) for frame in frames))
        return path

    def profile(self, path):
        return subprocess.run(
            [sys.executable, str(ROOT / "scripts/profile-capture.py"), str(path),
             "--profiler", str(self.profiler), "--output", str(self.directory / "report"), "--sidecar"],
            capture_output=True, check=False)

    def test_stereo_levels_timing_and_sidecar_name(self):
        path = self.write_wav("Cabinet café.WAV", 48000,
                              [(16384 if i == 0 else 0, 8192 if i == 24 else 0) for i in range(64)])
        nam_sidecar = path.with_suffix(".profile.json")
        nam_sidecar.write_text("existing NAM sidecar", encoding="utf-8")

        result = self.profile(path)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(nam_sidecar.read_text(encoding="utf-8"), "existing NAM sidecar")
        sidecar = path.with_name(path.name + ".profile.json")
        profile = json.loads(sidecar.read_text(encoding="utf-8"))
        schema = json.loads((ROOT / "docs/public/schemas/ir-profile.schema.json").read_text(encoding="utf-8"))
        self.assertEqual(profile["$schema"], schema["$id"])
        self.assertTrue(profile["$schema"].startswith("https://raw.githubusercontent.com/Fannon/nam-grid/main/"))
        self.assertEqual(profile["kind"], "ir")
        self.assertEqual(profile["capture_sha1"], hashlib.sha1(path.read_bytes()).hexdigest())
        self.assertEqual(profile["channels"], 2)
        self.assertEqual(profile["peak_seconds"], 0)
        self.assertAlmostEqual(profile["energy_95_seconds"], 25 / 48000)
        self.assertGreater(len(profile["frequency_response"]), 100)
        for band in profile["frequency_response"]:
            left, right = band["relative_db"]
            self.assertAlmostEqual(left, 0, places=4)
            self.assertAlmostEqual(right, -6.0206, places=4)
        decay = profile["energy_decay"]
        self.assertAlmostEqual(decay[1]["remaining_db"], -6.9897, places=4)
        self.assertEqual(decay[-1], {"time_seconds": profile["duration_seconds"], "remaining_db": -120})
        report = self.directory / "report" / "report.html"
        self.assertIn("Energy decay", report.read_text(encoding="utf-8"))

    def test_silence_leaves_no_sidecar(self):
        path = self.write_wav("Silent.wav", 48000, [(0,)] * 8)
        result = self.profile(path)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b"contains no signal", result.stderr)
        self.assertFalse(path.with_name(path.name + ".profile.json").exists())


if __name__ == "__main__":
    IRProfileTests.profiler = Path(sys.argv.pop(1)).resolve()
    unittest.main()
