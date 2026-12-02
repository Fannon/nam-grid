# Airwindows outboard implementation

This page documents Outboard Channel, Console Colour, Console EQ and Butter
Comp: source pins, deliberate adaptations and control mappings. See
[airwindows-dynamics.md](airwindows-dynamics.md) for Dark Gate.

The Airwindows cores use the double-precision LinuxVST paths of CStrip2 and BussColors4 at
[`e68f75154ed0520fc5757fec9e7792dd1747e5ee`](https://github.com/airwindows/airwindows/tree/e68f75154ed0520fc5757fec9e7792dd1747e5ee/plugins/LinuxVST/src).
The SDK-free headers and MIT license live in `dsp/airwindows/outboard/`.
Run `python scripts/vendor-airwindows-outboard.py` with Git on PATH to regenerate
the headers. It applies the checked-in local adaptations to temporary headers
before replacing the vendored copies. Use `--plugins` to select cores or
`--source-dir` to use cached upstream files.

## Critical decisions

Outboard Channel uses a stereo-linked CStrip2 peak detector (`max(|L|, |R|)` preserving exact mono parity), with a responsive `1 + 35 H^1.8` input gain curve and golden-ratio sample averaging. Butter Comp uses NAM Grid's own linked detector.

**Native Capacitor percentages are more honest than invented cutoff Hz.** Both
cuts expose 0–100% rather than assigning an unmeasured single corner to a
rotating, three-stage ladder. Low cut 0 is off; High cut 100 is open. High cut
decreases as the control is turned down. The native coefficient is `p²`; the port
uses `1 - (1 - p²)^(44100 / hostRate)` to preserve pole time constants, with both
endpoints exact. Rotation remains sample-clocked, so this is compensation rather
than a claim of identical transfer functions at every rate. No RBJ replacement.

**Console EQ keeps CStrip2's cuts and band curves, not its band split.** Upstream's
band filters sit far below their labels (about a tenth of the Bass scale) and its
sine blend roughly doubles every change on quiet signals, so the knobs did not say
what they did. Console EQ therefore runs CStrip2 only for its Capacitor cuts and
feeds [`console_eq::Bands`](../NeuralAmpModeler/dsp/ConsoleBands.h): bilinear
one-pole low and high bands at Bass freq and Treble freq, with Mid as the rest, so
the bands sum back to the input. Each band keeps upstream's density curve (sine
blend for boosts, starved cosine blend for cuts, blend equal to the drive change),
with the drive solved so the knob's decibels are the quiet-signal change. Louder
notes still saturate boosted bands and thin cut ones. Saved Bass freq
(300–16000 Hz) stays intact for existing projects in **Original** mode; new
Console EQ slots start in **Classic** mode (`Bass corner`, 30–1600 Hz, starting
at 120 Hz). Both Bass and Treble frequencies clamp `bassHz <= trebleHz` and ramp
smoothly over control updates, preventing Mid phase inversion. Below 88.2 kHz,
`console_eq::Bands` runs at 2× through causal elliptic halfband IIR oversampling
(`HalfbandOversampling.h`) to curb aliasing from its nonlinear band curves with zero
reported latency. Flat with cuts open is exactly dry, including digital silence.
The display measures the quiet-signal response from an impulse through the
module's own DSP and draws it over the live output spectrum; louder input adds
band density that this linear curve leaves out.

**Outboard Channel uses 2× oversampled, loudness-compensated Spiral saturation.** EQ is flat;
Capacitor precedes the stereo-linked compressor, and CStrip2's internal output stage stays at
unity (`J = 1 / 3`). Below 88.2 kHz, Saturate drives a 2× halfband-oversampled, peak-clamped
Airwindows Spiral stage (`drive = 1 + 2.5 s`, scaled by `1 / drive` for unity small-signal
gain and blended with `s`). Output is a separate conventional gain after Mix. At Compress 0,
Saturate 0, cuts off/open and Output 0 dB, nonzero input passes bit-identically.

**Console Colour trims use actual dB and offer Studio/Guitar headroom calibration.** BussColors4's upstream numeric trims
use `/14`, not `/20`; carrying those numbers across as dB would be misleading.
Its native trims stay at centre while the wrapper Input and Output controls each cover
±18 real dB. A header **Headroom** switch offers **Studio** (original 0 dB calibration, loaded by
older states) and **Guitar** (+12 dB pre-drive / −12 dB post-trim, default for new slots) so
instrument-level guitar reaches console saturation near bypass loudness. Both trims and headroom
affect only the wet path, so settled Mix 0 is bit-transparent at any trim. The eight upstream voices
and built-in per-voice gains are retained, with additional fixed compensation for default-level
comparison (see calibration below). The adapted core uses a circular convolution history with linear
fractional tap interpolation at non-44.1 kHz multiples (exact at 44.1/88.2 kHz, smooth across
48/96/192 kHz) and rate-scales its sag integrator for 96–192 kHz. Below 88.2 kHz, the wrapper runs it at 2x through minimum-phase
interpolation/decimation; at higher host rates it runs natively. This reduces aliasing
without reported latency, while changing wet phase and potentially transient voicing.
The original desk-match trims are retained. The resampler processes corresponding
stereo phases together, so shared core counters advance once per high-rate frame.
A collapsed host-rate identity filter aligns the partial-Mix dry reference with the
resampler phase. Crossing Mix zero fades between that reference and unfiltered dry
over 20 ms, avoiding a hard phase switch. This transition can briefly colour the
signal; the settled partial blend avoids resampler-induced cancellation.
Desk changes fade to the aligned dry reference over 10 ms, reset the core's small FIR/sag history, and fade
back over 10 ms. They allocate no memory. This prevents old-desk convolution
history leaking into the new desk.

**Butter Comp** uses an original feed-forward cell in
[ButterComp.h](../NeuralAmpModeler/dsp/ButterComp.h). Each channel has an 85 Hz
Butterworth high-pass in its detector. The louder 12 ms RMS envelope and the
linked peak envelope contribute 65% and 35% of the detector level. Compress
lowers threshold from −8 to −34 dBFS and raises ratio from 1.5:1 to 5:1.
An 18 dB quadratic knee brings reduction in progressively. At zero Compress
the cell passes dry samples and the meter reads zero.

At the midpoint of Speed, Silk and Cream vary attack from 6 to 18 ms with
crest factor. An 80 ms release follows individual notes while a 420 ms branch
tracks 45% of the demanded reduction during sustained playing. A rounded
maximum selects between the branches. Snap shortens both time scales.
Detector histories advance on every sample. Gain targets update every eight
samples and the applied gain is smoothed at audio rate.

Cream adds an asymmetric, piecewise-quadratic residual in proportion to the
active gain reduction. Two 5 kHz poles limit the bandwidth feeding that
residual. First-order antiderivative antialiasing averages only
the residual over each sample interval. The linear signal goes straight
through, preserving dry/wet phase. A 5 Hz DC blocker operates on the residual.
Silk stays clean and Snap uses a lighter amount of the same coloration.

Makeup uses a fixed guitar-level reference so sustained level differences are compressed.
It rolls off between −58 and −70 dBFS in the detector to avoid bringing up idle
noise. Output applies after Mix, including when Compress or Mix is zero.

## Defaults and feedback

| Module | Insertion settings | Display |
| --- | --- | --- |
| Outboard Channel | Low cut 0%; High cut 100%; Compress 20%; Comp speed 25%; Saturate 15%; Output 0 dB; Mix 100% | Measured cut response over the output spectrum and detector gain-reduction history |
| Console Colour | Dark desk; Input and Output 0 dB; Mix 100% | Desk name and live stereo peak IN/OUT histories |
| Console EQ | Bands 0 dB; Treble corner 4750 Hz; Bass range Classic; Bass corner 120 Hz; High cut 100%; Low cut 0% | Measured quiet-signal response over the live output spectrum |
| Butter Comp | Silk; Speed 50%; Compress 35%; Output −1 dB; Mix 100% | Detector gain-reduction history beside live peak IN/OUT histories |

Compressor percentages are intensity/speed, not threshold, ratio, or milliseconds.
The GR tap reads the native per-sample multiplier, blended by Mix, before automatic
gain recovery, saturation and user output. The larger L/R attenuation is shown.
IN/OUT histories include the complete effect, automatic gain recovery and output.
They must not be labelled "no makeup". Colour's dynamic convolution cannot be
represented by a static waveshaper curve.

Continuous controls smooth over 20 ms. Airwindows core coefficients update every 32 samples
using a persistent sample counter; host block partitioning does not affect that
clock. CStrip2 additionally interpolates its Mid density (unused by Console EQ), Low Cut and High Cut coefficients, and
Saturate drive across those 32 samples. Dependent blend values and bypass branches
follow the interpolated coefficients, including crossings through neutral. The
first settings apply immediately; unchanged settings keep the original arithmetic.
This is a deliberate adaptation of the upstream block-rate updates. The selected stereo core is allocated only during preparation. All four
report zero latency. Bypass drains silence for one second before suspension;
very slow native detector/filter state can persist. Menu membership follows the player decision: Distortion for Colour,
EQ / Filter for Console EQ, Dynamics for the strip and Butter Comp.

Host automation and saved-state compatibility are described in
[development.md](development.md#parameter-and-project-compatibility).

## Verification and measurement

`OutboardTests.h` exercises five host rates (44.1/48/88.2/96/192 kHz), continuous
extremes, every desk, variable blocks, exact dry paths, stereo linking in Butter Comp and
zero allocations/deletions in processing. CLAP tests check host choice metadata,
automation and state recall at both ends of the slot bank.
The catalog and presentation tests automatically include all four modules.

Build and run `nam-outboard-audition` for a reproducible 128-frame stereo workload
and stimulus-specific RMS gain/GR. It includes signal generation and analysis,
uses the best of two measured runs after warm-up, and excludes plugin/host
overhead. Console EQ is measured with all three bands engaged, rather than its
flat insertion setting. Measurements and guitar listening are separate checks.

## Desk calibration

The fixed compensation in Dark/Rock/Lush/Vibe/Holo/Punch/Steel/Tube order is
`+0.8841, +0.6937, −1.3250, +1.0910, +0.5984, +0.7611, +2.7876, +1.1550 dB`.
It cancels each voice's 48 kHz offset for the tool's plucked stereo harmonic
stimulus. All eight remain within 0.08 dB of unity for that stimulus across all
five rates. This does not flatten their spectral differences or guarantee equal
perceived loudness on other material.
