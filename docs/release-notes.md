# NAM Grid 0.9.0

Blend two cabinet IRs, try new amp-style EQ and modulation voicings, and control several pedals from one MIDI CC. This release also revises much of the effects DSP for clearer pitch shifting, smoother modulation, more useful dynamics, and better-behaved delays and reverbs.

Existing projects, presets, and host automation keep loading. Several effects deliberately sound different at the same settings; compare important saved rigs before replacing your previous version.

## Dual-IR cabinets

Cabinet IR slots can load **IR A** and **IR B** together. **Balance**, **Invert B**, and **Align** (−5 to +5 ms) let you blend microphones and manage phase cancellation. The display overlays both responses and the combined result. IR B supports stereo WAVs, Cabinet and Long IR lengths, live audition, and moved-file relinking. Single-IR rigs only process the loaded IR. Cabinet IR low- and high-cut filters now reach the requested settings after automation.

## New voices and pedal control

- **Guitar EQ:** Blackface, Plexi, and Top Boost tone stacks alongside Active. **Cut EQ** adds 6/12/18/24 dB/oct slopes. **Boost** adds JFET and Rangemaster voices. Parametric EQ's Output trim now affects audio and its response display.
- **Volume Pedal and Wah:** one MIDI CC can drive every matching slot. Volume Pedal's **Invert** switch supports expression-pedal crossfades between parallel lanes. Wah adds direct MIDI CC input and Crybaby/Vox voicings. Host MIDI routing still determines which messages reach the plugin.
- **Auto Swell and Vibrato:** optional **Onset** retriggering responds to fresh attacks during legato playing.
- **Flanger and Uni-Vibe:** Jet +/− exponential sweeps and Shin-ei 68 bulb/photocell movement. **Auto Tremolo** adds Optical, Triangle, and Square waveforms; **Harmonic Tremolo** adds Brownface.
- **Frequency Shifter:** Fine ±20 Hz, Stereo Bipolar, and Fine Bipolar modes. **Pitch Shift:** Tight for shorter grains and Smooth for cleaner polyphonic material; the shifted voice still has grain delay and can smear transients.
- **Airwindows Tape and Console Colour:** new slots use Guitar headroom so guitar-level signals drive the saturation more readily. Older saved rigs open in Studio headroom to preserve their gain staging.

New factory presets accompany the new voices. Modulation previews follow the selected modes; Optical Tremolo explicitly shows its photocell target.

## Sound changes in existing rigs

- **Dynamics and gates:** Smooth, Punch, and Butter Comp have revised detection and recovery; Butter Comp adds Silk/Cream/Snap styles and Speed. Noise Gate closes more predictably. Digital Black Gate is now **Dark Gate**, which deliberately darkens quiet tails before muting them. Outboard Channel compresses more actively at low settings and has revised saturation.
- **Pitch, modulation, and drives:** cubic delay interpolation retains more high end. Pitch Shift and related delays have wider waveform matching and clearer grain interpolation. Wah, Tube Boost, Ring Modulator, Console EQ/Colour, LoFi Tape Machine, and several other effects have revised filtering or saturation. Ring Modulator's oversampling reduces aliasing and increases CPU use.
- **Delays:** Reverse Delay uses overlapping heads; Diffused Delay has a corrected stereo diffuser; Pitch Delay's Reverse length follows Time, and mono Stereo Octaves keeps both voices. Feedback FX Phaser/Sweep/Ring have revised modulation and feedback. Bucket Brigade sustains longer above 65% Feedback and can self-oscillate near maximum. Granular Delay's Density now adds overlapping grains.
- **Reverbs:** Spring has dispersive, modulated tank processing. Room, Hall, Dense Plate, Cloud, Airwindows Plate/Guitar Hall, Shimmer, and several Cosmic Echo styles have revised modulation, damping, decay, or low-frequency behavior. Existing rigs can have different brightness, body, stereo movement, or tail shape.
- **Freeze / Hold:** new material can be re-latched immediately after release, and loop seams adapt to the captured audio. Smart/AI Gate final-gate fades reach silence more smoothly.

These are intentional 0.x sound changes, with existing parameter values and plugin identities preserved. See the changelog for the changes affecting each module. Built-in effects add no reported host latency; NAM resampling can still require compensation.

## Audio performance

Empty grids, parallel routing, active modulation, and several effects use less audio-thread CPU and memory. The optimizations preserve settled audio. Filter also keeps the correct cutoff after a host sample-rate change.

## Editor and library browser

The macOS renderer uses plugin-specific class names to avoid collisions with other iPlug2-based plugins in the same host. The editor releases its backing layer and Metal device correctly when closed, avoiding a resource leak across repeated editor opens.

The editor caches NAM post-EQ, Graphic EQ, and Cabinet IR response curves to reduce redraw work. The Module Browser lists more controls for Noise Gate, Smooth and Punch Compressors, Guitar EQ, and Cut EQ.

Gain-first and compact NAM export names produce more useful searchable gain, make, model, pedal, and cabinet-status tags. Dual exports identify both models. Amp settings and Culture Vulture bias labels are recognized more accurately, while Mesa Rectifier channel labels stay tied to Rectifier captures.

Bring your own NAM captures and cabinet IRs. Keep external files available when moving projects and presets.

## Platforms and limits

Windows x64, macOS Apple Silicon, and Linux x64 archives contain CLAP and VST3. macOS bundles are ad-hoc signed and require the quarantine clearance described in the manual. Linux uses X11 or XWayland; real-DAW coverage on Linux remains unverified. Automated tests and plugin validators do not establish listening quality or complete DAW compatibility. The standalone app and MPC port are separate work and are not included in this release.

See the [full changelog](https://github.com/Fannon/nam-grid/blob/v0.9.0/CHANGELOG.md) and the [manual](https://fannon.github.io/nam-grid/).
