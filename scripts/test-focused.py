#!/usr/bin/env python3
"""Run selected existing tests without native editor automation.

Requires an already configured build directory. Full validation remains build.sh --test.
"""
from __future__ import annotations
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys

REPO_ROOT = Path(__file__).resolve().parents[1]

STAGE_DOMAINS = [
    'core',
    'dynamics',
    'drives',
    'eq',
    'delays',
    'reverbs',
    'mod-pitch',
    'clicks-trails',
]
STAGE_DOMAIN_TESTS = [f'stages-{d}' for d in STAGE_DOMAINS]

SUITES = {
    'library': (['nam-library-tests', 'nam-clap-smoke', 'nam-grid-clap'], ['capture-library', 'library-startup', 'ir-profile']),
    'state': (['nam-parameter-contract', 'nam-clap-smoke', 'nam-grid-clap'], ['parameter-contract', 'clap-smoke']),
    'dsp': (['nam-stage-tests', 'nam-aliasing-tests'], STAGE_DOMAIN_TESTS + ['aliasing']),
    'ir': (['nam-ir-tests', 'nam-wav-tests'], ['ir-convolution', 'wav-decoder']),
    'resampling': (['nam-resampling-tests'], ['resampling']),
    'parity': (['nam-grid-clap', 'nam-reference-parity'],
               ['reference-parity', 'reference-parity-hot', 'reference-parity-lite']),
}

# Module slug -> (stage test cases, aliasing --module key or None).
MODULE_MAP = {
    'nam': (['stage-core-nam', 'a2-engine', 'pr4-hotpath-prewarm'], 'nam'),
    'cabinet-ir': (['ir-controls', 'pr4-hotpath-prewarm'], 'cabinet-ir'),
    'noise-gate': (['dynamics', 'gate-low-e-stability'], 'noise-gate'),
    'smooth-comp': (['dynamics'], 'smooth-comp'),
    'punch-comp': (['dynamics'], 'punch-comp'),
    'opto-comp': (['dynamics'], 'opto-comp'),
    'digital-black': (['air-dynamics', 'gate-low-e-stability'], 'digital-black'),
    'dark-gate': (['air-dynamics', 'gate-low-e-stability'], 'digital-black'),
    'butter-comp': (['outboard', 'hot-input-monotonicity'], 'butter-comp'),
    'pedal-comp': (['pedal-comp'], 'pedal-comp'),
    'noise-print': (['noise-print', 'smart-gate-user-preset', 'gate-low-e-stability'], 'noise-print'),
    'smart-gate': (['noise-print', 'smart-gate-user-preset', 'gate-low-e-stability'], 'noise-print'),
    'ai-gate': (['ai-gate', 'neon-parity', 'gate-low-e-stability'], 'ai-gate'),
    'transient-shaper': (['transient-shaper'], 'transient-shaper'),
    'multiband': (['multiband'], 'multiband'),
    'limiter': (['roadmap-effects', 'dsp-behavior'], 'limiter'),
    'outboard': (['outboard', 'hot-input-monotonicity'], 'outboard'),
    'outboard-channel': (['outboard', 'hot-input-monotonicity'], 'outboard'),
    'console-colour': (['outboard', 'drive-antialiasing', 'tier3-dsp-polish', 'hot-input-monotonicity'], 'console-colour'),
    'console-eq': (['outboard', 'console-eq-calibration', 'hot-input-monotonicity'], 'console-eq'),
    'boost': (['stereo-guitar-effects', 'hot-input-monotonicity'], 'boost'),
    'tube-boost': (['stereo-guitar-effects', 'drive-antialiasing', 'tier3-dsp-polish', 'hot-input-monotonicity'], 'tube-boost'),
    'tape': (['stereo-guitar-effects', 'drive-antialiasing', 'hot-input-monotonicity'], 'tape'),
    'lo-fi-tape': (['lo-fi-tape', 'module-controls', 'hot-input-monotonicity'], 'lo-fi-tape'),
    'distortion': (['distortion-and-mono-meters', 'distortion-tone-preview', 'distortion-mode-harmonics', 'drive-antialiasing', 'hot-input-monotonicity'], 'distortion'),
    'pedal-drive': (['pedal-drive', 'drive-antialiasing', 'hot-input-monotonicity'], 'pedal-drive'),
    'pedal-distortion': (['pedal-distortion', 'hot-input-monotonicity'], 'pedal-distortion'),
    'tone-eq': (['eq-response'], 'tone-eq'),
    'cut-eq': (['eq-response'], 'cut-eq'),
    'parametric-eq': (['eq-response'], 'parametric-eq'),
    'dynamic-eq': (['dynamic-eq', 'eq-bandwidth'], 'dynamic-eq'),
    'graphic-eq': (['graphic-eq', 'eq-bandwidth'], 'graphic-eq'),
    'synth-filter': (['envelope-filter-controls', 'eq-response'], 'synth-filter'),
    'auto-swell': (['stereo-guitar-effects'], 'auto-swell'),
    'stereo-module': (['stereo-module'], 'stereo-module'),
    'volume-pedal': (['volume-pedal'], 'volume-pedal'),
    'wah': (['stereo-guitar-effects', 'tier3-dsp-polish'], 'wah'),
    'digital-delay': (['time-effects', 'digital-delay-voice', 'delay-time-change', 'max-tempo-window', 'cross-rate-delay-capacity'], 'digital-delay'),
    'analog-delay': (['time-effects', 'delay-time-change', 'max-tempo-window', 'cross-rate-delay-capacity'], 'analog-delay'),
    'tape-delay': (['time-effects', 'delay-time-change', 'max-tempo-window', 'cross-rate-delay-capacity'], 'tape-delay'),
    'dual-delay': (['roadmap-effects', 'dual-delay-musical-controls', 'delay-time-change', 'max-tempo-window', 'cross-rate-delay-capacity'], 'dual-delay'),
    'multi-head-delay': (['multi-head-stereo', 'reverb-delay-candidates', 'max-tempo-window', 'cross-rate-delay-capacity'], 'multi-head-delay'),
    'diffused-delay': (['reverb-delay-candidates', 'max-tempo-window', 'cross-rate-delay-capacity'], 'diffused-delay'),
    'reverse-delay': (['roadmap-effects', 'capture-seams', 'max-tempo-window'], 'reverse-delay'),
    'space-tape-echo': (['expanded-delays', 'expanded-delay-preview', 'max-tempo-window', 'cross-rate-delay-capacity'], 'space-tape-echo'),
    'bucket-brigade': (['expanded-delays', 'expanded-delay-preview', 'max-tempo-window', 'cross-rate-delay-capacity'], 'bucket-brigade'),
    'pitch-delay': (['expanded-delays', 'expanded-delay-preview', 'max-tempo-window', 'cross-rate-delay-capacity'], 'pitch-delay'),
    'feedback-fx-delay': (['expanded-delays', 'expanded-delay-preview', 'max-tempo-window', 'cross-rate-delay-capacity'], 'feedback-fx-delay'),
    'pattern-delay': (['expanded-delays', 'expanded-delay-preview', 'max-tempo-window', 'cross-rate-delay-capacity'], 'pattern-delay'),
    'granular-delay': (['expanded-delays', 'expanded-delay-preview', 'max-tempo-window', 'cross-rate-delay-capacity'], 'granular-delay'),
    'granulator': (['granulator', 'cross-rate-delay-capacity'], 'granulator'),
    'cosmic-echo': (['cosmic-echo', 'cosmic-bypass-drain', 'cross-rate-delay-capacity'], 'cosmic-echo'),
    'spring': (['spring-tank', 'cross-rate-delay-capacity'], 'spring'),
    'spring-reverb': (['spring-tank', 'cross-rate-delay-capacity'], 'spring'),
    'room-reverb': (['bass-decay', 'time-effects', 'cross-rate-delay-capacity'], 'room-reverb'),
    'plate-reverb': (['time-effects', 'cross-rate-delay-capacity'], 'plate-reverb'),
    'cloud-reverb': (['time-effects', 'cross-rate-delay-capacity'], 'cloud-reverb'),
    'hall-reverb': (['bass-decay', 'time-effects', 'cross-rate-delay-capacity'], 'hall-reverb'),
    'air-plate': (['reverb-delay-candidates', 'cross-rate-delay-capacity'], 'air-plate'),
    'air-hall': (['reverb-delay-candidates', 'cross-rate-delay-capacity'], 'air-hall'),
    'galactic-space': (['reverb-delay-candidates', 'cross-rate-delay-capacity'], 'galactic-space'),
    'space-reverb': (['reverb-delay-candidates', 'cross-rate-delay-capacity'], 'space-reverb'),
    'shimmer': (['hq-effects', 'tier3-dsp-polish', 'cross-rate-delay-capacity'], 'shimmer'),
    'shimmer-reverb': (['hq-effects', 'tier3-dsp-polish', 'cross-rate-delay-capacity'], 'shimmer'),
    'chorus': (['time-effects', 'chorus-voices', 'cross-rate-delay-capacity'], 'chorus'),
    'juno-chorus': (['hq-effects', 'cross-rate-delay-capacity'], 'juno-chorus'),
    'flanger': (['time-effects', 'cross-rate-delay-capacity'], 'flanger'),
    'phaser': (['time-effects'], 'phaser'),
    'tremolo': (['time-effects'], 'tremolo'),
    'harmonic-tremolo': (['harmonic-tremolo'], 'harmonic-tremolo'),
    'vibrato': (['time-effects', 'factory-vibe-vibrato', 'cross-rate-delay-capacity'], 'vibrato'),
    'uni-vibe': (['roadmap-effects', 'factory-vibe-vibrato'], 'uni-vibe'),
    'rotary': (['roadmap-effects', 'tier1-upgrades'], 'rotary'),
    'bitcrusher': (['roadmap-effects', 'dsp-behavior'], 'bitcrusher'),
    'ring-mod': (['roadmap-effects', 'ring-carrier-lfo'], 'ring-mod'),
    'octaver': (['roadmap-effects', 'tier1-upgrades'], 'octaver'),
    'doubler': (['roadmap-effects', 'tier1-upgrades', 'cross-rate-delay-capacity'], 'doubler'),
    'freeze': (['roadmap-effects', 'capture-seams'], 'freeze'),
    'stutter': (['roadmap-effects', 'tier1-upgrades', 'capture-seams', 'max-tempo-window'], 'stutter'),
    'frequency-shifter': (['hq-effects'], 'frequency-shifter'),
    'pitch-shift': (['pitch-shift', 'tier3-dsp-polish'], 'pitch-shift'),
    'utility': (['tuner-tempo-utility'], 'utility'),
}


def normalize_module(name: str) -> str:
    return re.sub(r'[^a-z0-9]+', '', name.lower())


NORMALIZED_MODULES = {normalize_module(k): k for k in MODULE_MAP}


def resolve_module(name: str):
    key = NORMALIZED_MODULES.get(normalize_module(name))
    if key is None:
        return None
    return key, MODULE_MAP[key]


def locate_executable(build: Path, config: str, name: str) -> Path | None:
    suffix = '.exe' if sys.platform == 'win32' else ''
    candidates = [
        build / 'NeuralAmpModeler' / config / (name + suffix),
        build / 'NeuralAmpModeler' / (name + suffix),
    ]
    return next((p for p in candidates if p.is_file()), None)


def locate_plugin_clap(build: Path) -> Path | None:
    candidates = [
        build / 'out' / 'nam-grid.clap' / 'Contents' / 'MacOS' / 'nam-grid',
        build / 'out' / 'nam-grid.clap',
    ]
    return next((p for p in candidates if p.exists()), None)


def detect_changed_files(repo_root: Path, base: str | None) -> list[str]:
    if base:
        proc = subprocess.run(
            ['git', 'diff', '--name-only', f'{base}...HEAD'],
            cwd=repo_root, capture_output=True, text=True, check=True,
        )
        return [line.strip() for line in proc.stdout.splitlines() if line.strip()]
    changed: set[str] = set()
    for cmd in (
        ['git', 'diff', '--name-only'],
        ['git', 'diff', '--cached', '--name-only'],
    ):
        proc = subprocess.run(cmd, cwd=repo_root, capture_output=True, text=True, check=True)
        changed.update(line.strip() for line in proc.stdout.splitlines() if line.strip())
    if not changed:
        proc = subprocess.run(
            ['git', 'diff', '--name-only', 'HEAD~1..HEAD'],
            cwd=repo_root, capture_output=True, text=True, check=False,
        )
        if proc.returncode == 0:
            changed.update(line.strip() for line in proc.stdout.splitlines() if line.strip())
    return sorted(changed)


def plan_for_changed_files(paths: list[str], platform: str = sys.platform):
    """Map changed repo-relative paths to minimal (targets, ctest_names, run_python_tests)."""
    targets: list[str] = []
    ctest_names: list[str] = []
    run_python = False

    def add_target(t: str):
        if t not in targets:
            targets.append(t)

    def add_ctest(c: str):
        if c not in ctest_names:
            ctest_names.append(c)

    def add_domain(domain: str):
        add_target('nam-stage-tests')
        add_ctest(f'stages-{domain}')

    for raw in paths:
        p = raw.replace('\\', '/')
        name = Path(p).name

        if p.startswith('scripts/') or (p.startswith('tests/') and name.startswith('test_') and p.endswith('.py')):
            run_python = True
            continue

        if p.startswith('tests/stage_tests_') and p.endswith('.cpp'):
            dom = name[len('stage_tests_'):-len('.cpp')].replace('_', '-')
            if dom in STAGE_DOMAINS:
                add_domain(dom)
                continue

        if name in ('stage_tests.cpp', 'StageTestHarness.h'):
            for d in STAGE_DOMAINS:
                add_domain(d)
            continue

        if name == 'aliasing_tests.cpp':
            add_target('nam-aliasing-tests')
            add_ctest('aliasing')
            continue

        if name in ('vst3_denormal_probe.cpp', 'iplug2-vst3-process-denormals.patch') and platform == 'win32':
            add_target('nam-grid-vst3')
            add_target('nam-vst3-denormal-probe')
            add_ctest('vst3-denormal-probe')
            continue

        if name == 'Float32DenormalClapTests.h' or name == 'iplug2-process-denormals.patch':
            add_target('nam-grid-clap')
            add_target('nam-clap-smoke')
            add_ctest('clap-denormal-probe')
            continue

        if name == 'clap_smoke.cpp' or name.endswith('ClapTests.h') or name.endswith('ClapTests.inc'):
            add_target('nam-grid-clap')
            add_target('nam-clap-smoke')
            add_ctest('clap-smoke')
            continue

        if name in ('CaptureLibrary.h', 'CaptureLibrary.cpp') or 'Library' in name:
            add_target('nam-library-tests')
            add_target('nam-grid-clap')
            add_target('nam-clap-smoke')
            add_ctest('capture-library')
            add_ctest('library-startup')
            continue

        if name in ('ir-profile.cpp', 'ir_profile_tests.py', 'profile-capture.py'):
            add_target('nam-ir-profile')
            add_ctest('ir-profile')
            continue

        if name in ('AdaptiveIR.h', 'AdaptiveIR.cpp', 'SlotIR.h', 'adaptive_ir_tests.cpp', 'wav_tests.cpp') \
                or 'ImpulseResponse' in name or name in ('wav.h', 'wav.cpp'):
            add_target('nam-ir-tests')
            add_target('nam-wav-tests')
            add_ctest('ir-convolution')
            add_ctest('wav-decoder')
            continue

        if name in ('ResamplingNAM.h', 'resampling_tests.cpp') or 'resample' in name.lower():
            add_target('nam-resampling-tests')
            add_ctest('resampling')
            continue

        if name == 'SlotDynamics.h':
            add_domain('core')
            add_domain('dynamics')
            continue

        if name in ('NoisePrint.h', 'AIGate.h', 'SlotPedalComp.h', 'SlotAirDynamics.h',
                    'SlotTransientShaper.h', 'SlotMultiband.h', 'DynamicsTests.h', 'NoisePrintTests.h',
                    'AIGateTests.h', 'PedalCompTests.h', 'TransientShaperTests.h', 'MultibandTests.h'):
            add_domain('dynamics')
            continue

        if name in ('SlotOutboard.h', 'ChannelStrip.h', 'ConsoleColour.h', 'ConsoleBands.h', 'OutboardTests.h'):
            add_domain('dynamics')
            add_domain('drives')
            add_domain('eq')
            add_target('nam-aliasing-tests')
            add_ctest('aliasing')
            continue

        if name in ('SlotDistortion.h', 'SlotPedalDrive.h', 'SlotPedalDistortion.h', 'SlotLoFiTape.h',
                    'DistortionTests.h', 'PedalDriveTests.h', 'PedalDistortionTests.h', 'LoFiTapeTests.h',
                    'DriveAntialiasTests.h', 'Antiderivative.h', 'HalfbandOversampling.h'):
            add_domain('drives')
            add_target('nam-aliasing-tests')
            add_ctest('aliasing')
            continue

        if name in ('SlotEQ.h', 'SlotDynamicEQ.h', 'SlotGraphicEQ.h', 'EQResponse.h', 'EQSignalSpectrum.h',
                    'EQResponseTests.h', 'DynamicEQTests.h', 'GraphicEQTests.h', 'EQBandwidthTests.h'):
            add_domain('eq')
            continue

        if name == 'SlotStereoModule.h':
            add_domain('mod-pitch')
            continue

        if name == 'SlotTimeEffects.h':
            # Implements BasicDelayLine, SmoothControls, MixLaw, SlotDelay, SlotModulation, and SlotTape.
            add_domain('delays')
            add_domain('mod-pitch')
            add_domain('drives')
            add_domain('reverbs')
            add_domain('clicks-trails')
            add_target('nam-aliasing-tests')
            add_ctest('aliasing')
            continue

        if name == 'SlotGuitarEffects.h':
            # Implements SlotWah, SpringChirp, and SlotSpring.
            add_domain('reverbs')
            add_domain('mod-pitch')
            add_domain('clicks-trails')
            continue

        if name == 'SlotUtility.h':
            # Implements SlotParametricEQ, SlotBoost, SlotTubeBoost, SlotEnvelopeFilter, SlotVolumePedal, SlotAutoSwell.
            add_domain('drives')
            add_domain('eq')
            add_domain('mod-pitch')
            add_target('nam-aliasing-tests')
            add_ctest('aliasing')
            continue

        if name == 'RoadmapEffects.h':
            # Implements Limiter, Rotary, Vibe, Octaver, Doubler, Capture (Freeze/Stutter/Reverse), DualDelay, Texture.
            add_domain('mod-pitch')
            add_domain('delays')
            add_domain('drives')
            add_domain('reverbs')
            continue

        if name == 'SlotHQEffects.h':
            # Implements JunoChorus, PitchShifter, Shimmer, FrequencyShifter.
            add_domain('mod-pitch')
            add_domain('reverbs')
            continue

        if name == 'SlotCreativeDelays.h':
            # Implements SlotMultiHeadDelay and SlotDiffusedDelay (tested in delays and ReverbDelayCandidatesTests in reverbs).
            add_domain('delays')
            add_domain('reverbs')
            continue

        if name in ('ExpandedDelay.h', 'ExpandedDelayPreview.h'):
            add_domain('delays')
            add_domain('reverbs')
            continue

        if name in ('TimeEffectsTests.h', 'MultiHeadStereoTests.h', 'DelayTimeChangeTests.h',
                    'ExpandedDelayTests.h', 'ExpandedDelayPreviewTests.h', 'DigitalDelayVoiceTests.h'):
            add_domain('delays')
            continue

        if name in ('SlotReverb.h', 'SlotAirReverb.h', 'SlotCosmicEcho.h', 'SlotGranulator.h',
                    'ReverbDelayCandidatesTests.h', 'CosmicEchoTests.h', 'GranulatorTests.h', 'SpringTankTests.h') \
                or 'dsp/reverb/' in p:
            add_domain('reverbs')
            continue

        if name in ('SlotPitchShift.h',
                    'RoadmapEffectsTests.h', 'Tier1Tests.h', 'Tier1ReviewTests.h', 'HQEffectsTests.h',
                    'DSPBehaviorTests.h', 'Tier3DSPPolishTests.h', 'StereoGuitarEffectsTests.h',
                    'DSPReviewTests.h', 'HarmonicTremoloTests.h', 'PitchShiftTests.h', 'ChorusVoicesTests.h'):
            add_domain('mod-pitch')
            continue

        if name in ('MixLawTests.h', 'TrailsTests.h', 'ClickTests.h'):
            add_domain('clicks-trails')
            continue

        if name in ('EffectParameters.h', 'ParameterLayout.h', 'SlotDefaults.h', 'ModulePresets.h',
                    'ModuleCatalog.h', 'EffectPresentation.h'):
            add_domain('core')
            add_target('nam-grid-clap')
            add_target('nam-parameter-contract')
            add_target('nam-clap-smoke')
            add_ctest('parameter-contract')
            add_ctest('clap-smoke')
            if platform == 'win32':
                add_target('nam-grid-vst3')
                add_target('nam-vst3-parameter-contract')
                add_ctest('vst3-parameter-contract')
            continue

        if name in ('NAMStage.h', 'FixedNAMGrid.h', 'SlotOperations.h', 'ModulationMatrix.h',
                    'GridPerformance.h', 'AudioControlCache.h', 'RigTransition.h', 'GridDCBlocker.h',
                    'RealtimeExchange.h', 'StereoUtility.h', 'DSPInvariantsTests.h',
                    'DSPSafetyTests.h'):
            add_domain('core')
            if name == 'DSPInvariantsTests.h':
                for d in ('dynamics', 'drives', 'delays', 'reverbs'):
                    add_domain(d)
            continue

        if p.startswith('NeuralAmpModeler/') and p.endswith(('.h', '.cpp')):
            add_domain('core')
            continue

        if p.startswith('tests/') and p.endswith('.h'):
            add_domain('core')

    return targets, ctest_names, run_python


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    selection = parser.add_mutually_exclusive_group(required=True)
    selection.add_argument('--suite', choices=SUITES)
    selection.add_argument('--stage-case', help='DSP group name or comma-separated list (e.g. a,b,c); use --list-stage-cases')
    selection.add_argument('--stage-domain', choices=STAGE_DOMAINS, help='Run a single stage domain bucket')
    selection.add_argument('--module', help='Run exact stage cases + filtered aliasing check for a module (e.g. spring, wah, butter-comp)')
    selection.add_argument('--clap-case', help='Run specific headless nam-clap-smoke section(s), comma-separated')
    selection.add_argument('--changed', action='store_true', help='Auto-select minimal affected tests from git diff')
    selection.add_argument('--list-stage-cases', action='store_true')
    selection.add_argument('--list-modules', action='store_true')
    parser.add_argument('--build-dir', type=Path)
    parser.add_argument('--config', default='Release')
    parser.add_argument('--jobs', type=int, default=3)
    parser.add_argument('--base', help='Git base ref for --changed (defaults to working tree + staged diff)')
    parser.add_argument('--dry-run', action='store_true', help='Print selected targets/tests without executing')
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error('--jobs must be positive')
    if args.list_modules:
        for slug in sorted(MODULE_MAP):
            print(slug)
        return
    if args.build_dir is None:
        parser.error('--build-dir is required')
    build = args.build_dir.resolve()
    if not (build / 'CMakeCache.txt').is_file():
        parser.error('configure the build directory first (see docs/build.md)')

    env = dict(os.environ, NAM_GRID_HEADLESS_SMOKE='1')

    if args.changed:
        changed = detect_changed_files(REPO_ROOT, args.base)
        if not changed:
            print('No changed files detected.')
            return
        targets, names, run_python = plan_for_changed_files(changed)
        print(f'Changed files ({len(changed)}): {", ".join(changed[:10])}{"..." if len(changed) > 10 else ""}')
        print(f'Selected targets: {targets or ["(none)"]}')
        print(f'Selected ctest: {names or ["(none)"]}')
        if run_python:
            print('Selected python tests: tests/test_*.py')
        if args.dry_run:
            return
        if targets:
            subprocess.run(['cmake', '--build', str(build), '--config', args.config,
                            '--target', *targets, '--parallel', str(args.jobs)], check=True)
        if names:
            subprocess.run(['ctest', '--test-dir', str(build), '-C', args.config,
                            '-R', '^(' + '|'.join(map(re.escape, names)) + ')$',
                            '--parallel', str(args.jobs),
                            '--output-on-failure', '--no-tests=error'], check=True, env=env)
        if run_python:
            subprocess.run([sys.executable, '-m', 'unittest', 'discover', '-s', str(REPO_ROOT / 'tests'),
                            '-p', 'test_*.py'], check=True)
        return

    if args.module:
        resolved = resolve_module(args.module)
        if resolved is None:
            parser.error(f'unknown module {args.module!r}; use --list-modules to discover names')
        slug, (stage_cases, alias_module) = resolved
        targets = ['nam-stage-tests']
        if alias_module:
            targets.append('nam-aliasing-tests')
        if args.dry_run:
            print(f'Module {slug}: stage cases={stage_cases}, aliasing={alias_module}')
            return
        subprocess.run(['cmake', '--build', str(build), '--config', args.config,
                        '--target', *targets, '--parallel', str(args.jobs)], check=True)
        stage_exe = locate_executable(build, args.config, 'nam-stage-tests')
        if stage_exe is None:
            parser.error('cannot locate built nam-stage-tests executable')
        subprocess.run([str(stage_exe), str(REPO_ROOT), '--case', ','.join(stage_cases)],
                       cwd=build / 'NeuralAmpModeler', check=True, env=env)
        if alias_module:
            alias_exe = locate_executable(build, args.config, 'nam-aliasing-tests')
            if alias_exe is None:
                parser.error('cannot locate built nam-aliasing-tests executable')
            subprocess.run([str(alias_exe), str(REPO_ROOT), '--module', alias_module],
                           cwd=build / 'NeuralAmpModeler', check=True, env=env)
        return

    if args.clap_case:
        targets = ['nam-grid-clap', 'nam-clap-smoke']
        if args.dry_run:
            print(f'CLAP smoke case(s): {args.clap_case}')
            return
        subprocess.run(['cmake', '--build', str(build), '--config', args.config,
                        '--target', *targets, '--parallel', str(args.jobs)], check=True)
        smoke_exe = locate_executable(build, args.config, 'nam-clap-smoke')
        plugin_clap = locate_plugin_clap(build)
        if smoke_exe is None or plugin_clap is None:
            parser.error('cannot locate built nam-clap-smoke or nam-grid.clap')
        subprocess.run([str(smoke_exe), str(plugin_clap), str(REPO_ROOT), '--case', args.clap_case],
                       cwd=build / 'NeuralAmpModeler', check=True, env=env)
        return

    if args.stage_domain:
        targets = ['nam-stage-tests']
        names = [f'stages-{args.stage_domain}']
    else:
        targets, names = SUITES[args.suite] if args.suite else (['nam-stage-tests'], [])

    if args.suite == 'parity':
        cache = (build / 'CMakeCache.txt').read_text(encoding='utf-8', errors='replace')
        reference = next((line.split('=', 1)[1].strip() for line in cache.splitlines()
                          if line.startswith('NAM_REFERENCE_CLAP:FILEPATH=')), '')
        if not reference:
            parser.error('the parity suite needs -DNAM_REFERENCE_CLAP=/path/to/NeuralAmpModeler.clap')
    if args.suite == 'state' and sys.platform == 'win32':
        targets = targets + ['nam-grid-vst3', 'nam-vst3-parameter-contract']
        names = names + ['vst3-parameter-contract']
    if args.dry_run:
        print(f'Targets: {targets}, CTest: {names}')
        return
    subprocess.run(['cmake', '--build', str(build), '--config', args.config,
                    '--target', *targets, '--parallel', str(args.jobs)], check=True)
    if args.suite or args.stage_domain:
        subprocess.run(['ctest', '--test-dir', str(build), '-C', args.config,
                        '-R', '^(' + '|'.join(map(re.escape, names)) + ')$',
                        '--parallel', str(args.jobs),
                        '--output-on-failure', '--no-tests=error'], check=True, env=env)
    else:
        executable = locate_executable(build, args.config, 'nam-stage-tests')
        if executable is None:
            parser.error('cannot locate built nam-stage-tests executable')
        command = ['--list'] if args.list_stage_cases else ['--case', args.stage_case]
        subprocess.run([str(executable), *command], cwd=build / 'NeuralAmpModeler', check=True, env=env)


if __name__ == '__main__':
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode if error.returncode > 0 else 1)
