# NAM Grid

An open-source, **zero-added-latency guitar rig in one CLAP / VST3 plugin**.
Combine [Neural Amp Modeler](https://github.com/sdatkinson/NeuralAmpModelerPlugin)
captures, cabinet impulse responses and built-in effects, then route the lanes
in sequence or blend them in parallel for anything from a simple amp sound to
layered ambient textures. Fast A2 NAM playback, quick startup and a small
download, tuned for small audio buffers.

> **Beta release:** NAM Grid is a beta (0.x) release. Preset and automation stability are goals, but we reserve the option to improve sound quality or performance in ways that may change the sonic results of existing projects and presets.

**[Download NAM Grid](https://github.com/Fannon/nam-grid/releases/latest)** ·
**[Read the manual](https://fannon.github.io/nam-grid/)** · [Getting started](https://fannon.github.io/nam-grid/getting-started) ·
[Screenshots](https://fannon.github.io/nam-grid/#screenshots)

![NAM Grid with the Ambient pedalboard example rig, a NAM capture selected, and its measured response](docs/screenshots/nam.png)

*An example rig with a NAM capture selected, showing its controls, input/output
curve and measured frequency response. Bring your own NAM captures and cabinet
IRs. [TONE3000](https://www.tone3000.com) hosts free NAM captures and IRs.*

## About this project

NAM Grid stands on the shoulders of a lot of excellent open-source work. The
neural amp modeling is [Neural Amp Modeler](https://github.com/sdatkinson/NeuralAmpModelerPlugin)
by Steven Atkinson, the plugin framework is [iPlug2](https://github.com/iPlug2/iPlug2),
and many effects are adapted from or informed by the Faust reverb
library, Signalsmith Audio, Mutable Instruments and others (see
[acknowledgments](#acknowledgments)). NAM Grid ties these together into the guitar
plugin I wanted: several captures, cabinets and effects in one flexible rig.

NAM Grid was developed with AI coding agents. I directed the design, reviewed the
changes and tested the results, supported by an extensive automated test suite.

## Why NAM Grid

- **Zero added latency:** every built-in effect and cabinet IR adds no latency.
  There is no lookahead or extra buffering delay, including the drives, reverbs,
  EQs and dynamics. Only a NAM capture that needs sample-rate conversion
  reports the resampler's own latency.
- **Fast NAM performance:** A2 captures use TONE3000's A2 SIMD engine.
  At 64-frame buffers it is up to **about 10× faster than standard NAM's
  built-in A2 path on x86-64**, **about 2× faster on Apple Silicon**, and
  **2.4–3.6× faster on Raspberry Pi 5**. Tuned for small 32–64 sample buffers,
  with no allocations while audio runs.
  [Benchmark results](https://github.com/tone-3000/nam-a2-engine/blob/69e58b70d9c1bbc76befe88be1ecf23bf3603db3/bench/results/README.md)
  list each machine and both A2 models.
- **Quick to start, small and light:** each platform download is only about
  **4–7 MB** and contains both CLAP and VST3. Startup begins with an empty rig
  instead of generating bundled content, restores the cached library index when
  it is current, and prepares rig controls before the first audio block to avoid
  startup spikes. While audio runs there are no allocations, keeping overhead low.
- **[A free grid instead of a fixed chain](https://fannon.github.io/nam-grid/grid):** 16 slots in four rows
  (Pre, lanes A and B, Post). New rigs run A then B; switch to parallel to blend them. Any slot takes any module, so you can run
  several NAM captures, cabinet IRs or the same effect more than once, and blend the
  two lanes with **A/B**.
- **[60+ FX Modules](https://fannon.github.io/nam-grid/modules/):** gates, compressors and outboard-style
  dynamics, EQs and filters, [guitar and bass drives](https://fannon.github.io/nam-grid/modules/pedal-drive), modulation, pitch effects, delays and reverbs,
  including [Cosmic Echo](https://fannon.github.io/nam-grid/modules/cosmic-echo) and the
  [LoFi Tape Machine](https://fannon.github.io/nam-grid/modules/lofi-tape).
- **[Visualizations that explain each effect](https://fannon.github.io/nam-grid/ui#displays-and-meters):** curves,
  live spectra and measured responses show what every control does, and level meters
  in each display footer compare the module's input and output.
- **[Browse while you listen](https://fannon.github.io/nam-grid/browser):** audition modules, captures and IRs in
  a slot before keeping them, and save complete rigs as `.ngrid` presets.
  Use [factory module presets](docs/presets.md#module-presets) to find starting points for individual effects.
- **[Performance controls](https://fannon.github.io/nam-grid/performance):** tuner, tempo sync, an eight-row
  modulation matrix with an LFO, envelope follower, step sequencer and four macros,
  lane routing and three one-click scenes.

## Download and install

Download the archive for your platform from
[GitHub Releases](https://github.com/Fannon/nam-grid/releases/latest): Windows x64,
macOS Apple Silicon (macOS 11 or newer) or Linux x64. Each contains
both CLAP and VST3. Copy the plugin into your DAW's plugin folder, rescan, and insert
**NAM Grid** on an audio track. NAM Grid starts with an empty rig.
Add your own NAM captures and cabinet IRs, or build a rig with the built-in effects.

Both CLAP and VST3 have been tested in Bitwig Studio and REAPER on Windows. macOS and
Linux pass automated tests; DAW checks for the current release are still pending.
If something does not work in your DAW,
please [open an issue](https://github.com/Fannon/nam-grid/issues).

[Getting started](https://fannon.github.io/nam-grid/getting-started) has the plugin folders for each system, the
one-time step that macOS needs for the unsigned build, DAW setup and a walk-through of
your first rig. If something does not work, see
[troubleshooting](https://fannon.github.io/nam-grid/troubleshooting).

## Feedback and contributions

Feedback, bug reports and ideas are welcome as
[GitHub issues](https://github.com/Fannon/nam-grid/issues); see
[what to include in a bug report](https://fannon.github.io/nam-grid/troubleshooting#report-a-problem).
There is also a
[NAM Grid discussion thread on KVR Audio](https://www.kvraudio.com/forum/viewtopic.php?t=634501)
for general chat and user reports.

Pull requests are welcome too. NAM Grid is a side project, so please be aware that
replies, reviews and releases happen in spare time and may take a while. Open an
issue first for larger changes, and see [CONTRIBUTING.md](CONTRIBUTING.md).

## For developers

NAM Grid is based on NAM, NAM Core, AudioDSPTools and iPlug2. The supported build
entry point is **CMake**: [build.md](docs/build.md) covers dependencies, submodule
patches, build commands, CTest and packaging. The
[documentation index](docs/README.md) lists every guide, including implementation,
compatibility, verification and DSP-source notes.

After installing the prerequisites, run `bash build.sh` for an incremental native
CLAP/VST3 build, or `bash build.sh --test` to include the test suites. Plugin outputs
are under `build/<platform>/release/out/`.

New controls, modules and modes follow the append-only
[compatibility contract](docs/development.md#parameter-and-project-compatibility).
Between releases, the
[Build Native](https://github.com/Fannon/nam-grid/actions/workflows/build-native.yml)
workflow provides development builds of `main` as GitHub Actions artifacts (sign-in
required).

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
