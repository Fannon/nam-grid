# NAM Grid

An open-source guitar rig in one **CLAP / VST3 plugin**: zero added latency,
fast A2 NAM playback, quick startup and a small download. Combine
[Neural Amp Modeler](https://github.com/sdatkinson/NeuralAmpModelerPlugin)
captures, cabinet impulse responses and built-in effects in a flexible 16-slot
grid, then run the two lanes in sequence or blend them in parallel — from a
simple amp sound to layered ambient textures.

**[Download NAM Grid](https://github.com/Fannon/nam-grid/releases/latest)** ·
**[Read the manual](https://fannon.github.io/nam-grid/)** ·
[Getting started](https://fannon.github.io/nam-grid/getting-started) ·
[Screenshots](https://fannon.github.io/nam-grid/#screenshots)

![NAM Grid with the Ambient pedalboard example rig, a NAM capture selected, and its measured response](docs/screenshots/nam.png)

*An example rig with a NAM capture selected, showing its controls, input/output
curve and measured frequency response. Bring your own NAM captures and cabinet
IRs. [TONE3000](https://www.tone3000.com) hosts free NAM captures and IRs.*

> **Beta release:** NAM Grid is in beta (0.x). Presets and host automation stay
> compatible, but sound quality or performance can still improve in ways that
> change existing rigs; see the
> [compatibility contract](docs/development.md#parameter-and-project-compatibility).

## Why NAM Grid

- **Zero added latency:** every built-in effect and cabinet IR adds no latency:
  no lookahead and no extra buffering delay, including the drives, reverbs, EQs
  and dynamics. Only a NAM capture that needs sample-rate conversion reports the
  resampler's own latency.
- **Fast NAM performance:** A2 captures use TONE3000's A2 SIMD engine. At
  64-frame buffers they run up to **about 10× faster than standard NAM's
  built-in A2 path on x86-64**, **about 2× faster on Apple Silicon** and
  **2.4–3.6× faster on Raspberry Pi 5**. Tuned for small 32–64 sample buffers.
  [Benchmark results](https://github.com/tone-3000/nam-a2-engine/blob/69e58b70d9c1bbc76befe88be1ecf23bf3603db3/bench/results/README.md)
  list each machine and both A2 models.
- **Quick to start, small and light:** about **4–7 MB per platform** with both
  CLAP and VST3 included. Startup begins with an empty rig instead of generating
  bundled content, restores the cached library index when current, and prepares
  rig controls before the first audio block to avoid startup spikes. Audio runs
  without allocations, keeping overhead low.
- **A flexible 16-slot grid:** Pre, lanes A and B, and Post. Run the lanes in
  sequence or blend them in parallel with **A/B**. Any slot takes any module, so
  you can combine captures, cabinet IRs and effects freely.
- **60+ built-in effects:** gates, compressors and outboard-style dynamics, EQs
  and filters, [guitar and bass drives](https://fannon.github.io/nam-grid/modules/pedal-drive),
  modulation, pitch, delays and reverbs, including
  [Cosmic Echo](https://fannon.github.io/nam-grid/modules/cosmic-echo) and the
  [LoFi Tape Machine](https://fannon.github.io/nam-grid/modules/lofi-tape).
- **Visual feedback on every module:** curves, live spectra and measured
  responses show what each control does, and level meters in each display footer
  compare the module's input and output.
- **Audition in place:** browse and try modules, captures and IRs in a slot
  while you play before keeping them. Save complete rigs as `.ngrid` presets, or
  start from [factory module presets](docs/presets.md#module-presets).
- **Performance controls:** tuner, tempo sync, an eight-row modulation matrix
  with two LFOs, two envelope followers, two step sequencers and four macros,
  lane routing and three one-click scenes.

## Download and install

Download the latest release for **Windows x64**, **macOS Apple Silicon**
(macOS 11 or newer) or **Linux x64** from
[GitHub Releases](https://github.com/Fannon/nam-grid/releases/latest). Each
archive contains both CLAP and VST3. Copy the plugin into your DAW's plugin
folder, rescan, and insert **NAM Grid** on an audio track. It starts with an
empty rig: add your own NAM captures and cabinet IRs, or build a rig with the
built-in effects.

Both CLAP and VST3 have been tested in Bitwig Studio and REAPER on Windows. macOS
and Linux pass automated tests; DAW checks for the current release are still
pending. If something does not work in your DAW, please
[open an issue](https://github.com/Fannon/nam-grid/issues).

[Getting started](https://fannon.github.io/nam-grid/getting-started) covers the
plugin folders for each system, the one-time step macOS needs for the unsigned
build, DAW setup and a first rig. If something does not work, see
[troubleshooting](https://fannon.github.io/nam-grid/troubleshooting).

## Feedback and contributions

Feedback, bug reports and ideas are welcome as
[GitHub issues](https://github.com/Fannon/nam-grid/issues); see
[what to include in a bug report](https://fannon.github.io/nam-grid/troubleshooting#report-a-problem).
For general chat and user reports, join the
[NAM Grid discussion thread on KVR Audio](https://www.kvraudio.com/forum/viewtopic.php?t=634501).

Pull requests are welcome too. NAM Grid is a side project, so replies, reviews
and releases happen in spare time and may take a while. Open an issue first for
larger changes, and see [CONTRIBUTING.md](CONTRIBUTING.md).

## For developers

NAM Grid is based on NAM, NAM Core, AudioDSPTools and iPlug2. The supported build
entry point is **CMake**: [build.md](docs/build.md) covers dependencies, submodule
patches, build commands, CTest and packaging. The
[documentation index](docs/README.md) lists every guide, including implementation,
compatibility, verification and DSP-source notes.

After installing the prerequisites, run `bash build.sh` for an incremental native
CLAP/VST3 build, or `bash build.sh --test` to include the test suites. Plugin
outputs are under `build/<platform>/release/out/`.

New controls, modules and modes follow the append-only
[compatibility contract](docs/development.md#parameter-and-project-compatibility).
Between releases, the
[Build Native](https://github.com/Fannon/nam-grid/actions/workflows/build-native.yml)
workflow provides development builds of `main` as GitHub Actions artifacts
(sign-in required).

## About this project

NAM Grid stands on the shoulders of a lot of excellent open-source work. The
neural amp modeling is [Neural Amp Modeler](https://github.com/sdatkinson/NeuralAmpModelerPlugin)
by Steven Atkinson, the plugin framework is [iPlug2](https://github.com/iPlug2/iPlug2),
and many effects are adapted from or informed by the Faust reverb library,
Signalsmith Audio, Mutable Instruments and others (see
[acknowledgments](#acknowledgments)). NAM Grid brings them together into the
guitar plugin I wanted: several captures, cabinets and effects in one flexible
rig.

NAM Grid was developed with AI coding agents. I directed the design, reviewed the
changes and tested the results, supported by an extensive automated test suite.

## License and credits

Licensed under [MIT](LICENSE). Adapted algorithms, dependencies and the
[Roboto](https://github.com/googlefonts/roboto) font (Apache 2.0) retain their own notices; see [ThirdPartyNotices.txt](ThirdPartyNotices.txt)
and the accompanying notice files in distributed builds.

### Acknowledgments

NAM Grid is built on the work of many open-source projects:

- **[Neural Amp Modeler](https://github.com/sdatkinson/NeuralAmpModelerPlugin)** by
  Steven Atkinson — the plugin foundation, together with the
  [NAM Core](https://github.com/sdatkinson/NeuralAmpModelerCore) and
  [AudioDSPTools](https://github.com/sdatkinson/AudioDSPTools) (NAM captures,
  cabinet IRs, EQ and compressor filter coefficients).
- **[Gateway](https://www.neuralampmodeler.com/)** — the official pre-built NAM
  plugin by Steven Atkinson, the starting point for NAM Grid's editor.
- **[iPlug2](https://github.com/iPlug2/iPlug2)** — the C++ plugin framework behind
  the CLAP and VST3 builds.
- FX algorithms adapted or informed by (all used under permissive licenses; see the
  shipped [third-party notices](ThirdPartyNotices.txt)
  for details and full license texts):
  - **[Faust reverb library](https://faustlibraries.grame.fr/libs/reverbs/)**
    (GRAME) — [JPverb](https://faustlibraries.grame.fr/libs/reverbs/#rejpverb),
    Greyhole, and David Braun's MIT Faust reconstruction of the
    [Valhalla Supermassive](https://faustlibraries.grame.fr/libs/reverbs/#revalhallasupermassive)
    algorithms behind Cosmic Echo.
  - **[Signalsmith Audio basics](https://github.com/Signalsmith-Audio/basics)**
    (Geraint Luff) — the Room/Hall reverb cores.
  - **[Mutable Instruments Clouds](https://github.com/pichenettes/eurorack/tree/master/clouds)**
    (Émilie Gillet) — the Dattorro/Griesinger tank behind Dense Plate.
  - **Schwung modules** — [Shimwash](https://github.com/twinpowers/schwung-shimwash)
    (shimmer), [Junologue Chorus](https://github.com/charlesvestal/schwung-junologue-chorus),
    and [Ruminant](https://github.com/mestela/schwung-ruminant) (frequency-shifting
    delay), reimplemented as rate-scaled double-precision code.
  - **[LEAF](https://github.com/spiricom/LEAF)** — compressor dynamics.

Thanks to all contributors credited in the
[third-party notices](ThirdPartyNotices.txt).
