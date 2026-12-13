# NAM Grid 0.10.0

NAM Grid 0.10.0 replaces the remaining Airwindows effects with original NAM Grid DSP, upgrades nearly every reverb and delay engine, introduces offline NAM/IR capture profiling with redesigned capture displays, and expands factory presets across the catalog.

Existing projects, presets, and host automation keep loading with the same parameter identities. Several effects deliberately sound different at the same settings; compare important saved rigs before replacing your previous version.

## Original DSP engines and reverb/delay overhaul

- **Tape:** an original magnetic record/playback engine with new **Wow** and **Flutter** controls (both starting at 0%), smooth headroom switching, and bypassed oversampling at Mix 0%.
- **Space Reverb** *(renamed from Galactic Space)*: a new ambient stereo reverb with **Ducking** (neutral `0%` on existing rigs), twelve factory presets, and cleaner treble at small Size and low Resolution.
- **Pedal Plate and Guitar Hall:** new eight-line stereo Householder engines with pre-decimation anti-aliasing, cubic feedback interpolation, in-loop plate diffusion and richer motion on **Pedal Plate**, and a 16-tap stereo early-reflection bank on **Guitar Hall**.
- **Spring Reverb:** Dispersive mode now uses four coupled staggered springs, an earlier bright splash, and high-shelf damping; Classic mode preserves upper harmonics through cubic dispersion reads, and switching tanks crossfades smoothly.
- **Room, Hall, Dense Plate, Cloud, and Shimmer:** clearer high-frequency decay across small sizes and modulated tails, reduced foldback above +12 semitones in Shimmer, and lower CPU usage in Room, Hall, and Shimmer.
- **Delays:** **Tape Echo**, **Multi-head Tape**, and **Space Tape Echo** keep repeats moving forward through large Time and tempo jumps; **Diffused Delay** keeps brighter pick detail; **Analog Echo** and **Bucket Brigade** filter before their delay/compander stages; and **Pitch Delay** preserves high harmonics in Stereo Octaves' lower voice.
- **Outboard Channel, Console EQ, Console Colour, Pedal Drive, and Rotary:** new stereo compression, cuts, and console voicings for Outboard Channel, Console EQ, and Console Colour; **Level match** on Pedal Drive; and independent **Wet output** on Rotary.

## Capture profiles, displays, and presets

- **NAM and IR capture profiling:** a standalone offline profiler generates `.profile.json` sidecars that display measured frequency response, fixed-scale Gain and THD sweeps, pick-strength distortion, hover character ratings, embedded NAM credits, optional sidecar PNG artwork, and IR decay curves in the browser sidebar.
- **Upgraded NAM slot display:** Post-EQ renders in pink over the orange live output spectrum; profiled captures overlay your live driven input (`Input` knob and recent playing range) on Gain/THD curves on the left and outline the capture's frequency profile as a subtle shaded backdrop on the right.
- **Module displays, knob layout, and presets:** calibrated visualizations across drives, dynamics, EQ, modulation, delays, and reverbs; standardized **Mix** (last) and **Output** (adjacent) knob placement on delays and reverbs; A/B IR selectors with automatic Cabinet vs Long IR detection; and expanded, retuned factory preset banks across the catalog.

## Sound changes in existing rigs

These are intentional 0.x DSP improvements while preserving plugin identities, parameter ranges, and saved state:

- **Reverbs and delays:** **Spring Reverb**, **Pedal Plate**, **Guitar Hall**, **Space Reverb**, **Room**, **Hall**, **Dense Plate**, **Cloud**, **Shimmer**, **Diffused Delay**, **Tape Echo / Multi-head Tape / Space Tape Echo**, **Analog Echo**, **Bucket Brigade**, and **Pitch Delay** can have brighter tails, denser reflections, gentler time-jump glides, or different decay/early-reflection balance at the same settings.
- **Drives, dynamics, and modulation:** **Tape**, **Outboard Channel**, **Console EQ**, **Console Colour**, **Distortion** (88.2/96 kHz oversampling), **Pitch Shift** (Tight upshifts), **Frequency Shifter** (high rates), **Peak Limiter** (Clipper headroom), **Noise Gate (AI)** (Protect attack), and **LoFi Tape Machine** (rate-normalized hiss) can sound different at the same settings.

Built-in effects add no reported host latency; NAM resampling can still require host latency compensation.

## Performance and stability

- Control snapshots prepare before the first audio block to reduce small-buffer startup spikes, and VST3 flushes subnormal samples during float conversion and bypass.
- Faster cached library startup, smaller macOS binaries (runtime Lanczos tables), no automatic starter-rig generation on fresh installs, support for extensible WAV IRs without a `fact` chunk, and fixes for preset overwrite dialogs and library rescanning.

Bring your own NAM captures and cabinet IRs. Keep external files available when moving projects and presets.

## Platforms and limits

Windows x64, macOS Apple Silicon, and Linux x64 archives contain CLAP and VST3. macOS bundles are ad-hoc signed and require the quarantine clearance described in the manual. Linux uses X11 or XWayland; real-DAW coverage on Linux remains unverified. Automated tests and plugin validators do not establish listening quality or complete DAW compatibility. The standalone app and MPC port are separate work and are not included in this release.

See the [full changelog](https://github.com/Fannon/nam-grid/blob/v0.10.0/CHANGELOG.md) and the [manual](https://fannon.github.io/nam-grid/).
