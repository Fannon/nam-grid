import importlib.util
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('test_focused', ROOT / 'scripts/test-focused.py')
runner = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runner)


class FocusedRunnerTests(unittest.TestCase):
    def test_library_is_scoped_and_headless(self):
        with tempfile.TemporaryDirectory() as directory:
            (Path(directory) / 'CMakeCache.txt').touch()
            with patch.object(sys, 'argv', ['test-focused', '--build-dir', directory, '--suite', 'library']), patch.object(runner.subprocess, 'run') as run:
                runner.main()
            self.assertEqual(run.call_count, 2)
            build, test = run.call_args_list
            self.assertIn('nam-library-tests', build.args[0])
            self.assertNotIn('nam-stage-tests', build.args[0])
            self.assertIn('^(capture\\-library|library\\-startup|ir\\-profile)$', test.args[0])
            self.assertEqual(test.kwargs['env']['NAM_GRID_HEADLESS_SMOKE'], '1')
            self.assertIn('--no-tests=error', test.args[0])
            self.assertIn('--parallel', test.args[0])

    def test_dsp_suite_runs_parallel_stage_domains(self):
        with tempfile.TemporaryDirectory() as directory:
            (Path(directory) / 'CMakeCache.txt').touch()
            with patch.object(sys, 'argv', ['test-focused', '--build-dir', directory, '--suite', 'dsp']), patch.object(runner.subprocess, 'run') as run:
                runner.main()
            build, test = run.call_args_list
            self.assertIn('nam-stage-tests', build.args[0])
            self.assertIn('nam-aliasing-tests', build.args[0])
            regex = test.args[0][test.args[0].index('-R') + 1]
            for domain in runner.STAGE_DOMAINS:
                escaped = domain.replace('-', '\\-')
                self.assertIn(f'stages\\-{escaped}', regex)
            self.assertIn('aliasing', regex)

    def test_stage_selection_runs_only_requested_group(self):
        with tempfile.TemporaryDirectory() as directory:
            build = Path(directory)
            (build / 'CMakeCache.txt').touch()
            folder = build / 'NeuralAmpModeler'
            folder.mkdir()
            (folder / ('nam-stage-tests.exe' if sys.platform == 'win32' else 'nam-stage-tests')).touch()
            with patch.object(sys, 'argv', ['test-focused', '--build-dir', directory, '--stage-case', 'pedal-comp,spring-tank']), patch.object(runner.subprocess, 'run') as run:
                runner.main()
            self.assertEqual(run.call_args.args[0][1:], ['--case', 'pedal-comp,spring-tank'])
            # Windows temporary paths may use an 8.3 alias that the runner resolves.
            self.assertTrue(run.call_args.kwargs['cwd'].samefile(folder))

    def test_module_selection_runs_exact_stage_cases_and_aliasing(self):
        with tempfile.TemporaryDirectory() as directory:
            build = Path(directory)
            (build / 'CMakeCache.txt').touch()
            folder = build / 'NeuralAmpModeler'
            folder.mkdir()
            suffix = '.exe' if sys.platform == 'win32' else ''
            (folder / ('nam-stage-tests' + suffix)).touch()
            (folder / ('nam-aliasing-tests' + suffix)).touch()
            with patch.object(sys, 'argv', ['test-focused', '--build-dir', directory, '--module', 'butter-comp']), patch.object(runner.subprocess, 'run') as run:
                runner.main()
            self.assertEqual(run.call_count, 3)
            build_call, stage_call, alias_call = run.call_args_list
            self.assertIn('nam-stage-tests', build_call.args[0])
            self.assertIn('nam-aliasing-tests', build_call.args[0])
            self.assertEqual(stage_call.args[0][2], '--case')
            self.assertIn('outboard', stage_call.args[0][3])
            self.assertEqual(alias_call.args[0][2:], ['--module', 'butter-comp'])

    def test_vst3_denormal_probe(self):
        for path in ('tests/vst3_denormal_probe.cpp', 'patches/iplug2-vst3-process-denormals.patch'):
            targets, ctests, _ = runner.plan_for_changed_files([path], platform='win32')
            self.assertEqual(targets, ['nam-grid-vst3', 'nam-vst3-denormal-probe'])
            self.assertEqual(ctests, ['vst3-denormal-probe'])

    def test_changed_file_planning(self):
        targets, ctests, run_py = runner.plan_for_changed_files([
            'NeuralAmpModeler/SlotGuitarEffects.h',
            'NeuralAmpModeler/SlotPedalComp.h',
            'scripts/test-focused.py',
        ])
        self.assertEqual(targets, ['nam-stage-tests'])
        self.assertIn('stages-reverbs', ctests)
        self.assertIn('stages-mod-pitch', ctests)
        self.assertIn('stages-clicks-trails', ctests)
        self.assertIn('stages-dynamics', ctests)
        self.assertTrue(run_py)

        # Shared SlotTimeEffects.h must cover delays, mod-pitch, drives, reverbs, clicks-trails, and aliasing.
        targets, ctests, run_py = runner.plan_for_changed_files([
            'NeuralAmpModeler/SlotTimeEffects.h',
        ])
        self.assertIn('nam-stage-tests', targets)
        self.assertIn('nam-aliasing-tests', targets)
        for expected in ('stages-delays', 'stages-mod-pitch', 'stages-drives', 'stages-reverbs', 'stages-clicks-trails', 'aliasing'):
            self.assertIn(expected, ctests)
        self.assertFalse(run_py)

        # Shared SlotUtility.h must cover drives (TubeBoost/Boost), eq (Parametric/Filter/VolumePedal), mod-pitch, and aliasing.
        targets, ctests, _ = runner.plan_for_changed_files(['NeuralAmpModeler/SlotUtility.h'])
        self.assertIn('nam-aliasing-tests', targets)
        for expected in ('stages-drives', 'stages-eq', 'stages-mod-pitch', 'aliasing'):
            self.assertIn(expected, ctests)

        # Shared RoadmapEffects.h must cover mod-pitch, delays (Reverse/Stutter/DualDelay), drives (Limiter), and reverbs.
        _, ctests, _ = runner.plan_for_changed_files(['NeuralAmpModeler/RoadmapEffects.h'])
        for expected in ('stages-mod-pitch', 'stages-delays', 'stages-drives', 'stages-reverbs'):
            self.assertIn(expected, ctests)

        # Shared SlotOutboard.h must cover dynamics, drives, eq, and aliasing.
        targets, ctests, _ = runner.plan_for_changed_files(['NeuralAmpModeler/SlotOutboard.h'])
        self.assertIn('nam-aliasing-tests', targets)
        for expected in ('stages-dynamics', 'stages-drives', 'stages-eq', 'aliasing'):
            self.assertIn(expected, ctests)

        targets, ctests, run_py = runner.plan_for_changed_files([
            'NeuralAmpModeler/SlotPedalDrive.h',
        ])
        self.assertIn('nam-stage-tests', targets)
        self.assertIn('nam-aliasing-tests', targets)
        self.assertEqual(ctests, ['stages-drives', 'aliasing'])
        self.assertFalse(run_py)

    def test_parity_requires_reference_plugin(self):
        with tempfile.TemporaryDirectory() as directory:
            (Path(directory) / 'CMakeCache.txt').touch()
            with patch.object(sys, 'argv', ['test-focused', '--build-dir', directory, '--suite', 'parity']):
                with self.assertRaises(SystemExit):
                    runner.main()

    def test_test_failure_propagates(self):
        with tempfile.TemporaryDirectory() as directory:
            (Path(directory) / 'CMakeCache.txt').touch()
            failure = runner.subprocess.CalledProcessError(8, 'ctest')
            with patch.object(sys, 'argv', ['test-focused', '--build-dir', directory, '--suite', 'ir']), patch.object(runner.subprocess, 'run', side_effect=[None, failure]):
                with self.assertRaises(runner.subprocess.CalledProcessError):
                    runner.main()
