# Changelog

All notable user-facing changes to NAM Grid are documented here, newest first. See [GitHub Releases](https://github.com/Fannon/nam-grid/releases) for downloads.

## [Unreleased]

- Large libraries load and search faster. Opening folders and sorting by gain or IR length stay more responsive while Tone Map analysis is in progress.
- Reduced CPU use across **Cloud**, **Dense Plate**, **Airwindows Plate**, **Airwindows Guitar Hall**, **Galactic Space**, **Room**, **Hall**, **Shimmer**, **Classic Spring**, **Diffused Delay** and **Granulator** without changing the sound or latency of existing rigs.
- Removed offline `*.profile.json` sidecar files and the standalone offline profiler scripts; NAM Grid now measures captures and IRs automatically in the background with a shared on-disk cache.
- Added **Undo / Redo** (`Ctrl/Cmd+Z`, `Ctrl/Cmd+Shift+Z`, `Ctrl/Cmd+Y`, and header Undo/Redo buttons) with coalesced parameter drags, single-step preset/preview/slot edits, and fast glitch-free recall when only parameter values changed.
- Added **external file drag-and-drop** onto grid cards and the editor surface (`.nam`, `.wav` including dual-IR pairs, and `.ngrid` rig presets on Windows and macOS).
- Added **UI scale** (`100–200%`, clamped to fit your display) and **Browser text size** (`Small / Normal / Large / Larger`) dropdowns in **Settings**.
- Upgraded the library browser with **inline EQ-curve sparklines** and **side-by-side gain numbers** (`-42 / -30 / -12 dBFS` THD%) on profiled NAM rows (plus response sparklines and decay times on IR rows), **one-click filter chips** beside the search bar, **custom `#tags`** saved additively in `favorites.json` (editable in Details and searchable via `#tag`, `-#tag`, or `tag:...`), **per-folder item counts**, and a **quick-star button** in the module editor header.
- Added a **2D Tone Map** and **Find Similar** view (via a unified **List | Map** button group) to the library browser for **NAM captures** (**Dark–Bright** vs **Clean–High Gain**, plus Midrange, Compression, and PCA views) and **IR files** (**Dark–Bright** vs **Short–Long**, plus Midrange, Low End, and PCA views), a **Sort dropdown** with **Gain** (NAM) and **Length** (IR) ordering, and fast in-plugin background analysis with a persistent disk cache that also powers sidebar and NAM slot measurement graphs.
- Added **direct plot dragging** on EQ (Parametric, Guitar, Cut, Console, Dynamic, Graphic — plus mouse-wheel Q on bell/dynamic nodes), Compressor/Limiter, Gate, and Drive graphs, with double-click reset to musical defaults and live parameter readouts while dragging.
- Upgraded the **Transient Shaper** preview to run the real `SlotTransientShaper` envelope detector over a plucked note with green boost and amber cut before/after shading.
- Added **`-12 / -6 / 0 dB` scale cues** and **click-to-clear clip indicators** on the main IN/OUT meters (plus `-12 / -6 dB` reference ticks on module level bars).
- Added **Opto Compressor** under Dynamics. Slow program-dependent optical leveling with a wide knee and a two-stage release that remembers sustained passages; Threshold, Attack, Ratio, Release, Makeup, Detector cut and Mix shape it.
- Reduced CPU use in **Stereo Module**, **Punch Compressor**, **Noise Gate**, **Room** and **Hall** without changing their sound.
- **A2 captures** load faster and use less CPU at some uneven buffer sizes. **Spring Reverb** and **Shimmer** also use less CPU, with the same sound and latency.
- **NAM slots** now save 4 MiB each when the capture and session sample rates match. Tone Map scans copy less data, and A2 processing is faster on supported Windows AVX2 systems.
- **Smooth Compressor** holds on to sustained chords a little longer. **Punch Compressor** lets more of a hard pick through above 1 ms while keeping its fastest attack settings intact. **Butter Comp** adds more warmth in Cream and Snap. Existing rigs with these sounds will change slightly at the same settings. Silk keeps its clean sound.
- **Space Tape Echo**, **Hall**, **Parametric EQ** and **Granular Delay** show up to five dials per row. EQ Output and Granular Delay Interval are now on the main page.
- Added **Stereo Module** under Utility / Volume. Widen a mono cab with short reflections in a chosen frequency band while keeping the mono sum intact.
- **Space Tape Echo** adds a **Reverb** header switch (**Spring**, **Plate**, **Hall**, **Space**; starts at **Spring**) for the parallel send. Spring keeps its original tank and tone; Plate uses the Dense Plate engine (2.4 s decay, 20 ms pre-delay, 6500 Hz damping), Hall uses the Hall FDN (3.2 s, 120% size, 25 ms pre-delay, 6000 Hz damping) and Space uses the ambient Space engine (70% Replace, 55% Brightness, 60% Size, 100% Resolution), all with a 120 Hz wet low cut where applicable. Reverb level and pan remain shared. Switching types crossfades over 20 ms, clears the old tail, and starts the next type from silence.
- **Room** and **Hall** now let you shorten the bass decay independently. **Space Tape Echo** can place the echoes and spring separately in stereo. Existing rigs keep their previous decay and pan settings.
- Added the **Passive body** preset to Parametric EQ for a fuller low end with a broad midrange dip.
- **48 kHz A2 and A2 Lite captures** use substantially less CPU on x86-64 with TONE3000’s SIMD engine. Apple Silicon also sees gains at very small buffers, while A2 Lite can use slightly more CPU at larger buffers. Audio comparisons found only small rounding differences in existing rigs.
- Added a **Chords** analyzer mode alongside the **Tuner** (on clean pre-grid input) that identifies played notes and chords via **Auto**, **Arpeggio** (accumulates picked notes), and **Strum** (polyphonic pitch-class analysis with harmonic suppression) modes, with Hold, Clear, live 12-note chroma bars, and recent chord history.

## [0.10.0] - 2026-12-13

Original DSP replacements for the remaining Airwindows effects, broad reverb and delay sonic upgrades, offline NAM/IR capture profiling with upgraded editor displays, expanded factory presets, and startup/audio-thread performance improvements. Existing projects, presets, and host automation keep loading; several effects deliberately sound different at the same settings, as detailed below.

### Original DSP engines and new controls

- **Tape:** replaced with an original magnetic record/playback engine adding **Wow** and **Flutter** controls (both starting at 0%), with a pitch-movement preview in the display, smooth headroom switching, and bypassed oversampling at Mix 0%. Existing rigs keep their saved settings and get a different saturation response, gentler bass emphasis, and more high-frequency roll-off at default Studio settings.
- **Space Reverb** (renamed from **Galactic Space**): replaced with a new ambient stereo reverb engine, added **Ducking** (neutral `0%` on existing rigs), expanded its factory bank to twelve presets, and preserved treble at small Size and low Resolution. Existing rigs get a denser stereo swell whose tail can fade sooner at the same settings; lower **Replace** for a longer wash or raise **Ducking** to let it bloom between phrases.
- **Pedal Plate and Guitar Hall:** replaced with new eight-line stereo Householder engines with pre-decimation filtering at low Resolution and rates above 48 kHz, cubic feedback-tap interpolation, smooth Resolution automation across 100%, in-loop plate diffusion and richer motion on **Pedal Plate**, and a 16-tap stereo early-reflection bank on **Guitar Hall** (higher **Position** gives later, quieter, and darker reflections). Existing rigs can sound smoother, brighter, and fuller behind picked notes and sustained chords.
- **Outboard Channel, Console EQ, Console Colour, LoFi Tape Machine, and Space Tape Echo:** replaced the remaining Airwindows engines with NAM Grid DSP (**Outboard Channel** stereo compressor with post-saturation makeup and clean detector reset at 0%, **Console EQ** smoother cuts, **Console Colour** eight new voicings with Mix 0% oversampling bypass, and smoother saturation on LoFi Tape Machine and Space Tape Echo). Existing rigs load with the same controls and can sound different (and louder on Outboard Channel) at the same settings.
- **Pedal Drive and Rotary:** **Pedal Drive** adds **Level match** (dB-linear) to tame volume jumps across styles and Drive; **Rotary** adds **Wet output** to set rotor loudness independently of Drive and Mix. Both factory banks have been retuned; existing rigs load with neutral values for both controls.

### Reverb, delay, and DSP sound improvements

- **Spring Reverb:** Dispersive mode now uses four coupled staggered springs, an earlier bright splash with less midrange slap before the main chirp, and high-shelf damping; Classic mode preserves upper harmonics through cubic dispersion reads, and switching tanks fades smoothly. Existing rigs can sound denser and brighter.
- **Room and Hall:** use less CPU and keep more high-end detail in small spaces and long decays. Existing rigs may sound brighter as notes fade.
- **Dense Plate and Cloud:** retain more high harmonics as tails fade, especially at small Size and higher Modulation.
- **Shimmer:** uses less CPU and reduces foldback aliasing at large upward shifts (above +12 semitones).
- **Diffused Delay:** retains more pick detail through bright repeats, especially at short Time or high Modulation.
- **Tape Echo, Multi-head Tape, and Space Tape Echo:** keep repeats moving forward through large Time or synced tempo jumps, with gentler pitch bends and longer glides on fast Time automation.
- **Analog Echo and Bucket Brigade:** Analog Echo filters before the moving delay tap to reduce high-frequency artifacts during fast Time sweeps; Bucket Brigade filters treble before its compander so bright transients are less likely to duck lower notes (repeats in existing rigs can sound slightly darker).
- **Pitch Delay:** keeps more pick attack and high harmonics in the lower voice of Stereo Octaves.
- **Pitch Shift, Distortion, Frequency Shifter, Mono Octaver, Peak Limiter, Noise Gate (AI), and LoFi Tape Machine:**
  - **Pitch Shift:** Tight mode uses longer overlaps for upward shifts so large upward intervals stay steadier on held notes and chords (with slightly more wet delay at high settings).
  - **Distortion, Tape, and Console Colour:** oversample more at 88.2 and 96 kHz for less digital grit on bright, driven settings (with higher CPU cost and a different phase response at those rates).
  - **Frequency Shifter:** better opposite-sideband rejection on low notes at high sample rates.
  - **Mono Octaver:** keeps generating a centered sub when stereo polarity or phase cancels the input sum.
  - **Peak Limiter:** Clipper mode leaves more room for intersample peaks (fast, hot transients can sound slightly quieter in existing rigs).
  - **Noise Gate (AI):** preserves more pick attack on quiet notes with Protect attack enabled (which can also pass slightly more abrupt noise).
  - **LoFi Tape Machine:** normalizes hiss across sample rates (hiss is quieter at 96/192 kHz in existing rigs to match 48 kHz).

### Capture profiles, visualizations, and UI

- **NAM and IR capture profiles:** added a standalone offline profiler and linked generated profiles to repository JSON Schemas. The browser sidebar plots measured frequency response, fixed-scale Gain (`-12` to `+36 dB`) and THD (`0–100%`) dynamics curves, pick-strength distortion, hover ratings (gain, pick response, compression, tone, midrange), embedded NAM credits, and optional sidecar PNG artwork (shared across identical library copies), plus IR frequency response and energy decay curves.
- **NAM slot editor display:** Post-EQ renders in pink over the orange live output spectrum. When a `.profile.json` sidecar is present, the left panel overlays live driven input (`Input` knob + recent playing range) on Gain and THD curves while the right panel outlines the capture's frequency profile as a subtle shaded backdrop behind the spectrum and Post-EQ.
- **Module visualizations and controls:** upgraded calibrated displays across **Tape**, **Console Colour**, **Pedal Drive**, **Console EQ**, **Butter Comp**, **Transient Shaper**, **Multiband Dynamics**, **Peak Limiter** (full-panel history with ceiling-over strip), **Rotary**, **Granular Delay**, **Wah**, **Volume Pedal**, **Pedal Plate**, **Guitar Hall**, **Space Reverb**, **Stereo Doubler**, **Uni-Vibe**, and **Ring Modulator**. Standardized reverb and delay knob layouts to end with **Mix** with **Output** beside it where available.
- **IR slots:** added A/B selectors with load indicators, automatic Cabinet vs Long IR length detection on load (shown on the slot badge; existing rigs keep saved settings), and support for `WAVE_FORMAT_EXTENSIBLE` PCM WAVs without a `fact` chunk.
- **Library browser and dialogs:** tightened margins and pane spacing across Browser, Modulation, and Settings pages; added double-click folder collapse/expand; fixed stacked overwrite-confirmation dialogs when saving module presets; allowed rescanning to reload returned files; preserved other folder types when editing one folder list; and skipped generating starter rigs on fresh installs (retaining existing user libraries).
- **Factory presets:** expanded and retuned factory banks across modules (most modules now include at least eight starting points), rebalanced eight **Spring Reverb** and **Pedal Plate** recipes for the fuller wet tails, tuned Auto Swell and Filter recipes, and left more headroom in Parametric EQ's **Resonant synth band** and Boost's **Mid push**.

### Performance and stability

- **Audio-thread and startup performance:** prepared rig control snapshots before the first audio block (reducing small-buffer startup spikes), flushed subnormal samples in VST3 float conversion and bypass, reduced audio-thread cost in Dispersive Spring, Shimmer, Room, Hall, and Apple-silicon Smart Gate, prewarm-cleared linear NAM models, sped up cached library startup, and reduced macOS plugin binary size by generating Lanczos resampler tables at runtime.

## [0.9.0] - 2026-12-03

Dual-IR cabinet blending, new EQ and modulation voicings, expression-pedal control, and extensive DSP revisions. Existing projects, presets and automation keep loading; several effects deliberately sound different at the same settings, as detailed below.

### New voicings and pedal control

- **Flanger, Uni-Vibe, Auto Tremolo, Harmonic Tremolo, Frequency Shifter, Vibrato, Ring Modulator, and Pitch Shift:**
  - **Flanger:** added **Jet +** and **Jet -** header modes that sweep exponentially down to `0.15 ms` with decoupled positive/negative feedback polarity and independent wet tone darkening, alongside **Classic** (bit-identical default) plus two new presets.
  - **Uni-Vibe:** added a **Shin-ei 68** header voicing with asymmetric 1968 pole ratios and incandescent bulb / CdS photocell slew alongside **Classic** (bit-identical default) plus a **Shin-ei 68 chorus** preset.
  - **Auto Tremolo:** added constant-rate **Optical**, **Triangle**, and **Square** (smooth-edged chopper) header modes without **Auto**'s envelope speed-up, plus two new presets.
  - **Harmonic Tremolo:** added a **Brownface** header voicing using 2-pole phase-shifting RC filters for a sweeping crossover notch alongside **Classic** (bit-identical default) plus a **Brownface 6G9 swirl** preset.
  - **Frequency Shifter:** added **Fine 20 Hz** (±20 Hz fine range), **Stereo Bipolar** (+Hz left, −Hz right), and **Fine Bipolar** header modes alongside **Wide** (bit-identical default) plus a **Subtle stereo detune** preset.
  - **Vibrato:** added an **Onset** retrigger header mode with a ~120 Hz detector high-pass filter and smooth Rise reset on fresh legato attacks alongside **Gate** (bit-identical default) plus a **Legato rise shimmer** preset.
  - **Ring Modulator:** upgraded modulation to causal halfband IIR oversampling (4× at 44.1/48 kHz, 2× at 88.2/96 kHz, with a phase-aligned dry reference for partial Mix and exact dry at Mix 0%) and band-limited PolyBLAMP Triangle / PolyBLEP Square carriers, substantially reducing inharmonic aliasing on existing Ring Modulator rigs at moderate/high carrier frequencies.
  - **Pitch Shift:** added **Tight** (shorter grain window that defers splices across pick transients) and **Smooth** (longer polyphonic overlap window for cleaner chords) header modes alongside **Classic** (bit-identical default) plus two new presets.
- **Volume Pedal, Wah, and Auto Swell:**
  - **Volume Pedal:** MIDI CC messages now broadcast to all matching slots (CLAP and VST3), and a new **Invert** header toggle reverses heel/toe travel so a single expression pedal can crossfade parallel A/B lanes (plus an **Inverted crossfade** preset).
  - **Wah:** added direct **MIDI CC** input (default Off, sharing broadcast CCs with Volume Pedal) and **Crybaby** and **Vox** header voicings with high-pass-biased rolloff, position-dependent Q, and 10 ms voicing crossfades alongside **Classic** (plus **Crybaby expression** and **Vox vintage sweep** presets).
  - **Auto Swell:** added **Onset** retrigger mode in the header with a ~120 Hz detector high-pass filter (ignoring 50/60 Hz hum and palm thumps) and onset-ratio re-swelling for legato chords (plus a **Legato chord retrigger** preset); **Gate** mode remains the default and preserves existing rigs bit-identically.
- **Guitar EQ, Cut EQ, Boost, and Parametric EQ:**
  - **Guitar EQ:** added **Blackface**, **Plexi**, and **Top Boost** passive amp tone-stack voicings alongside **Active** (which preserves existing rigs bit-identically), with interactive Bass/Mid/Treble response, noon loudness normalization, Mid freq register scaling, and matching EQ response display plus three starting presets.
  - **Cut EQ:** added selectable **6 / 12 / 18 / 24 dB/oct** Butterworth roll-off slopes in the header (defaulting to **12 dB/oct** to preserve existing rigs bit-identically) plus a **Steep metal cuts** preset.
  - **Boost:** added **JFET** (warm asymmetric preamp saturation and subtle sheen) and **Rangemaster** (420 Hz low roll-off, 2.4 kHz upper-mid lift, and touch-sensitive germanium grit) voicings alongside **Clean**, using zero-latency minimum-phase oversampling (4× below 88.2 kHz, 2× below 176.4 kHz) and live transfer/EQ visualization plus two new presets.
  - **Parametric EQ:** wired the **Output** level trim (-24 to +12 dB, default 0 dB) into audio processing, the EQ response curve, and a dedicated **Output** detail page.

### Sound changes and DSP fixes

- **Airwindows Tape, Console Colour, Outboard Channel, Bucket Brigade, Dual Delay, Granular Delay, and Cosmic Echo:**
  - **Airwindows Tape & Console Colour:** added a **Headroom** header toggle (**Studio** / **Guitar**, defaulting to **Guitar** on new slots while older saved rigs load in **Studio** to preserve existing tone); **Guitar** applies +12 dB pre-drive and −12 dB post-trim so instrument-level guitar reaches musical tape and console saturation near bypass loudness. Console Colour also interpolates its convolution taps fractionally at non-44.1 kHz sample rates (48/96/192 kHz) for smoother frequency response across rates.
  - **Outboard Channel:** replaced the dead `0–35%` compression zone with a responsive `H^1.8` drive curve, stereo-linked the compressor detector so asymmetric signals keep a centered stereo image, and upgraded **Saturate** to a 2× oversampled, loudness-compensated Spiral stage (0% bypasses bit-identically). Existing Outboard Channel rigs compress more actively at low Compress settings and stay steadier in loudness as Saturate changes.
  - **Bucket Brigade:** extended the top of the **Feedback** range (above 65%, up to 1.22 loop gain at 82%) for warm, saturation-bounded analog self-oscillation, and added subtle quadrature stereo modulation in stereo slots. Existing Bucket Brigade rigs at Feedback above 65% sustain longer and self-oscillate near maximum.
  - **Dual Delay:** wired the **Modulation** dial (default 0% on new slots) for subtle independent stereo pitch motion and added a ~70 Hz feedback high-pass filter so high-feedback tails stay clear without thinning the first repeat.
  - **Granular Delay:** **Density** now layers 2 up to 6 overlapping, constant-power-normalized Hann grains at the true **Grain** window length instead of shortening two grains. Existing Granular Delay rigs sound denser and smoother at moderate to high Density.
  - **Cosmic Echo (Aurora Hall, Velvet Chamber, Solstice Hall, Sunken Cathedral):** added per-line FDN decay normalization for even tail decay across all delay lines, and moved the low-end cut to a single 60 Hz input high-pass with a normalized 20 Hz loop DC blocker so long reverb tails retain guitar body. Existing rigs using these four Cosmic Echo styles sound fuller in the low end with smoother decay.
- **Pitch Shift, Wah, Tube Boost, Analog/Tape/Multi-head Delays, Console Colour, Shimmer, Chorus, and Uni-Vibe:**
  - **Pitch Shift (and Pitch Delay Forward / Granular Delay Shimmer):** widened the shared waveform matcher to cover low-E and Drop-B guitar fundamentals (16 ms search radius), upgraded grain interpolation to cubic, and decoupled Pitch Shift's anti-aliasing pre-filtering from its post-shift High cut control so pitched notes keep clearer highs without double-filtering at High cut.
  - **Wah:** tightened Position smoothing to 5 ms for snappier pedal feel and added subtle ADAA1 inductor warmth on loud resonant peaks.
  - **Tube Boost:** added level-following grid-bias shift at positive Bias so high-Drive settings keep asymmetric even-harmonic tube compression instead of squaring off symmetrically.
  - **Analog Echo, Tape Echo, and Multi-head Tape:** moved the low-end high-pass filter into the feedback loop and upgraded feedback saturation to first-order ADAA `tanh`, preventing sub-bass repeat mud and high-Character aliasing.
  - **Console Colour:** clamped its post-stage rectifier at `pi/2` so hot inputs saturate cleanly instead of folding back.
  - **Shimmer Reverb:** skipped the unused right reverb tank in mono slots (cutting mono CPU cost roughly in half) and smoothed gain compensation updates inside the tank.
  - **Chorus and Uni-Vibe insertion defaults:** new Chorus insertions now start at 11 ms Base delay (previously 18 ms) and new Uni-Vibe insertions start at 100% Mix for full notch depth; existing saved rigs keep their settings.
- **Dark Gate** (formerly Digital Black Gate) now softens hiss on quiet tails: strong picks stay bright, while quiet decays lose treble before fading to silence. This deliberately darkens quiet harmonics along with hiss; use Noise Gate for conventional gating or Smart Gate for learned cleanup. Threshold, Hold, Mix and Output keep their saved values. The previous mode selector is retired, and existing rigs now have darker tails and different recovery timing. Two starting presets cover full and partial hush.
- **Reverse Delay, Spring Reverb, Room / Hall / Dense Plate / Cloud Reverbs, Pitch Delay, and LoFi Tape Machine:** replaced Reverse Delay's hard periodic window transitions with continuous 50%-overlapped Hann-windowed reverse heads and a 70 Hz feedback high-pass filter; upgraded Spring Reverb with nested fractional Thiran allpass dispersion across sample rates, in-loop image filtering, subtle tank modulation, stereo cross-coupling, ADAA drive saturation, and **Dispersive** as the new-slot default tank; made Plate and Cloud damping in-loop and independent of Size, gave Hall warmer low-frequency decay than Room, and kept reverb early reflections crisp before damping; compensated Pitch Delay's Forward shifter feed timing so shifted notes align with direct repeats; lowered LoFi Tape Machine's static delay offset and made Wear dropouts frequency-selective. Existing rigs using these effects keep their parameter values and saved state while gaining smoother, better-calibrated sound.
- **Modulated delays, choruses, and Utility time alignment:** upgraded modulated and fractional delay taps (Digital/Analog/Tape Echo, Space Tape Echo, Bucket Brigade, Pitch Delay, Diffused/Multi-head/Dual Delay, Chorus, Juno Chorus, Flanger, Vibrato, Shimmer, Frequency Shifter, LoFi Tape, and Utility Skew/Fine delay) from linear to cubic interpolation (`ReadCubic` / causal cubic Lagrange) so moving and sub-sample delays retain top-end sparkle instead of rolling off highs at half-sample offsets. Existing modulated delay, chorus, and Utility-aligned rigs sound slightly brighter and clearer.
- **Parametric EQ:** migrated the Bell and Notch filters to per-sample trapezoidal state-variable (TPT SVF) filtering for smooth, click-free fast sweeps even at `Q = 20`.
- **Dynamic EQ:** added **Low shelf** and **High shelf** shapes in the header selector alongside **Bell** (plus **Palm-mute low shelf** and **Cab fizz high shelf** factory presets) and replaced the sharp threshold corner with a 6 dB soft knee for gentler transitions around Threshold. Existing Bell rigs compress slightly more smoothly near Threshold while keeping the same response well above Threshold.
- **Console EQ:** added a header **Bass range** selector opening new slots in **Classic** (`Bass corner` 30–1600 Hz, default 120 Hz) while loading earlier projects safely in **Original** (300–16000 Hz), clamped `bassHz <= trebleHz` to prevent Mid phase inversion, smoothed `Low cut` and corner updates, and added 2× halfband oversampling below 88.2 kHz to reduce aliasing from boosted harmonic bands. Existing boosted Console EQ rigs below 88.2 kHz sound cleaner, and the Fat and Lean for the mix presets now use the Classic bass range.
- **Smooth Compressor, Punch Compressor, and Noise Gate:** gave Smooth Compressor a stereo-linked 15 ms RMS optical detector with dual-stage release and 12 dB/oct Detector cut; gave Punch Compressor a 4 ms peak-hold detector with program-adaptive snappy release to stop low-E ripple; added a 100 Hz–5 kHz sidechain bandpass filter, linear Attack timing, constant-dB/s Release and true zero mute at 80 dB to Noise Gate. Existing rigs using these modules sound smoother, track guitar timing more accurately and chatter less at the same settings.
- **Graphic EQ and Dynamic EQ:** deep cuts keep their intended bandwidth. Adjacent Graphic EQ cuts now form a broad scoop, and equal boosts/cuts have matching widths. Dynamic EQ uses a separate audio bell so reduction does not change its detector tuning; its readout now shows actual attenuation at partial Mix. Both response displays follow the digital filters at the current sample rate. New Broad mid scoop and Broad low-mid control presets demonstrate the changes. Existing rigs with cuts sound broader, and Graphic EQ boosts are more focused at the same settings.

- **Peak Limiter, Mono Octaver, Rotary, Stereo Doubler, Freeze / Hold, Stutter, Bitcrusher and Filter** have revised DSP. Existing rigs sound different at the same settings. Peak Limiter gains oversampled Limiter/Clipper modes and steadier low-note recovery. Octaver keeps high notes tracking and clears DC when muted. Rotary has shorter Doppler motion, independent horn/drum inertia and directional brightness. Doubler uses shorter asymmetric delays with waveform matching. Freeze adds smoother pad fades and low-cut/smearing. Stutter loops at full Gate length without dipping and refreshes slices on cycle boundaries. Bitcrusher adds Drive and Companded/Vintage DAC modes for low-bit guitar sustain. Filter has a linked stereo envelope, smoother sweeps and new Ladder, Notch and Formant modes. Clipper uses one curve with clipping metering, Rotary uses a power-complementary crossover, Doubler timing follows Delay continuously, and near-full Stutter gates use a single moving read position.

- **Butter Comp** now catches individual picks and recovers between chords. Existing rigs open in the clean, stereo-linked **Silk** style, with less idle hiss at high Compress settings. Choose **Cream** for extra warmth or **Snap** for tighter picking. The new **Speed** dial adjusts attack and recovery together. Fixed-reference makeup preserves compression on sustained chords. Four factory presets cover clean leveling, warm sustain, tight rhythm and parallel thickness.
- **Feedback FX Delay:** fixed Phaser's Resonance control so raising Resonance adds real allpass feedback and preserves deep notches instead of turning the effect into a flat allpass; replaced Sweep's non-resonant filter difference with a resonant state-variable bandpass (`180–6620 Hz`); added quadrature stereo modulation to Ring mode. Updated the Feedback FX frequency response display to match. Existing Sweep, Phaser, and Ring rigs sound more resonant and animated at the same settings.
- **Pitch Delay:** Reverse mode now scales grain length with Delay Time (60–1000 ms) instead of stuttering in fixed 60 ms fragments, and Stereo Octaves sums both octave-up and octave-down voices in mono slots instead of dropping the downward octave. Existing Reverse and mono Stereo Octaves rigs sound different at the same settings.
- **Diffused Delay:** fixed the stereo diffuser rotation angles (`±45°` instead of `±90°` channel swapping), rounded diffuser lengths to whole samples to avoid cumulative high-frequency dulling, switched intermediate Diffusion output blending to equal-power while keeping the feedback return strictly contractive, and added a 60 Hz feedback high-pass filter. Existing Diffused Delay rigs sound brighter, smoother in stereo, and cleaner in the low end.
- **Room, Dense Plate, Cloud, and Hall Reverbs:** migrated reverb modulation to continuous fractional tap offsets so turning up Modulation produces smooth pitch chorusing instead of periodic 40 ms comb-filter dips, and modulated all eight FDN lines in Room and Hall at distinct rates. Replaced Cloud's duplicate late-allpass lengths with ten distinct prime-spaced pairs to reduce metallic coloration. Existing modulated reverb and Cloud rigs sound lusher and smoother.
- **Airwindows Plate and Airwindows Guitar Hall:** applied the same fractional Bezier sample-rate scaling used by Galactic Space so 44.1–192 kHz sessions share consistent tank timing and Resolution responds smoothly at 48 kHz (removing the 55–100% dead zone); added a 5 Hz DC blocker to Airwindows Guitar Hall to remove the positive DC offset from its feedback loop. Existing 48/96/192 kHz AirPlate and AirHall rigs sound closer to 44.1 kHz, with cleaner headroom on Guitar Hall.
- **Phaser, Stereo Doubler, Spring Reverb, Frequency Shifter, and Auto Swell:** linearly interpolated Phaser's 16-sample allpass coefficient updates to remove fast-sweep zipper noise; smoothed Stereo Doubler's 20 kHz High Cut boundary and Spring Reverb's 0→1 sample predelay boundary; added periodic oscillator renormalization to Frequency Shifter; added a 2 ms de-click onset fade to Auto Swell when Rise Curve is below 1; snapped Boost, Tube Boost, and Filter smoothers at steady state.
- **LoFi Tape Machine:** clamped Drive saturation at Spiral's peak with square-root makeup gain so high Drive saturates monotonically without wavefolding or large loudness jumps. Existing rigs with LoFi Drive above 0 dB sound cleaner and closer to bypass level.
- **Freeze / Hold:** kept the history buffer recording while held so releasing Hold and strumming a new chord re-latches immediately, and switched the loop seam to a correlation-adaptive crossfade that avoids volume dips on complex chords without pulsing on sustained notes.
- **Noise Gate (Smart) and Noise Gate (AI):** changed the shared final gate's closing taper from linear amplitude to a smooth cubic curve that reaches exact zero over Gate release without an abrupt end-of-tail drop-off.

### Cabinet IR

- **Dual-IR blending:** Cabinet IR slots can now optionally load a second impulse response (**IR B**) alongside **IR A**, with **Balance** (0–100%), click-free **Invert B** polarity flip, and zero-latency sub-millisecond fractional **Align** (-5 to +5 ms); the dual-IR controls stay dimmed until both IR A and IR B are loaded. IR B supports mono/stereo WAVs, Cabinet and Long IR lengths, library browsing with live audition, folder stepping, moved-file hash relinking, and `.ngrid` preset/project persistence. The Cabinet display now overlays the frequency response (including 12 dB/oct Low/High cut, Balance-weighted raw A/B curves, phase-cancellation shading, a compact legend, and hover frequency/dB readout) over the live output spectrum, while Long IR shows the time-domain envelope with time marks and hover time readout. Existing single-IR rigs keep bit-identical audio and zero extra CPU or memory cost when IR B is empty.

### Library browser

- Gain-first NAM exports now show searchable gain, make, model, and pedal tags, including both models in a dual rig. Compact DI names can identify cabinet-free captures. The browser also recognises more amp settings and Culture Vulture bias settings and keeps Mesa Rectifier channel labels tied to Rectifier captures.

### Editor

- Isolated the macOS Metal renderer’s Objective-C class names per plugin format to avoid collisions when other iPlug2-based plugins share the host process.
- Fixed a macOS editor resource leak when repeatedly opening and closing the plugin window.
- Modulation previews now follow Jet Flanger, Shin-ei 68, Tremolo waveform and Bipolar Frequency Shifter modes. Optical Tremolo shows its photocell target explicitly.
- The editor caches NAM post-EQ, Graphic EQ, and Cabinet/Dual-IR response curves to reduce redraw work. The Module Browser lists the additional controls for Noise Gate, Smooth and Punch Compressors, Guitar EQ, and Cut EQ.

### Audio and performance

- Reduced audio-thread CPU and memory use for empty grids, parallel routing, active modulation, and several built-in effects, including Crybaby and Vox Wah, Stereo Doubler, Dark Gate, and Granular Delay. These optimizations preserve settled audio.
- Cabinet IR low- and high-cut filters now reach the requested settings when smoothing ends between coefficient updates. Filter keeps the correct cutoff after a host sample-rate change.

## [0.8.1] - 2026-11-26

### Cosmic Echo

- Solstice Hall fills in sooner behind the pick. Existing rigs get a stronger early wash and a longer decay at the same settings.
- Binary Bloom keeps its first reflections steadier as Density rises. Existing high-Density settings can sound up to 3 dB louder on the wet path. The **Chord bloom** factory preset now uses a lower Mix to keep a similar wet/dry balance.
- Eight factory presets add a close studio room, rhythm and lead halls, bright and dark ambient washes, and the **Deep field** Binary Bloom preset.

### Sound changes and DSP fixes

- **Transient Shaper:** negative Attack and Sustain cuts now engage with the same fast gain-attack time as boosts instead of lagging behind on the slower release time. Existing rigs with negative Attack or Sustain cut more tightly.
- **Airwindows Guitar Hall:** fixed a right-channel delay-line counter bug that previously muted one of the six feedback paths. Tails are fuller and decay more evenly across left and right at the same Sustain setting.
- **Noise Gate, Smooth Compressor, Punch Compressor, and Auto Swell:** detectors are now stereo-linked across left and right so asymmetric stereo signals keep their stereo image instead of shifting balance. Mono and centered stereo rigs are unchanged.
- **Galactic Space and Console Colour:** scaled Galactic Space's predelay, drift, low-pass filter, and undersampling clock and Console Colour's sag integrator for 96/192 kHz so high-rate projects match 44.1/48 kHz decay, level, and dynamics.
- **Juno Chorus and Pedal Drive:** jumping between Juno Chorus modes crossfades directly to the target mode without sweeping through intermediate modes. Automating Character on Pedal Drive's asymmetric biased voices (Cascaded Preamp, Transparent OD, Vintage Fuzz, Bender Fuzz) no longer produces DC steps.
- **Smoother transitions and faster bypassed reverb drain:** removed subtle clicks across Tube Boost's 20 kHz High Cut, Room/Plate/Cloud/Hall/Air Plate low-cut and predelay zero endpoints, Vibrato Rise tail drop-off, Reverse Delay window ends, Diffused Delay modulation (while keeping tap crossfades for base Time jumps), and upward Pitch Shift jumps. Bypassed Room, Plate, Cloud, Hall, Spring, and Shimmer reverbs with Trails off now ramp feedback down and suspend in a few seconds instead of ringing silently for up to a minute.

### Audio and performance

- Preset switches preserve the outgoing rig's gain through the fade and keep its DC filter history continuous. A Volume Pedal clears its latched MIDI position when you change rigs or the host resets. Smart Gate keeps newly learned profiles pending for the host across a reset.
- Reduced audio processing overhead and memory use in several effects, including Cosmic Echo, Granulator, and the pitch-based delays. ARM64 builds also accelerate AI Gate and Smart Gate processing. Pitch Shift, Pitch Delay, Granular Delay, and Granulator can choose or blend grains slightly differently at the same settings.
- Faster preparation for some rigs with Linear NAM captures or cabinet IRs. Recurrent NAM models retain their existing warm-up behavior.
- Effects recover more reliably from invalid audio or control values. Outboard Channel and Butter Comp recover after sustained DC, and short Stutter fades stay stable at low sample rates.

### Editor and library

- Library search and scanning do less work, and the browser and settings redraw less while idle. Cabinet IR response plots load without reopening the WAV on the editor thread and refresh when the host sample rate changes.
- Escape closes the live preset search. Fixed module control hitboxes, Windows handling of non-ASCII file extensions, and Linux folder selection and editor closing.
- Library scans preserve match-all `.ignore` rules and keep large favorites files readable.

## [0.8.0] - 2026-11-24

Six new delays, an experimental Granulator and a MIDI-controllable Volume Pedal expand the grid. Bring your own NAM captures and cabinet IRs. Existing projects, presets and automation keep loading. Some effects sound different at the same settings, as described below.

### New modules and sounds

- **Six delays:** Space Tape Echo pairs three moving tape heads with a spring reverb and can run into self-oscillation at high Feedback. Bucket Brigade covers dark, clear, driven and modulated analog repeats. Pitch Delay shifts echoes up or down and can reverse them. Feedback FX Delay filters or modulates the repeats. Pattern Delay gives you four taps with editable time, level and pan. Granular Delay scatters, reverses or stutters fragments, and its **Shimmer** mode adds an octave to each repeat. All six have factory presets and support tempo sync and Trails.
- **Granulator (experimental):** replay the last four seconds of your playing as overlapping grains. Cloud, Haze, Shimmer, Tunnel, Mosaic, Reverse, Blocks, Interrupt and Arp cover textures from softly layered chords to octave and fifth patterns. **Freeze** holds the buffer while you play over it. Pick Burst launches three grains on each pick attack, and tempo sync sets the grain spacing in any mode. The wet path adds no reported host latency.
- **Volume Pedal:** play Position with host automation or a MIDI expression pedal. CLAP can listen to a MIDI CC directly, with CC 11 (Expression) as the default. In VST3, map the CC to Position in your host. Curve sets the taper, Heel level and Toe level set the range, and Smoothing evens out pedal steps.
- **Digital Delay:** Clean, Rack and Lo-fi voices add a choice of clean, 12-bit and 8-bit repeats. Modulation adds stereo chorus inside the feedback loop. Older rigs load as Clean with modulation off. Automation of the previously unused Delay Modulation parameter now controls it.
- **Cosmic Echo:** Velvet Chamber adds close reflections, Solstice Hall leaves room for the pick, and Sunken Cathedral opens into a long bloom. Time sets room size in these styles. The response display expands for long tails and late repeats.
- **Filter and Ring Modulator:** Filter gains Sensitivity, Decay, Down sweep, Output and Mix for more control over its envelope. Ring Modulator gains a tempo-syncable carrier LFO with up to two octaves of Sweep and an Output knob. Saved Ring Modulator rigs keep a steady carrier.

### Sound changes in existing rigs

- **Shimmer Reverb:** pitch shifts now recirculate through the tail. Octaves build more clearly, spread slightly around their pitch and taper at higher layers. At the same settings, the wet sound is louder and more prominent and long tails decay closer to their displayed time. Lower Amount or Mix for a subtler sound. Dense settings use more CPU than before. **Density** trades a clear staircase of octaves for a diffuse wash, and **Bloom** lets the reverb swell in behind a note. Freeze moves to the module header.
- **Dense Plate:** the wash fills in sooner, with fewer distinct early reflections.
- **Cloud:** the wet wash is about 6 dB louder at the same Mix, closer to Plate and Hall.
- **Console EQ:** band gain in dB now reflects the change on normal playing, with broad Bass and Treble shelves at the labeled frequencies. The same settings give a different EQ curve. The default Bass frequency reaches guitar lows, and boosted Mid and Treble bands produce less aliasing.
- **Filter:** existing Band-pass rigs with Resonance above 1 can be considerably louder. Low-pass and High-pass retain their previous response at their saved settings.

### Factory presets and library

- Factory content now installs **Empty** and **Drive Examples** and creates a folder for your own NAM captures. Previously installed captures and rigs stay in your library.
- Module presets are level-matched more closely to their insertion sound. New insertions of Wah, Stereo Doubler, Ring Modulator and Smooth Compressor start closer to bypass level. Saved rigs keep their settings.
- Every delay has four to ten starting presets. Look for **Descending fourths**, **Lo-fi echoes** or **Quarter-note reverse swells**. Diffused Delay's **Oil can echo** replaces **Soft echo clusters**. Digital Delay's **Triplet ping-pong** and **Ducked dotted eighth** were retired. Saved rigs keep those sounds.
- More starting points include **Slow octave bloom**, **Bright octave stack**, **Low fifth swell**, **Warm tank slap**, **Percussion mist**, **Wide synth bed**, **Parallel keys**, **Shorten the room** and **Fifth underneath**.
- Outboard Channel adds **Tight rhythm bus**, **Clean parallel glue** and **Pushed lead**. Console EQ, Ring Modulator, Filter, Room, Vibrato, Rotary, Stereo Doubler and Stutter also get new factory presets.

### Editor and fixes

- Click a slot ID such as **A1** or **Pre1** on the grid card or the module header to bypass or enable the module. Filled IDs run. Outlined, dimmed IDs are bypassed.
- The tuner holds a steadier reading through brief pitch jumps and dropouts. Its history fills the display and zooms to ±15 cents for fine tuning.
- Delay displays show tap timing, pitch, spring and tape levels, or the fragments that return. Drag Pattern Delay taps to set time and level, then select a tap to set pan. Time-based plots show reference marks from 10 ms to 40 s and read out the exact time under the pointer.
- Pitch Delay now fades smoothly when Interval crosses unison, clears old repeats when switching modes after silence, and applies stereo Detune to reversed repeats at full Shift blend. Feedback FX Delay shows Resonance in Sweep and Phaser.
- Knob titles show their tooltips on hover. Freeze / Hold moves Hold into the header. Signal Monitor has a continuous RMS fill, and waveform and reverb outlines draw smoothly at fractional zoom.
- Turning knobs and running automation redraw the affected module with less editor work. Controls outside modules use neutral white highlights, with green reserved for the tuner's in-tune indication.
- The website has a shorter introduction, direct downloads for each platform and full-size screenshots.

## [0.7.0] - 2026-11-15

### New modules and sounds

- **Pedal Distortion:** a new Distortion module for distortion pedals, with six voices: **Classic Dist** (bright and scooped, for punk, grunge and classic rock), **Raw Dist** (raspy op-amp grit that keeps its bass at low Gain and thins out as Gain rises), **British Crunch** and **Hot Lead** (amp-in-a-box crunch and hot-rodded lead), **Metal Stack** (high-gain metal with a scooped voicing) and **Chainsaw** (the Swedish death-metal sound with every knob at maximum). The raspy voices keep their even harmonics on loud notes instead of turning hollow. Bass, Mid with a sweepable Mid freq, and Treble shape the result after the clipping; Tight moves the bass cut before it. Gain 50% stays near bypass loudness, and five presets cover classic rock, British crunch, scooped metal, singing lead and raw garage grit. No latency is added.
- **Four new Pedal Drive fuzzes:** **Bender Fuzz**, a raspier, more cutting three-stage fuzz than Vintage Fuzz; **Octave Fuzz**, which adds a ringing octave up to single-note leads; **Gated Fuzz**, a velcro-like fuzz whose notes sputter and cut off as they decay, with silent pauses; and **Sub Fuzz**, an octave divider into fuzz for a synth-like note one octave down. Character becomes Bias, Octave, Gate and Sub. Existing voices keep their settings; see Sound and performance below for what changed in them.
- **Three new Distortion styles:** **Overdrive** (never fully flat, so it keeps picking dynamics at high Drive), **Half-wave** (gated, buzzing fuzz) and **Sine fold** (smooth, synth-like folding). Existing styles are unchanged.
- **Experimental Noise Gate (AI):** automatic band-by-band hum and hiss reduction with no threshold or Learn step, starting at 24 dB Reduction. Sensitivity balances cleanup with quiet notes, and Protect attack trades clearer picks against passing sudden noise. Find it under **Gate**. An optional final gate, the same as Smart Gate's, listens to the cleaned signal and can silence what is left in pauses; it starts Off. Quiet picking and decays can still be attenuated; Smart Gate remains recommended for gentle note preservation. No latency is added.

### Sound and performance

- **Lower Apple Silicon CPU use** for Tube Boost, driven LoFi Tape Machine, Console Colour and Airwindows Tape, including their aligned dry/wet filters. Filter sums use NEON more efficiently; output changes only by floating-point roundoff, with no added latency.

- **Pedal Drive: cleaner high notes at high Drive.** Every voice now antialiases its clipping. On a hard-driven high lead note, the inharmonic fizz under the note drops by about 20 to 30 dB. Existing rigs keep their settings and their sound: level, compression and tone of the ten existing voices stay within about 0.3 dB, and Rodent is unchanged.
- **Pedal Drive: Treble Drive and Vintage Fuzz stay asymmetric when hit hard.** Loud notes and high Drive used to square these two voices up into a symmetric fuzz. Their bias now follows the playing level, so the even harmonics behind their asymmetric character stay in place when you dig in. Quiet and medium playing sounds as before, and level is unchanged.
- **Pedal Drive and Distortion use about a quarter to a third less CPU.** Their oversampling filters were replaced with much cheaper ones. Fully wet sounds are unchanged, and parallel blends at partial Mix stay within about half a decibel of before. Tube Boost uses about 11% less. No latency is added.

### Smart Gate

- **Smart Gate learns through brief mistakes:** short clicks or accidental plucks have less influence on a new noise profile. Existing saved profiles stay unchanged; keep the strings muted while learning.
- **Smart Gate Protect attack:** a new control briefly speeds opening on detected attacks. It starts at 100%, also in existing projects and presets, so their note starts now open slightly faster; set it to 0% for the previous response. Higher settings can let more noise bursts through. Learn moves to the module header to make room for the new knob.
- **Smart Gate tracking:** **Follow** in the module header adjusts to a steady rise in the learned noise, up to 6 dB. It waits for a stable match and limits adaptation around attacks, decays and strongly tonal noise. Allow a few seconds of idle noise; a different noise character still needs Learn again. Newly added Smart Gates start at Follow; existing projects, rig presets and older module presets stay **Fixed** and retain their sound. Choose Fixed if quiet playing loses detail. No latency is added.
- **Clearer gate readouts:** all four gates shade the measured drop from input to output in their history. Smart Gate, Noise Gate (AI) and Digital Black Gate show **closed** instead of 120 dB when they silence the output, and Digital Black Gate's descriptions are clearer.

### Fixes

- **Typing in Bitwig after switching windows (Windows):** search and name fields no longer go dead after you Alt+Tab away from the plugin window and come back. Bitwig could keep treating Alt as held and withhold every key from the plugin until Alt was pressed in its main window; NAM Grid now takes the keys its own fields need. Keys NAM Grid does not use still reach the host for its shortcuts.

## [0.6.0] - 2026-11-09

A wider editor, clean lows under Distortion and much richer IR details in the browser. Existing projects, presets and automation keep loading. Smart Gate is the only audible change to existing rigs, described below.

### Sound

- **Distortion Low preserve:** keep bass weight clean while adding grit above it. One frequency knob, from Off up to 1 kHz, routes the lows around the distortion and High cut and adds them back clean. Try 150–300 Hz, or start from the new **Clean lows, warm grit** preset. It starts Off, so existing rigs retain their sound, and it adds no latency.
- **Smart Gate keeps more pick attack:** bands clearly above the learned noise floor now open faster, so short picked notes come through more intact. Abrupt noise bursts can pass more easily too. This changes how existing Smart Gate rigs respond to attacks.
- **Smart Gate final gate:** the optional gate now listens to the cleaned signal after noise reduction and Mix, so leftover raw noise no longer holds it open. A new **Gate release** knob sets its closing time, starting at 40 ms, separate from the spectral Release. Existing rigs with the final gate enabled can close sooner and use this new release time. The display adds an amber trace of the cleaned signal, so you can set the threshold against what the gate actually hears. The final gate remains Off by default, and nothing adds latency.

### Editor

- **Wider window:** the editor grows from 1020 to 1080 pixels wide, a 3:2 shape. Module displays and the Tuner use most of the extra width; the module editor and its display now split at the same place as the Tuner. Grid cards are wider, with more room around IN, OUT, A/B and Routing.
- **Room for long names:** the library browser's results list is wider, so long NAM and IR file names fit, and Modulation has a wider Destination column. Settings in the header is now a gear icon, leaving more room for the rig name.
- **Meters:** Pre 1 now has its own input meter, as Post 4 has its own output meter, with the stereo IN meter beside the IN knob. In each display's footer, the IN and OUT readouts sit next to their own meters.
- Fix button labels beside an icon, such as **Settings folder**, being cut short at some window sizes.

### Finding captures and IRs

- **IR details from file names:** the browser now shows cabinet size and back, speaker, mic and position, acoustic guitar and pickup, reverb unit, and a type such as Cabinet, Bass cabinet, Acoustic, Hall, Plate or Spring. This covers common IR makers and gear rather than one vendor's naming. Search with `category:hall`, `speaker:creamback` or `mic/cab:md421`.
- **Better NAM capture details:** more brands, mics and speakers, and model families such as `JCM800` for names without an exact match.
- **Fewer false labels:** `V60` is no longer read as a volume setting, `Art Museum` no longer as the ART brand, and a folder called `Distortion` no longer marks its captures as a particular pedal brand.

### Host compatibility

- **CLAP latency changes:** when a rig changes the plugin's latency, for example when a project loads with resampled captures, NAM Grid now reports the new value while the host restarts it, as CLAP requires. Bitwig should no longer log "plugin reported latency change while activated". Sound and saved rigs are unchanged.

## [0.5.0] - 2026-11-01

Existing released projects, presets and automation keep loading. New rigs start with sequential lanes; saved rigs keep their routing. Frequency Shifter feedback and the optional steep crossover have audible differences described below.

### New modules and sounds

- Add Pitch Shift for fixed-interval harmony, octave layers and fine detuning, with four starting presets and a live spectrum. The dry attack stays immediate; the shifted voice has short grain delay and can smear or warble on chords and large shifts.
- **Graphic EQ:** A new EQ / Filter module with seven fixed bands and Level, like a stompbox graphic EQ. Voicing sets the band frequencies for guitar, bass or full range, and the knob labels follow it. Presets: Lead mid boost, Tight into amp, Bass clarity and Acoustic air.
- **Multiband Dynamics:** A new Dynamics module with three bands of upward and downward compression and a Mix blend: from a dense "over the top" sound to a regular multiband compressor that evens out boomy lows or spiky highs. Drag the display to move the band splits and Threshold. Presets: Over the top, Gentle glue, Fast and tight and Clean sparkle.
- **Harmonic Tremolo:** A new Modulation module that pulses bass and treble in turn, the swirling tremolo of early-1960s brown-panel amps. Crossover sets where the bands split; Tempo sync and Stereo phase work as in Auto Tremolo. Presets: Brown-panel amp, Slow swirl, Synced throb and Subtle shimmer.
- **Transient Shaper:** A new Dynamics module that shapes the start and the decay of each note separately: sharpen or soften the pick, or shorten or lengthen the ring-out. It follows changes in level rather than a threshold, so the same settings work on a DI, after an amp or on bass. Presets: Defined picking, Soft acoustic, Tight palm mutes and Gentle note sustain.
- **Dynamic EQ:** A new EQ / Filter module that cuts one band only while it is loud: tame palm-mute boom, harsh pick attacks or bass boom without thinning out the rest of your playing. The display shows the cut as it happens. Presets: Palm-mute control (after amp), Tight into amp, Harsh pick tamer (after amp) and Bass boom control.
- **Auto-wah:** a new **Auto** button in the Wah module header assigns Env 1 to Position at +25%, so playing opens the wah without setting up a modulation row by hand. Adjust the envelope on the Modulation page, or remove the assignment there.

### Routing and sound changes

- **Sequential or parallel lanes:** new rigs and the bundled Clean Default preset now start with Pre → A → B → Post, without an empty lane's dry return. This makes new Clean Default rigs fully processed rather than blending in the empty lane. One flow button opens Routing; further clicks switch mode while keeping it open. Parallel adds independent left/right balances for A and B, with B controls below A. The amber/blue icon and grid wires follow the mode. The signal path stays visible above the compact crossover, M/S buttons mute or solo directly on each branch, and live stereo meters work in both modes. S unmutes its lane and clears the other solo; M clears its lane's solo. Sequential hides parallel controls. Trails and Keep dry level move to Settings and remain saved per rig. Existing projects and saved presets keep their routing and sound.
- **Frequency split:** one Routing button cycles Off, Gentle (6 dB/oct) and Steep (24 dB/oct), combining enable and slope. The Linkwitz-Riley steep split sends far less low end to a driven lane B. Existing presets and automation keep their settings; turning off preserves the stored slope. The steep split keeps a flat overall level, but its phase turns a full circle around the crossover, so it combines differently with a capture in the other lane; switching slopes crossfades.
- **Frequency Shifter tails fade:** at high Feedback the shifter could ring for a very long time, and downward shifts piled up into a low drone and a DC offset. Repeats now always decay, and they lose their lowest frequencies, so 100% Feedback still sustains long enough to build shifting walls of echoes but fades away instead of sticking. This changes how existing rigs sound at high Feedback; the control range and its meaning are unchanged.
- Fix a low bass burst when switching the lane split from Gentle back to Steep after silence. The inactive steep filters now discard their old audio once the switch fade completes.
- Fix Routing's M/S buttons leaving a lane soloed or muted when releasing a conflicting mute-and-solo combination recalled from an older rig. Either button now clears the opposite state on that lane, including when switched off. Loading saved rigs still preserves their sound.

### Finding and building rigs

- **Library stars:** mark modules, NAM captures, IR files and rig presets with the star left of their name in the browser. Each click cycles yellow, orange and red, then back to an empty outline. Turn on **Starred** above the results to list only starred items. Captures and IRs keep their star when moved or renamed, and identical copies share it. Stars are saved in `favorites.json` in your preset folder, so they travel with it to another computer, and they never change how anything sounds.
- **NAM and IR browsers:** folders beginning with `_` sort first. Filename and subfolder hints expand known device and capture-maker abbreviations, gain, EQ, channel, microphone and speaker labels into readable tags in the details pane. Search includes those tags; click an individual tag value in Details to search all folders, including either vendor or model in a dual rig. Long details can be scrolled.
- NAM and IR sidebars now list folders only; detected tags remain available in search and Details. Refresh filename aliases for newer vendor, creator, model, cabinet and microphone codes, and keep gain labels separate from channel/boost settings.
- Noise Gate, Noise Gate (Smart) and Digital Black Gate now have their own **Gate** category, just before Dynamics. Module step arrows cycle within gates or within the remaining Dynamics effects. Dynamics uses a warm sand color; Gate keeps its silver color.

### Monitoring and controls

- **Signal Monitor:** click the global input/output meters or a slot's output meter to inspect that point in the rig without using a module slot. Module meters are 1 px wider, and the grid wires stay clear of tap dots. The on-demand panel shows stereo spectrum and resonance markers, peak/RMS meters, level history, headroom and correlation. Select a module or the tuner, press Escape, or click Close to return.
- **Frequency hover readouts:** point at the Signal Monitor spectrum or a module's frequency chart to see a vertical cursor and its frequency in Hz plus the nearest note, such as F5.
- Module frequency displays use Signal Monitor's detailed stereo spectrum, and response curves draw as continuous lines instead of many short strokes. Flat EQ lines look smoother; this changes only the display.
- **Clearer Multiband Dynamics:** Mix, Down comp, Up comp and band gain labels explain the controls. The display shows each band's actual compression thresholds, detector level and gain reduction or upward lift. Selecting a module preset now restores Threshold and crossover positions too. Existing rigs keep their sound.
- Delete or Backspace clears the selected module while the grid is open. Escape closes the preset browser even while searching and cancels an audition; Settings still saves changes immediately and Escape closes it. Module preset naming has a larger, labelled field with save/cancel hints.
- Module preset naming on Windows uses a native text field so DAW shortcuts can yield letters and spaces to the name. Clicking a module's input meter opens Signal Monitor at the preceding slot's output.
- **Settings and Modulation polish:** Settings has readable footer buttons and an untruncated Settings folder action. **Install factory content...** replaces the drive-only installer, adding the bundled clean capture, Empty, Clean Default and drive examples to a chosen library folder while preserving existing files. Settings and Modulation drop their header dividers; Modulation starts directly with aligned matrix controls, without a separate Matrix heading or caption.
- Saved rigs and DAW projects now store scenes more compactly. Scene recall stays fixed to the values you stored, and older presets and projects still load.

### More starting presets

- Expand every delay module's factory presets with more beat-synced rhythms: eighths, triplets, dotted leads, tape-head patterns, stereo pairs, reverse blooms and diffused clouds. Each bank keeps the character of its delay type. Digital Delay includes a clear quarter-note lead and all its synced recipes crossfade tempo jumps; the reverse wash keeps more dry attack with a longer trail. Existing rigs and insertion defaults keep their settings.
- More useful delay starting points: quiet ducked support, brighter dotted analog and tape echoes, sparse stereo tape heads, short reverse texture, tight stereo doubling and gentle pad echoes. Existing rigs and insertion defaults keep their settings.
- More module presets where a module had few or none: a telephone band (Cut EQ), bass envelope filter, mid push boost, hot tube preamp, sputtering gated fuzz, deep watery chorus, Juno mode II and fast vintage shimmer, parked metallic flanger comb, resonant vintage phaser, stereo auto-pan, delayed lead vibrato, fast Uni-Vibe churn, two-octave blend, 12-bit sampler and a long ambient swell. Frequency Shifter gains its first presets: Barberpole sweep and Spiraling echoes. Existing rigs and insertion defaults keep their settings.
- More factory presets across the reverbs, with a focus on Cosmic Echo: dense modulated spaces, dark washes, clear repeats, swells and a Photon Plate lead sound. Practical choices include a warm rhythm plate, small recital hall, light moving cloud, short spring splash and gentle shimmer. Existing rigs and insertion defaults keep their settings.
- Add **Aurora Hall Medium** to Cosmic Echo's factory presets, preserving the settings from the author's user preset.

### Platform compatibility

- Fix macOS builds failing during the compile-time parameter ownership checks as the effect bank grows. Every slot and global remains checked, with the same parameter identities. Fix Linux test compilation for saved scene coverage too.

## [0.4.0] - 2026-10-31

Existing projects, presets and automation keep loading. New modes and routing options retain the previous settings in existing rigs. Some sound corrections are deliberate changes, listed below.

### New modules and sounds

- **Pedal Comp:** a guitar sustain compressor calibrated against a Ross-type pedal, for electric and acoustic guitar. Sustain evens out your playing near bypass loudness; Attack, Body / Pick, Pickup, Blend and Level fine-tune the response. The Acoustic pickup setting suits piezo pickups and strumming. It adds no latency.
- **Spring Reverb — Dispersive tank:** a new spring character with a chirp and drip on picked notes. Drip sets its strength. It uses about four times the CPU of Classic; existing rigs keep Classic.
- **Chorus — 3 voices:** a lusher chorus with three moving delays at the same overall level. Existing rigs keep 1 voice.
- **Juno Chorus — I+II vintage:** a fast, shallow mode with centered wet sound, based on Juno-60 measurements. Existing modes retain their sound.
- **Digital Delay — Time change: Crossfade:** switches delay times, including tempo-sync jumps, without a pitch chirp. Gentle time modulation still glides. New and existing rigs start on Glide.
- **Newer NAM captures:** support for Sequential models (several models chained in one file) and WaveNets with a dilated head, through NAM Core 0.6.0.

### Rig building and performance controls

- **Module presets:** a Presets menu for every built-in effect, with established starting points such as slapback, dotted-eighth and ping-pong delays, a Screamer boost, surf spring, octave-down shimmer and Airwindows plates, halls and tape. Save your own with Save current as... and reuse them in any slot. Enter a name to save into the module's configured preset folder; the preset appears in the menu immediately. Choosing one changes only that module. Gates, Utility and modules whose defaults already provide their usual sound offer user presets only; NAM and Cabinet IR keep their file browser.
- **Smart Gate presets** also save the learned noise profile, so you can reuse a calibrated gate across rigs. Saving an untrained gate remembers that state and clears the profile when recalled. Older presets retain the current profile. Recall always leaves Learn off, and preset checkmarks distinguish different learned profiles.
- **Trails:** this Routing option lets bypassed delays and reverbs ring out, including during scene changes, while new playing passes through dry. It starts off in new and existing rigs. Tails can last up to 30 seconds for delays and Shimmer, 45 seconds for Room, Dense Plate, Cloud, Hall and Spring, or 60 seconds for Airwindows reverbs and Cosmic Echo. A ringing effect continues to use CPU until its tail ends.
- **Keep dry level:** this Routing option keeps your dry guitar at unity in delays and reverbs while Mix sets the wet level. It starts off, preserving existing rigs. Turning it on can raise the total level at high Mix; the module's Output still trims both dry and wet.
- **Retrigger: Song position:** LFOs and sequencers can follow the DAW's beat position, keeping synced sweeps and steps aligned on every playback, through tempo changes and loops. They run free when stopped. Existing rigs keep their Retrigger setting.
- **Stereo IRs:** Cabinet IR and Long IR load stereo WAV responses for stereo rooms and reverbs, even after a mono capture. Existing mono IRs retain their sound. Four-channel true stereo files are not supported.

### Sound changes in existing rigs

These corrections can change the sound of saved rigs. Controls, ranges and reported latency stay the same.

- **Butter Comp** now responds at guitar levels and compresses more at the same setting; previously it barely reacted below about 70%. The default gently glues typical notes by about 1 dB, and 100% by 5–8 dB, while staying near bypass loudness.
- **Frequency Shifter** now produces the selected sideband correctly. At ±100% Sideband the shifted sound is clearer and about 3 dB louder, and high Feedback sustains longer. Sideband 0 keeps its ring-modulator sound.
- **Cloud** decay times now match their settings: short tails are shorter, and long tails sustain longer and slightly brighter. The mids of long tails ring 20–30% longer than before, as the editor's decay display shows.
- **Dense Plate** has shorter, less dense tails at short Decay settings, particularly at large Size. Reflection levels can also change.
- **Shimmer** pitch and Freeze transitions can sound slightly slower. Settled pitch and the mono pitch-shifter path are unchanged.
- **NAM captures using FiLM conditioning** now sound as trained. Affected captures can sound different; tested standard WaveNet, A2, LSTM and bundled captures retain their output at 48 kHz. Some resampled captures at 44.1 kHz differ below −110 dBFS.

### Lower CPU and smaller plugins

- **Smooth and Punch compressors** use less CPU. Their gain curves, smoothing and latency stay the same; existing rigs can differ by floating-point rounding.
- **Multi-head Tape** uses about 30% less CPU while both channels carry the same signal, such as mono guitar through captures. Sound is unchanged.
- **Uni-Vibe** uses about 25% less CPU without added latency. Moving sweeps can differ very slightly; the static tone, controls and saved settings stay the same.
- **Modulated rigs** use less CPU, with unchanged sound, modulation timing and saved settings.
- **Smaller installed plugins:** factory content is compressed inside both plugin formats on every platform and extracted when missing. Existing library files and audio processing are unchanged.

### Smoother operation and fixes

- Windows library-index, settings and preset saves tolerate brief file-reader contention instead of failing immediately. Persistent locks still fail safely, preserving the previous file.
- Saved module presets load correctly when continuous controls contain fractional values, including delay and Cosmic Echo times. Existing affected files load without changes.
- Long filenames, metadata and paths stay inside the library browser's details panel without overlapping its controls.
- Fewer clicks when bypassing, re-enabling or replacing modules and switching scenes. Re-enabling delays no longer cuts feedback abruptly, and changing Cosmic Echo's style no longer clicks on the first repeats.
- Smoother Output and Drive automation across drive, tape, delay and reverb modules. Utility level, balance and polarity changes and Juno Chorus Mix near zero also transition smoothly. Settled sound is unchanged.
- Smoother automation of Outboard Channel Saturate and Console EQ Mid/High Cut, with unchanged settled sound and latency.
- Re-enabled compressors, gates, Peak Limiter, Auto Swell and Filter no longer resume stale dynamics or skip a swell.
- With Startup rescan off, the library browser restores its saved index. Empty or invalid indexes trigger a scan; unavailable folders and read failures retain the last good index.
- Projects and rig presets can hold up to 8 MiB, allowing complete rigs with all three performance scenes.

### Editing

- Hover over the module name for its full description. The row below has more room for options, without shortened description fragments.
- Switches and choice boxes, such as Rotary's Fast and Smart Gate's Learn, align with the knob dials.
- The module picker's Delay > Slapback preset item has moved: insert Digital Delay and choose Slapback from its Presets menu for the same settings.

## [0.3.0] - 2026-10-27

### New sounds and controls

- Cosmic Echo adds four modes: Aurora Hall moves from clustered echoes to a diffuse guitar hall and long washes; Photon Plate provides quick, dense plate ambience; Pulsar Echo creates four-stage stereo echo patterns; Binary Bloom couples short and long ambient spaces. New or reset modules start with Aurora Hall; saved rigs retain their modes and settings.
- IR convolution supports reverb and sound-design responses up to 30 seconds with the new Long IR option, plus wet Input, Mix, Pre-delay and Low/High cut controls. Long IR shows the tail envelope. Existing rigs retain their cabinet length and sound.
- More control over dynamics and tone: gate attack, hold and hysteresis; compressor ratio and detector low cut; Guitar EQ mid frequency; EQ output; Boost mid gain; Tube Boost high cut; and Auto Swell curve, hold and mix.
- More ways to shape modulation: Juno wet width, Uni-Vibe spread, stereo modulation phase, selectable phaser stages and ring carriers, rotary horn/drum balance, octaver tracking filter, and doubler humanization and tone.
- More control over space and timing: delay duck recovery, reverse feedback, reverb ducking, spring pre-delay, Freeze fades, Stutter Hold, and Utility channel modes and alignment. New controls load at their legacy defaults in existing rigs.
- LoFi Tape Machine adds a Drive control using the Airwindows Spiral shaper with 4x oversampling. Drive at zero retains its previous sound.

### Sound quality

- Distortion, Tube Boost, Airwindows Tape and Console Colour reduce aliasing with minimum-phase oversampling; Distortion also adds antiderivative antialiasing. Distortion and Tube Boost run at 4x at 44.1/48 kHz and 2x at 88.2/96 kHz; Tape and Console Colour use 2x below 88.2 kHz. All retain zero added reported latency.
- These improvements can change existing rigs: attacks, high-frequency phase and partial-Mix blends may differ. The oversampled wet paths stay flat to about 18 kHz, rolling off by about 2.3 dB at 20 kHz at 48 kHz. Tape's head bump moves up at 2x: Bump at 50% adds roughly 0.5–0.8 dB at 20–160 Hz at typical levels, with larger sub-bass changes at low input levels.
- Tube Boost, Tape and Console Colour align the partial-Mix dry path with the oversampling filters to avoid deep cancellation. Crossing Mix zero uses a 20 ms fade; settled Mix 0% passes the exact dry sample. Tube Boost retains its high cut and DC blocker.
- Pedal Drive's Rodent voice reduces high-frequency foldover with antialiased input saturation and an integrated slew/clip stage at its existing 4x rate. Other pedal voices retain their processing.

### Performance and stability

- Long IR spreads late-tail processing across audio callbacks, reducing periodic CPU spikes while preserving the response, its onset and zero added latency. At small buffer sizes this can trade slightly higher average CPU use for more predictable processing.
- Lower CPU use with the editor closed by suspending meter and spectrum collection. Audio, effect histories, tuner detection and noise learning continue normally. The open editor also reuses its spectrum window and avoids unnecessary spectrum analysis for Utility's stereo scope.
- Lower processing overhead across EQ, Boost, Utility, gates, compressors and Frequency Shifter by reusing settled control calculations and simplifying filter and delay-buffer loops. Distortion and Pedal Drive gain vectorized oversampling on x64; Tape avoids duplicate mono processing. These optimizations preserve their processing quality and latency.
- Modulated rigs avoid unnecessary small-block NAM processing before the first affected input stage. Macro-only rigs batch more of each buffer while retaining their first short control update. Dynamic modulation stays near 0.33–0.36 ms across sample rates: 16 samples at 44.1/48 kHz, 32 at 88.2/96 kHz. Smoothing times are preserved, though fast modulation and control transitions can differ slightly, especially when adjusting Tape in macro-only rigs.

### Editing and displays

- Larger module graphs, clearer live captions and hover explanations make settings easier to read. Truncated module descriptions reveal their full text on hover, and editable knob values show a text cursor.
- Cosmic Echo shows its measured response and a delay-network sketch with timing, density and motion indicators. Each view has its own explanation, including the current delay-line count.
- Compressor and limiter displays use a more readable 16 dB range, with overflow indicators and full numeric readings. Outboard Channel and Butter Comp add 2 and 4 dB guides for gentle compression; gate attenuation retains its wider range.
- Windows numeric entry reliably focuses the plugin, including floating host windows. Text editing consumes key presses and releases so they do not trigger DAW shortcuts.
- Browser search retains typing focus after committing or clearing a query and switching tabs.

### For contributors

- `bash build.sh` provides first-run dependency setup, incremental builds and `--test` across Windows Git Bash, WSL2, macOS and Linux. Incremental builds also work with macOS's default Bash 3.2.
- Build guidance covers Windows WinGet and portable MSVC/Ninja setup, manual cross-platform GitHub Actions builds and macOS signing limits. Performance reports can include Long IR tails with `--ir-length long`.

## [0.2.1] - 2026-10-25

### Changed

- Modulation uses compact knobs and aligned selectors and switches, matching the module pane. Source menus are alphabetical and renamed macros keep their number, for example `Macro 1: Test`.
- Grid cells and the module header show the selected mode, such as the Pedal Drive style, Cosmic Echo topology or filter mode, so a rig can be read without opening each module.
- Pedal Drive adds no latency. Its antialiasing filters are now minimum phase, with the same bandwidth and alias rejection, so the pedal no longer reports 64 samples and stacking pedals does not accumulate delay.
- Pedal Drive uses about 20% less CPU on Apple Silicon, with unchanged sound. The oversampling filters now pair their independent phase sums; every other platform keeps the portable loop.
- Documentation: full-width navigation on every page, a linked Module guide section, and a cleaner home page without the duplicate quick-start strip.
- Documentation: link the KVR Audio discussion thread from the README and troubleshooting page.

### Fixed

- Focus browser search when opening Add module, a module's browser or the preset browser, so typing can begin immediately.
- Cancelling an in-progress library scan preserves the saved index and does not restart the cancelled scan.
- Correct compact Via labels for the second LFO, envelope follower and sequencer.
- Load projects and presets saved by 0.2.0 preview builds. State schema 6 now separates the Parametric EQ schema from the second modulation bank, so those files receive the new bank's defaults instead of failing validation.
- Keep the saved library index when Startup rescan is off instead of replacing it with an empty index.

## [0.2.0] - 2026-10-25

### Added

- Two independent LFOs, envelope followers and eight-step sequencers, with numbered source selectors and the same four macros. Existing projects, presets and automation keep their original parameter identities.
- Pedal Drive: ten guitar and bass drive styles, with antialiasing and a local Low keep dial for clean bass fundamentals.
- A centered Pedal Drive character dial with a label and function for every style, including Blues OD, Transparent OD and Vintage Fuzz.
- Guitar drive, clean boost and split-band bass example rigs, included on fresh installs and available from Settings.
- Documentation: a Getting started guide (install, DAW setup, first rig) and a Troubleshooting & FAQ page on the [manual site](https://fannon.github.io/nam-grid/).

### Changed

- Pedal Drive's display shows the selected style shaping a test tone at the current Drive and Character, at a loud and a quiet input, plus a live Body / High cut / Low keep curve, instead of a static signal-flow sketch.
- Module Enabled is now a circle in the parameter header, matching the grid node and freeing all eight dial positions.
- Clearer editor header with icons for Settings, Tuner and Modulation, compact New/Save buttons, a wider preset selector, matching outer margins, and consistent page headers. Library & settings is now Settings.
- A subtle background and divider separate the grid from module parameters, the tuner and routing controls without adding margins.
- Wider, black visualization panels keep the parameter area to two background shades and match the top and right spacing.
- The Routing page drops the list of modules in each lane; the crossover display fills that space instead.
- Settings colours each library folder kind like the module badges, in the list and on the Add folder buttons: captures orange, IRs blue, rig presets the plugin accent.
- Module category badges and bypass now follow the slot ID at its measured width, with browse and previous/next aligned on the right. The description row keeps a short guide to the module, with its options on the right.
- Module input and output levels with their gain moved from below the dials into the visualization footer, sharing the chart's margins.
- Pedal previews reuse unchanged curves between meter updates, and module peak ticks continue to decay when playback stops.
- Four macro knobs appear below IN, with a Settings option to hide them. Unassigned macros are dimmed; double-click a macro label to rename it in the rig preset. Wider module displays give the IN/OUT footer meters more room.
- Parametric EQ adds independent Low Q and High Q, plus a low-shelf option with its own gain. Its curve reflects the resonant cuts and shelf; existing presets keep their original cut response.
- Documentation: clearer site navigation, module controls in tables, and player-focused deep dives for Noise Gate (Smart), LoFi Tape Machine and Cosmic Echo.

## [0.1.1] - 2026-10-24

### Added

- NAM Grid logo in the plugin header.
- Library & settings links to the documentation, the source code and the issue tracker.

### Changed

- Tidier header with a wider rig preset name; Modulation now sits next to Tuner.
- Modules with only a few controls keep them together instead of spreading them across both rows.

## [0.1.0] - 2026-10-24

Our first release! NAM Grid is a 16-slot guitar rig in one CLAP / VST3 plugin.

### Added

- 16 slots in four rows (Pre, two parallel lanes A and B with blend, Post); any slot takes any module.
- Neural Amp Modeler captures, cabinet IRs and 54 built-in effects, plus rig presets, a library browser, tuner, macros, modulation and performance scenes.
- Bundled starter sound: one clean amp-and-cab capture (RiffSmith Clean) and two rigs, Empty and Clean Default.
- Downloads, each with CLAP and VST3: Windows x64, Apple Silicon Macs (macOS 11 or newer), and Linux x64 (Ubuntu 22.04 or newer works well).

### Notes

- If you tried an earlier preview build, please remove those old plugin files and rescan your DAW. 0.1.0 is a fresh start — rigs and projects from here on keep working in future updates.
- The Mac build isn't signed yet, so macOS will ask you to confirm it once — see the README.
- Linux is still an early preview; start with a moderate buffer size.
- No Audio Unit, AAX or standalone app in this release.
