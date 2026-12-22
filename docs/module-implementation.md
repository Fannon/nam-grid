# Module implementation

How the built-in modules are implemented: DSP character and sources, real-time behavior,
latency and tails. For controls, ranges and starting settings see the
[module guide](modules/README.md); for the parameter contract see
[development.md](development.md#parameter-and-project-compatibility).

## Controls and state

Enabled uses a parameter-bound circle in the editor header, sharing the grid node's
automation identity. Every module uses the same eight-position dial editor (see [Shape a module](ui.md#shape-a-module)).
Each control is a host parameter per slot, described in
[EffectParameters.h](../NeuralAmpModeler/EffectParameters.h); its editor position and
per-module label are in [EffectPresentation.h](../NeuralAmpModeler/EffectPresentation.h),
whose layout rule (controls packed from the left, Output before Mix, modes in the header) is checked for
every module by `EffectPresentationTests.h`. Starting settings live in
[SlotDefaults.h](../NeuralAmpModeler/SlotDefaults.h).

Modules of one family share their controls within a slot: the delays share Time, Feedback,
High cut, Character, Modulation, Mix and Output; the classic modulation effects share Rate,
Depth, Feedback, Character and Mix; Room, Dense Plate, Cloud and Hall share the reverb
controls. Copy/Move/Swap transfers these values; the destination gets its own processor
history.

New controls use neutral or original-algorithm defaults when loading older states.
The conventional compressors expose their original ratios, plus a detector-only
low cut that leaves audible bass intact. Juno Width scales only the wet side signal;
Uni-Vibe Spread offsets the right sweep. LoFi Tape Drive uses a soft limiter with square-root makeup inside the shared 4× oversampling stage.

## Peak, pitch and texture processors

Peak Limiter uses local 4x halfband oversampling below 88.2 kHz and 2x at higher
rates. A 0.3 ms gain attack, 2 ms peak hold and two release branches precede an
ADAA soft safety curve. Clipper uses that curve directly with a slew-dependent reconstruction margin
of up to 1.5 dB. The shared reconstruction
trim holds briefly before releasing, avoiding repeated host-rate peak clipping.
The gain cell uses the selected Ceiling. There is no lookahead or reported
delay. The meter shows detector and reconstruction attenuation in Limiter mode,
and includes shaping attenuation in Clipper mode.

Rotary drives both bands through 2x oversampled ADAA saturation before a TPT
power-complementary crossover. Drive raises level into saturation with a fixed
shaping ceiling. The horn and drum have separate inertia and cubic moving taps, with
0.5 and 0.3 ms excursions. Horn direction controls both attenuation and low-pass
shadowing. Drum stereo phase scales to a quarter turn.

Mono Octaver uses two cascaded TPT low-pass sections in its tracker. Hysteresis
follows the filtered envelope, while a separate input envelope controls sub level.
Fractional edge integration, two-pole reconstruction and a 20 Hz DC blocker
soften the divide-down waveforms. Tracking cutoff is smoothed.

Stereo Doubler reuses the bounded waveform matcher with shorter asymmetric
grain centers and cubic reads. Center changes move the active read heads on every
sample. Pitch Shift (along with Pitch Delay's Forward/Stereo Octaves voices and
Granular Delay's Shimmer voice, which share `pitch_shift::Grains`) extends the non-compact
waveform match search to 16 ms (covering low-E and Drop-B guitar fundamentals) with
cubic grain reads, and Pitch Shift decouples its 4-pole anti-aliasing pre-filter from
post-shift High cut. Humanize combines independent
slow timing and pitch drift, bounded to keep the voices oppositely detuned.

Freeze keeps its correlation-aware seam normalization, using raised-cosine seam
weights, a 100 Hz held-layer low cut, two short allpasses and S-shaped fades.
Stutter limits gate edges to 45% of the audible slice, skips gating at full duty,
and crossfades actual outgoing audio when its bank refreshes on a cycle boundary.
Capture banks reserve an extra quarter-window for full-duty overlap. Its
continuation is recorded during the first quarter of a cycle, before any read
can reach it. This reserves 25% more capture-bank storage. This keeps both the initial capture time and the loop period.

Bitcrusher has continuous bit resolution and fractional sample-hold timing.
Linear retains the original quantizer's integer step sizes. Companded applies
µ-law with µ=255 before quantization and expands afterward. Vintage DAC adds
a second TPT low-pass section. Drive is compensated after quantization.

Filter uses one per-sample TPT state-variable section per channel with a linked
peak envelope. The released LP/HP/BP settled responses are preserved. Added
Notch sums LP and HP, Formant sums two bands, and Ladder solves a nonlinear
four-pole trapezoidal feedback boundary by bounded Newton iterations at 4x
below 88.2 kHz and 2x at higher host rates. Inactive Ladder and Formant histories
reset on activation. Its display
uses the small-signal response. Filter mode changes fade over 5 ms.

## DSP character and sources

- **Stereo Module** ([SlotStereoModule.h](../NeuralAmpModeler/SlotStereoModule.h)) uses original DSP inspired by the band-selective widening in [Riverflux Spatial EQ](https://riverfluxaudio.com/spatialeq). The mid and side signals each pass through a high-pass and a unity-peak band-pass using the shared trapezoidal state-variable filter. Depth blends two sets of four fixed mid taps. Width scales those reflections and the selected side band. Mix adds the resulting change with opposite signs to left and right, preserving the mono sum and adding no reported latency. Tap memory is allocated during preparation. The longest reflection is 32.3 ms and the bypass drain allows 250 ms for filter settling.
- **Room and Hall** use Bass decay to set the low-band decay ratio below 200 Hz, bounded at unity to keep the feedback shelves contractive. Space Tape Echo pans its echo and reverb returns after feedback by transferring signal between channels, preserving their sum. Its Spring, Plate, Hall and Space choices reuse the existing Spring tank, Dense Plate, Hall FDN and Space engines with fixed parallel voicings; switching crossfades and clears the incoming engine. The [Relic](https://riverfluxaudio.com/relic) reverb and echo controls informed these features. The Passive body recipe approximates the broad low boost and mid dip of a passive program EQ using the existing shelf and bell.

- **Delays** ([SlotTimeEffects.h](../NeuralAmpModeler/SlotTimeEffects.h)) are original MIT
  implementations: fractional delay with bounded filtered feedback (0–82%), 5–4000 ms with a
  quadratic dial and 800–12000 Hz High cut. Time changes are smoothed and bend pitch. Analog
  Echo adds two-pole darkening, ADAA1 feedback saturation and an in-loop 70 Hz high-pass;
  Tape Echo adds ADAA1 saturation, in-loop 70 Hz high-pass and wow/flutter; Digital Delay's Ducking lowers repeats beneath playing. Its Modulation moves
  the two channels in opposite directions at 0.67 Hz. Its Rack and Lo-fi voices pass each
  repeat through one-pole band limits, a sample hold (24 or 12 kHz) and truncation toward
  zero (12 or 8 bits) inside the loop, so sub-LSB signals cannot circulate indefinitely.
  Clean skips the converter, and voice changes fade over 10 ms. Multi-head Tape feeds
  back only from the last head through ADAA1 tape saturation and an in-loop 60 Hz high-pass. Diffused Delay sends repeats through rotating allpasses.
- **Expanded delays** ([ExpandedDelay.h](../NeuralAmpModeler/ExpandedDelay.h)) share
  sample-based control smoothing, fractional delay lines and a bounded feedback return.
  Space Tape Echo uses the same smooth, monotonic transfer as LoFi Tape Machine at 4×
  oversampling. The transfer is `x / sqrt(1 + (x / ceiling)^2)`. Its unity
  small-signal slope keeps quiet repeats intact, and the bounded peaks let driven
  repeats run into saturation without folding. Three staggered heads and
  spring ambience are the sound references behind the short slap, synced
  repeats and dub presets. [BOSS RE-202](https://www.boss.info/us/products/re-202/)
  Time follows the measured RE-201 motor time constants
  (1.89 s for a longer delay, 1.07 s for a shorter one). Large slowdowns and modulation
  moves keep every head moving forward. Both channels share periodic wow/flutter and a
  smooth, repeatable low-frequency drift (see [Downing and Terjesen, section 3](https://hajim.rochester.edu/ece/sites/zduan/teaching/ece472/projects/2016/Downing_Terjesen_paper.pdf)).
  Tape speed sets tone, wow rate and a loop low cut (110 Hz at
  420 ms) that also thins the first repeat. Feedback is unchanged up to 60% and then rises to a
  loop gain of 1.25 at 82%, so the soft limiter bounds self-oscillation. At Reverb 0% the selected
  tank stops listening, rings out in silence (4–9 s depending on the reverb), then parks, so it
  costs no CPU and resumes from a silent tank. Its three tap
  positions and parallel routing follow the [RE-201 manual](https://cdn.roland.com/assets/media/pdf/RE-201_OM.pdf).
  Bucket Brigade has clock-dependent bandwidth, quadrature stereo modulation,
  smooth self-oscillation above 65% Feedback (rising to 1.22 at 82% bounded by the
  BBD saturation stage), and independent record/playback
  envelopes with 2× oversampled saturation, following the compander structure described by
  [Raffel and Smith](https://dafx10.iem.at/papers/RaffelSmith_DAFx10_P42.pdf).
  Dual Delay adds subtle independent stereo LFO modulation (`uDelayMotion`, 0.55/0.71 Hz,
  ±0.75 ms at 100%) and a ~70 Hz one-pole feedback high-pass filter.
  Pitch Delay uses the waveform-matched shifter for forward playback. In Stereo
  Octaves, each voice has its own pitch-dependent prefilter, including when both
  voices are summed in mono. Reversed mode uses two complementary Hann windows.
  Granular Delay scales from 2 up to 6 overlapping
  true-length Hann grains with Density, constant-power normalized, behind a four-pole
  low-pass before upward playback. Pattern Delay uses normalized summed returns or an
  orthogonal four-line Householder matrix.
  The new long delay buffers store 32-bit samples and interpolate in double
  precision. All histories are prepared before processing. Dry audio is immediate. Material
  changes in tap timing crossfade in the digital modes. Tape and BBD glide, and
  granular changes take effect as new windows start.
- **Reverbs:** Room and Hall use Signalsmith-derived multistage diffusion and Householder
  networks with exact per-band decay; Dense Plate uses the Mutable Instruments Clouds
  Dattorro/Griesinger tank; Cloud is a rotating stereo allpass loop. Decay is nominal RT60,
  0.15–30 s; Size 25–200%; Damping 800–12000 Hz; Pre-delay 0–200 ms; Low cut filters only
  the wet input. See [reverb core adaptations](../NeuralAmpModeler/dsp/reverb/README.md).
- **Cosmic Echo** uses David Braun's MIT Faust reconstruction of the Valhalla Supermassive
  algorithms; see [Cosmic Echo](#cosmic-echo) below and the [player guide](modules/cosmic-echo.md).
- **Shimmer** is an eight-line reverb with granular pitched feedback (±24 semitones); Freeze
  holds the tail and stops new input. Polyphonic pitch shifting and a harmonizer are not
  implemented. Grain window oscillators rotate by the current pitch increment and
  re-anchor to the exact phase at wraps and periodically during steady rotation.
  At small increments the rotation uses bounded sine and cosine polynomial terms.
  A second-order low-pass gradually joins the two existing pre-shift poles above one
  octave to suppress foldback. The tank and grain delay buffers use power-of-two
  rings for branchless wrapping of cubic tap reads.
- **Juno Chorus** is an original rate-scaled implementation informed by the Juno-60 BBD
  measurements of the MIT Junologue project: fixed 0.513/0.863 Hz triangle LFOs and a
  1.66–5.35 ms delay. **Flanger** adds `Jet +` and `Jet -` header modes that sweep
  exponentially down to 0.15 ms with decoupled feedback polarity and independent wet tone
  darkening while keeping `Classic` bit-identical. **Auto Tremolo** adds constant-rate
  `Optical`, `Triangle` and `Square` (≥2 ms raised-cosine edges) modes alongside `Auto`.
  **Vibrato** adds an `Onset` retrigger mode with a 120 Hz detector HPF and smooth 15 ms Rise
  reset on legato attacks alongside `Gate`. **Uni-Vibe** adds a `Shin-ei 68` voicing with
  asymmetric pole ratios (`85 / 310 / 1180 / 1680 Hz`) and incandescent bulb / CdS LDR slew
  alongside `Classic`. **Ring Modulator** runs its multiplication inside causal halfband IIR
  oversampling (4× below 50 kHz, 2× below 100 kHz, 1× above) with PolyBLAMP Triangle and
  PolyBLEP Square band-limited carriers and a matched IIR dry reference so partial Mix stays
  phase-aligned and Mix 0 bypasses bit-identically. **Frequency Shifter** is a Bode-style single-sideband shifter (±2000 Hz)
  with additive `Fine 20 Hz` (1/100 scale), `Stereo Bipolar` (+Hz left, −Hz right via right-channel
  carrier conjugation), and `Fine Bipolar` modes
  in a 0.05–1000 ms feedback delay with soft-saturated, bounded feedback. Its quadrature
  pair is a zero-latency polyphase IIR allpass network (Olli Niemitalo's coefficients),
  keeping the opposite sideband about 45 dB down from 30 Hz to 20 kHz at 44.1/48 kHz.
  Higher host rates warp both allpass branches to keep that rejection into the low bass. The
  feedback range's top maps to a loop gain of 0.97, so a 100% tail always decays, and a
  20 Hz one-pole blocker in the feedback path removes the near-DC energy that repeated
  downward shifts fold toward 0 Hz; the wet output itself keeps its low end.
- **Distortion** offers original waveshapers with ±100% Bias, a 5 Hz DC blocker and 20 ms
  style crossfades. It combines first-order antiderivative antialiasing with
  [halfband IIR oversampling](../NeuralAmpModeler/dsp/HalfbandOversampling.h)
  (4x below 176.4 kHz and 2x at higher host rates), without
  lookahead or reported delay. Low preserve uses a complementary one-pole split before
  the shaper and restores the clean lows after the DC blocker and High cut. Below 20 Hz
  its amount fades toward Off; Off retains the original processing exactly. The wet
  high band retains the oversampler's phase, while dry and restored lows are unshifted.
  **Boost** (`SlotUtility.h`) keeps its original strictly linear `Clean` path bit-identically and adds `JFET` (subtle low/high shelf warmth and smooth asymmetric soft saturation) and `Rangemaster` (420 Hz 1-pole high-pass, 2.4 kHz upper-mid peaking lift, 8.5 kHz 1-pole rounding, and dynamic-bias asymmetric germanium clipping) preamp voicings, oversampled with the shared minimum-phase FIR (4× below 88.2 kHz, 2× below 176.4 kHz, 1× above) and a 5 Hz DC blocker with zero reported latency and 10 ms voicing crossfades.
  **Tube Boost** is an original biased soft saturator with Boost's
  Tilt/Low cut voicing, level-following grid-bias shift at positive Bias, and a locally oversampled saturator (4x/2x/1x at the same host-rate bands). It uses the shared minimum-phase FIR with 32 base taps; the host-rate tone and DC filters remain outside it. The FIR loops share input loads across interpolation phases; on x64 each 4x dot product is split over four accumulators held in registers, and the variants agree to roundoff. A collapsed identity FIR
  aligns the partial-Mix dry reference; a 20 ms fade handles the exact-dry bypass at Mix zero.
- **Pedal Drive** ([SlotPedalDrive.h](../NeuralAmpModeler/SlotPedalDrive.h),
  [DSP](../NeuralAmpModeler/dsp/PedalDrive.h)) is an original set of voiced drives
  informed by documented pedal designs. It uses fixed 4x halfband IIR oversampling with zero added reported
  latency, unshifted dry/bypass and local clean-low returns, independent
  stereo histories and 20 ms style crossfades. Its centered character parameter
  changes function/label by style; derived bias normalization is cached on the
  16-sample control schedule. The
  [oversampler](../NeuralAmpModeler/dsp/HalfbandOversampling.h) is shared with Distortion
  and Pedal Distortion: two elliptic halfband stages, each a pair of allpass paths, and a
  seventh-order elliptic guard lowpass at the host rate that removes the band the halfband
  stages fold back (above 20 kHz at 44.1 kHz). It is portable scalar code at about a third of
  the cost of the minimum-phase FIR these modules used before. Pedal Drive and Distortion
  add a short alignment delay before decimation so their wet path keeps the phase of that
  FIR and partial Mix blends keep their sound; Pedal Distortion omits it. Settled styles use a single-voice
  path; only participating styles run during
  transitions; an inactive style starts with cleared filter history. Every clipping stage
  uses first-order antiderivative antialiasing with a curve whose antiderivative needs no
  exp or log, so the averaged stage costs about what a plain tanh did, and an unchanged
  input (silence) skips the curve entirely. The voices released in 0.1 use Warm, a blend of
  x / sqrt(1 + x²) and a cubic soft clip that stays within 0.013 of the tanh they were
  voiced with; biased stages re-centre it and restore unity small-signal gain. Rodent keeps
  tanh, averaged, before a continuously integrated slew limiter/hard clip. See
  [voices, signal flow and design references](modules/pedal-drive.md).
  Bender, Octave, Gated and Sub Fuzz use x / sqrt(1 + x²) itself. Octave Fuzz rectifies with
  |x|, averaged the same way so its corner is resolved exactly. Gated Fuzz's
  second stage is a dead zone into the same curve, so silence stays exactly silent. Sub Fuzz
  finds one peak-relative trigger per cycle of the low-passed input and flips polarity at the
  next zero crossing, so the octave-down signal has no steps; it adds no delay.
- **Pedal Distortion** ([SlotPedalDistortion.h](../NeuralAmpModeler/SlotPedalDistortion.h),
  [DSP](../NeuralAmpModeler/dsp/PedalDistortion.h)) shares one table-driven structure across
  its styles: input coupling (moved by Tight), an optional pre-clip peak, two clipping stages
  with first-order antiderivative antialiasing and interstage filters, a 5 Hz DC blocker and
  the style's post-clip peaks and low-pass. The clipping curves (x / sqrt(1 + x²), its blend
  with a hard clip, x / (1 + |x|) and a hard clip) have antiderivatives without exp or log,
  which keeps the two averaged stages cheaper than one tanh each. Gain divides its decibels
  between the stages; Raw Dist instead models an op-amp whose bass corner rises and whose
  bandwidth falls with gain. A level-following bias on the asymmetric styles adds an offset
  in proportion to how far a stage is overdriven (10 ms smoothing), so the duty cycle and
  the even harmonics hold at high gain instead of collapsing into a symmetric square wave.
  Everything up to the clipping runs at a fixed 4x through the shared halfband IIR oversampler; the
  style's linear voicing and the shared Bass/Mid/Treble biquads run at the host rate
  afterward. Style crossfades (20 ms) mix the clipped signals before the one decimator and
  mix the voicings after it. No latency is reported and Mix 0% is exact dry.
- **Pedal Comp** ([SlotPedalComp.h](../NeuralAmpModeler/SlotPedalComp.h)) is an original
  feed-forward compressor that takes the playing behaviour of guitar sustain pedals
  without modelling a circuit. One linked stereo detector feeds a soft-knee curve whose
  threshold and ratio (1.6:1 to 8:1) both follow Sustain. Automatic makeup reads the curve
  2.5 dB above the reference level, so typical played notes stay at bypass loudness. Attack
  is 1.5 ms (Fast) or 20 ms (Slow). Release is program-dependent: a fast state (150/250 ms)
  and a slow memory that charges over 300 ms toward 40% of the reduction and lets go over
  800 ms, so short peaks recover quickly and held notes ease back. Pickup only changes the
  detector: sensitivity, a 12 dB/octave low cut (70 Hz, or 150 Hz for Acoustic), and for
  Acoustic an RMS window and a 5 kHz low-pass that ignore pick spikes and piezo quack.
  Body / Pick is a first-order ±6 dB tilt around 500 Hz in the detector only, so it changes
  which notes are compressed, never the frequency response. Blend 0% with Level at zero is
  exactly dry. There is no waveshaper, so nothing aliases.

  The Sustain range, Slow attack and release were calibrated against the Yuer Dyna
  Compressor (a Ross-type pedal) in the [ToneTwist AFx dataset](https://github.com/mcomunita/tonetwist-afx-dataset)
  (CC BY-NC 4.0; recordings used for measurement only, not distributed). On the same guitar DI,
  Sustain 50% and 100% follow the pedal's noon and maximum gain-versus-level curves within
  about 1 and 4 dB, and Slow's reduction builds over 12-50 ms like the pedal's slowest attack.
  The pedal's slight treble loss (-2.5 dB at 8 kHz) is not reproduced.
- **EQs and Filter** use the MIT AudioDSPTools coefficients and a scalar implementation of the
  [RBJ/W3C equations](https://www.w3.org/TR/audio-eq-cookbook/). Dynamics were written
  independently, using AudioDSPTools and LEAF as MIT algorithm references.
- **Volume Pedal** ([SlotUtility.h](../NeuralAmpModeler/SlotUtility.h)) is an original gain
  stage: gain = heel + (toe - heel) x position^k in amplitude, with k = 2^(1 + 2 Curve) (0.5 to 8;
  2 is an audio taper), Heel -60 dB as a mute and one-pole Smoothing of the gain. Its position
  comes from Position or the slot's MIDI CC (see [MIDI input](development.md#saved-state)).
- **Spring Reverb** has three dispersive tanks with driven excitation and cubic
  allpass reads, after
  [Gamper, Parker and Välimäki](https://research.aalto.fi/en/publications/automated-calibration-of-a-parametric-spring-reverb-model/)
  and the [DAFx overview](https://dafx.de/paper-archive/details/omUNRAXkKDeEOxMkIyPwQg);
  no source implementation or calibration was copied. Its **Dispersive** tank follows the
  parametric structure of Välimäki, Parker and Abel, "Parametric spring reverberation effect"
  (JAES 58(7/8), 2010): four coupled unequal springs each run a cascade of 84 first-order
  allpasses with staggered coefficients stretched to a ~4.4 kHz cutoff inside a feedback
  loop with contractive high-shelf damping, a low-pass at the cutoff and two shorter
  modulated plain-allpass loops for the early splash. A matching two-pole high-pass on the
  short return preserves the bright splash while attenuating the midrange before the main
  chirp, and an in-loop high-pass keeps low-mid combs out of the splash loop.
  The stage count, coefficient range,
  echo times, loop gains and levels are NAM Grid's own, measured against the chirp,
  decay and level tests; no published code or parameters were copied.
  The four spring cascades use paired interleaved state and run in parallel with SSE2 on x86
  and NEON on ARM64. Both SIMD paths expand the allpass output to remove a
  dependency on the flushed state.
- **Wah** follows [Simper's trapezoidal SVF equations](https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf)
  for its band-pass and body voicing, with 5 ms Position smoothing and zero-linear-delay ADAA1 peak saturation, without third-party code.
- **Butter Comp** uses NAM Grid's stereo-linked, soft-knee compressor.
  Cream and Snap apply first-order antiderivative antialiasing to the nonlinear
  part of the gain cell. With linear reduction gain g, Cream scales the residual by
  (1 + 0.6g)(1 − g), Snap by 0.32(1 − g) and Silk leaves it out. See the [outboard implementation](console-outboard.md).
- **Smooth Compressor, Punch Compressor, Opto Compressor, and Noise Gate** ([SlotDynamics.h](../NeuralAmpModeler/SlotDynamics.h))
  use stereo-linked detection with 2nd-order TPT Butterworth sidechain filtering. Opto Compressor
  shares the RMS detector but scales its attack to a slower optical range (about 6–120 ms effective),
  uses a fixed 12 dB knee, and takes the maximum of a fast release envelope and a slow memory
  envelope (300–2500 ms); both converge to the same target, so steady tones keep
  the displayed curve. Smooth
  Compressor tracks a 15 ms true-RMS envelope with a dual-stage optical release.
  Its slow branch tracks 56% of the target reduction in dB. Punch Compressor uses a
  4 ms peak hold and a 25 ms decay detector with transient-adaptive release. Its attack step
  follows the selected time through 1 ms. Above 1 ms, the extra slowdown for strong
  transients ramps up to its full strength at 6 ms. At full strength the step slows
  by up to 35% when target reduction exceeds current reduction by 12 dB or more.
  Both retain the steady transfer curve and share a single gain between channels.
  Noise Gate listens through a 100 Hz–5 kHz bandpass sidechain with a 3 ms peak hold, linear-gain attack slew, constant-dB/s release and exact zero mute at 80 dB Reduction.
- **Dark Gate** ([DarkGate.h](../NeuralAmpModeler/dsp/DarkGate.h),
  [SlotAirDynamics.h](../NeuralAmpModeler/SlotAirDynamics.h)) combines a linked
  dynamic low-pass with an automatic gate. Quiet decays deliberately lose treble
  before a cubic fade reaches silence. Strong settled notes are dry; no Learn step,
  lookahead or reported delay is used. See [dark-tail behavior](airwindows-dynamics.md).
- **Pedal Plate and Guitar Hall** share an eight-line stereo Householder tank.
  The tank is clocked at up to 48 kHz. Resolution scales its clock continuously, narrows the
  wet bandwidth and widens reflection spacing. Per-line feedback gain follows the requested
  mid-band RT60; cascaded bass and treble shelves shorten the tails outside the mid band.
  The plate has a short, bright tank and a separate pre-delay. Hall adds a level-controlled
  early reflection bank with moving tap positions.
  Design references include [Jot and Chaigne's FDN paper](https://aes2.org/publications/elibrary-page/?id=5663),
  [Signalsmith's reverb walkthrough](https://signalsmith-audio.co.uk/writing/2021/lets-write-a-reverb/)
  and the [Dragonfly reverb family](https://github.com/michaelwillis/dragonfly-reverb).

  **Pedal Plate** cascades two short stereo allpasses in the wet send to build early echo
  density before the tank, and places a short whole-sample decay-calibrated allpass inside
  each of its eight tank lines (with gently increased tank motion) to multiply late echo
  density while keeping the Householder decay timing and simpler plate voicing distinct from Dense Plate.
  The Flint's electronic plate and the RV-6 Plate are references for a bright onset at live
  guitar mix levels. Samplicity's M7 Bright Plate and Small & Near Hall impulses provided
  independent decay measurements for the plate and close hall. [Flint manual](https://www.strymon.net/manuals/Flint_v2_UserManual_RevC.pdf) ·
  [RV-6 modes](https://www.boss.info/global/products/rv-6/support/) · [Samplicity M7](https://samplicity.com/downloads/)

  **Guitar Hall** gives its 16 early paths their own level and spacing. Strong stereo
  reflections suggest nearby walls, while darker, quieter paths carry the early field
  into the start of the late tail. Position widens the early spacing and reduces
  level and brightness. Resolution controls the tank clock and late spacing, so
  the early path times in seconds follow Position alone. The Flint's rack hall
  provided a live-rig reference, and ValhallaRoom's early
  and late sections provided a control reference. [Flint manual](https://www.strymon.net/manuals/Flint_v2_UserManual_RevC.pdf) ·
  [ValhallaRoom early controls](https://valhalladsp.com/2011/05/18/valhallaroom-the-early-controls/)

- **Space Reverb** (`SlotEffect::GalacticSpace`, `SpaceReverb.h`) feeds six rotating
  stereo allpasses into an eight-line Hadamard FDN. Three quadrature LFOs move the
  final bloom stages and eight more modulate the tank delays. Each feedback path
  includes a decay-calibrated allpass and bass and treble damping. Lower Replace
  reduces the send and extends the nominal mid-band decay up to 38.3 s.
  Resolution scales the tank clock from 25% to 100% of the host rate capped at 48 kHz.
  A fourth-order Butterworth low-pass filters the wet send before downsampling,
  fading out as the clock approaches the host rate. Linear interpolation samples
  the filtered input at fractional clock crossings, and post-tank **Ducking** uses
  the shared `WetDucker` envelope on the dry input.

Timing scales with the host rate; nothing is forced to 44.1 kHz. Pedal Drive and
Distortion and Tube Boost oversample their driven paths; Console Colour runs its core at
2x below 176.4 kHz, and Tape runs its record/playback path at 4x. Peak Limiter and Rotary use the rates described
above. Built-in
effects keep independent left/right histories. A mono NAM stage downmixes once and broadcasts
its result, so stereo effects belong after the last mono capture. With neutral settings, one
NAM stage matches the official NeuralAmpModelerPlugin shell down to resampler rounding; the
opt-in `reference-parity` audit checks WaveNet, LSTM and A2 captures across sample rates and
block sizes (see [tests](build.md#tests)).

## Noise Gate (AI)

`AIGate.h` reuses the Smart Gate's zero-latency resonator bank (96 constant-Q band-passes) and
replaces the learned-profile gain rule with a small recurrent network. About 1500 times a
second (every `round(rate / 1500)` samples) it reads the mean power of each band over the
last interval, runs one dense layer, one GRU layer and one output layer (64 units each, about
37 thousand weights in `AIGateModel.h`) and obtains one gain per band. The gains ramp linearly
to the new values over the next interval and are applied with the Smart Gate's reconstruction,
so equal gains return the scaled input exactly. There is no lookahead, buffering or reported
latency. Decisions follow arriving audio, so a note opening a closed gate can lose initial
energy. An independent causal onset protector bridges clear attacks while the network catches
up. Protect attack blends this protection from Off to full, with a 50% default. Its cost is
passing more abrupt noise bursts; it does not classify the onset as guitar.

Reduction limits the lowest gain, Sensitivity shifts every output of the network before its
sigmoid (plus or minus four units at the ends of the range), and Mix blends with the dry input.
The onset protector compares 0.2 ms and 20 ms power followers, with a fixed -60 dBFS power
regularizer, a 0.1 ms rise, a 3 ms hold and a 5 ms decay. It listens to maximum L/R power,
so one-sided and inverted stereo attacks remain linked. Its strength and Mix ramp over 5 ms;
reset takes the initial controls directly. Detector and protection histories reset explicitly.
Reduction 0 dB and Mix 0% are exactly dry. The spectral gate starts closed after a reset or recall and
does not remember earlier automation. Stereo is linked: both channels share one set of gains
computed from their mean band power, so the image does not move. Unsupported model sizes fall
back to the built-in model, and the inference path allocates nothing.

The optional final gate is the Smart Gate's (`FinalGate.h`) and uses the same slot parameters,
Gate threshold and Gate release. It detects the output after Mix and the onset protector, so
the editor's amber trace and dashed threshold mean the same as in Smart Gate. Off at -100 dB
leaves the output bit-identical. Reduction 0 dB and Mix 0% stay exactly dry before this gate.

x64 uses SSE2 for the bank and the network. Other targets use portable code with the same
summation order and exponential polynomial; ARM has no NEON path yet and costs more CPU there.
Results agree to rounding, not bit for bit, between the two paths.

The weights are a sound identity together with the band definition, the feature scaling and
the control rate. `scripts/ai-gate/` holds the data preparation, training and export code:
clean guitar is mixed with synthetic and recorded noise, the gains predicted from the mixture
are applied to the guitar and noise parts separately, and the loss scores transparency on
notes, depth in pauses, sustain of bands that are still above the noise, and the first 20 ms
after an onset. Data preparation resamples the cleaned GuitarSet recordings to 48 kHz,
matching the model's filter and noise clocks. Its metadata records the source rates and
prepared-array offsets so excerpts retain their timing. Training data and attribution are
in `ThirdPartyNotices.txt`. Replacing the
weights changes how existing rigs sound and needs a changelog entry; from 1.0 it needs a new
mode identity.

## Noise Gate (Smart)

Tracking's parameter default is Fixed, so older states load as Fixed; new insertions and editor
resets start at Follow, and module presets saved before Tracking existed apply Fixed
explicitly. With Protect attack at zero, Fixed retains the original
processing arithmetic. Optional Follow scales
the committed print's level at runtime without changing or publishing its powers. A
control estimator observes the existing stereo-linked band powers about 250 times per
second, smooths normalized powers over 40 ms and compares their lower quartile with the
upper spectrum. It requires 250 ms of spectral agreement; a sudden rise or a coherent
50 ms downward slope holds upward changes for 250 ms. Strongly tonal references and
profiles with too few usable bands remain fixed. These guards reduce ambiguity with
quiet notes; they are not a classifier or a guarantee of sustain preservation.

The temporary power scale stays between 1 and 4 (approximately +6 dB), with a 1 s rise
and 250 ms fall. It scales both band thresholds and global confidence. Switching to
Fixed returns toward unity over 20 ms and then snaps to exact unity. Learn, restore
and reset clear the temporary estimate; the saved profile format is unchanged. The
estimator uses bounded arrays with no allocation or lookahead. Its observation clock
runs across block boundaries. Tracking is a saved, nonautomatable header selector;
older states receive Fixed. Continuous playing and short gaps may prevent adaptation.

Learn reuses raw stereo-linked detector powers to fill bounded time buckets. After enough
history, each band's bucket powers are capped at four times their median before taking a
time-weighted average. Adjacent buckets coalesce during long captures; captures with fewer
than eight complete buckets retain the original mean. This limits brief outliers while
preserving the profile format and all previously committed prints. The final capped estimate
must also pass the silence check before replacing a committed print. The capture workspace
is allocated once in Smart Gate preparation, reused on reset and Learn, and never allocated
or destroyed by processing. Other module types carry only the inactive processor's pointer.

Protect attack compares 0.5 ms and 20 ms raw-power envelopes. A ratio above three triggers
8 ms of opening assistance. While global confidence is below four, the opening pole is
raised to an exponent from one to four according to Protect attack. Gain targets, the
strong-band opening rule, spectral Release and final-gate timing stay unchanged. This is
causal and can also respond to noise bursts. The declared/legacy default is zero; insertion
and editor reset use 100%. Learn moves to the header, leaving its old knob position for
Protect attack. Parameter identity and automation behavior of Learn are unchanged.

The spectral gate learns a per-band noise print during Learn and applies stereo-linked band
gains, so the image does not wobble. A confidence guard relaxes suppression on strong notes and
returns to the learned profile for quiet playing. Learning transitions to dry over 5 ms and
opens the final gate; digital silence and captures shorter than about 300 ms do not replace an
existing valid print, and during a new capture the last completed print remains the recallable
snapshot. Very large or invalid samples are bounded so they cannot poison the filter histories.

The optional final broadband gate (`FinalGate.h`, shared with Noise Gate (AI)) works
independently of the spectral profile, also without learning. It detects the cleaned signal's maximum L/R peak after spectral Mix and before its
own gain (so either channel, including anti-phase input, can open it), applies one linked gain,
and closes along a cubic curve to exact zero over Gate release after a 20 ms hold. Gate release is
always independent of spectral Release, ranges from 1–500 ms and defaults to 40 ms.
The final gate defaults to Off. Older states receive the independent release default;
there is no legacy linked timing or sentinel. It has a fixed 0.5 ms opening ramp, 5 ms
peak-detector decay and 3 dB hysteresis. An enabled gate starts closed after reset or recall to
avoid an initial noise burst; turning it Off reopens it over 0.5 ms. The GR readout estimates
band gain plus gate attenuation, capped at 120 dB; the editor shows a fully closed gate as
closed. Its history shades the measured input-to-output level drop separately from this estimate.

The spectral path retains the original gain curve, global confidence protection, causal
resonator bank, stereo-linked histories and exact neutral paths. The editor's amber history
is the measured peak after spectral Mix and before the final gate.

The opening coefficient depends on energy above the learned floor. At band power ratios up to four times
the sensitivity-adjusted noise threshold, Attack is unchanged. From four to sixteen times,
the coefficient interpolates toward one quarter of that time constant. Only opening gains
use this coefficient; closing gains retain Release. This causal adjustment preserves more
of clear attacks while allowing more energy through abrupt noise bursts. A shorter fixed
Attack can preserve still more transient energy at a further noise-suppression cost. It changes
existing rigs' transient response during 0.x without changing parameter IDs or saved profiles.

With Gate Off, untrained, settled Mix 0 and Reduction 0 pass the exact finite input. Completed
snapshots survive project recall, rig-preset save/load and Copy/Move/Swap; Learn is saved off,
suppressed on rig-preset load and excluded from scenes. Reset preserves the completed print but
clears envelopes and histories. Profiles from older builds that this version cannot read are
rejected without affecting the current sound.

## Tape

An original record/playback tape path that replaces the former Airwindows Tape
engine behind the same module. The layout follows
[Chowdhury's DAFx 2019 paper](https://www.dafx.de/paper-archive/2019/DAFx2019_paper_3.pdf):
record emphasis, a bounded magnetisation bank, playback loss and a low head bump.
The magnetisation bank, voicing and transport are original NAM Grid code.

Record/playback runs at 4x through the shared minimum-phase FIR, dropping to 2x
at 176.4 kHz and up. Wow and
Flutter move the wet read head at the host rate. With both depths at zero, playback
uses the current sample. Drive sets the record level, and the static playback trim
keeps Drive 0 dB near bypass level. Bump 25% uses the voicing's head-bump gain,
and 100% doubles that gain. The controls smooth per sample. Partial Mix blends
linearly using the dry reference through matching FIR filters. Mix 0% at unity
Output is exact dry. The effect uses no lookahead and reports zero latency.

## LoFi Tape Machine

An original transport and degradation effect, not a measured cassette/deck emulation or a
magnetic-hysteresis model; no Dusk/CHOWTape DSP is copied. The transport scales a causal
minimum-offset carrier delay dynamically with Wow and Flutter (from 0.25 ms when static up
to 6.25 ms at maximum depth), modulated by up to 5 ms of wow and 0.35 ms of flutter, with
frequency-selective Wear dropouts that attenuate high frequencies more deeply than bass. Both channels share the transport and
dropout envelope; their audio histories and hiss are independent. With Noise off, a centered
mono input stays mono with no crossfeed. Slower Speed changes bandwidth and modulation rate
rather than performing a lasting playback-speed pitch shift.

The transport display derives pitch from changes in each read-head delay, so automation and the
irregular wow component are represented. History is captured at 100 Hz into fixed storage on the
audio thread and delivered through the meter queue; no UI timer invents movement when audio is
stopped. The two components are shown separately, before Mix.

## Cosmic Echo

| Style | Topology |
| --- | --- |
| Gemini | Sixteen scattering delays |
| Sagittarius | Eight serial stereo allpasses |
| Virgo | Sparse delays with both cuts inside the feedback loop |
| Centaurus | Four serial four-channel allpasses |
| Great Annihilator | A delay stage and three matrix allpasses in global feedback |
| Lyra | Four scattering delays, filters at the output |
| Aurora Hall | Eight filtered feedback loops, each with a short allpass diffuser |
| Pulsar Echo | Four serial stereo delay/diffuser stages, four output taps, end-only cross feedback |
| Binary Bloom | Two coupled eight-line FDNs with different time scales and per-line decay normalization |
| Photon Plate | Stereo input diffusion, cross-coupled allpass/delay tank, seven passive output taps per channel |
| Velvet Chamber, Solstice Hall, Sunken Cathedral | Stereo wall reflections feed three stereo allpasses and eight damped scattering delays. Wall timing, early level, diffusion and tank length distinguish the spaces. |

In the first six styles, Warp, Density, Feedback and modulation keep the source model's per-topology interactions. Time
uses a quadratic dial; Time/Warp automation moves allpass-interpolated reads and can bend the
sounding tail. Style changes fade and clear the old tail. The display is rendered by a private
copy of the DSP whenever a setting changes: a measured impulse response, not an RT60 estimate.
See the [Faust reference](https://faustlibraries.grame.fr/libs/reverbs/#revalhallasupermassive).

Aurora Hall is an original NAM Grid design: Density controls an orthogonal eight-way scattering network and the allpass coefficients inside the loops. Warp spreads clustered main delays; short diffusers retain irregular spacing. Both Aurora Hall and the three Reflection Spaces (Velvet Chamber, Solstice Hall, Sunken Cathedral) apply per-line FDN gain normalization (`pow(baseGain, delay_i / meanDelay)`), a single 60 Hz input high-pass filter, and a normalized 20 Hz loop DC blocker with low-pass damping so long tails retain low-end body evenly across all lines. All delays scale with sample rate and process every host sample. No Airwindows source or undersampling is used. The existing sixteen-line bank supplies eight main delays and eight diffusers. See [Aurora Hall settings](modules/cosmic-echo.md#aurora-hall-echoes-and-washes).

## Granulator

The grain engine follows the granular mode of Mutable Instruments Clouds (MIT), as
packaged in the Parasites firmware and the Overcast MPC plugin, with per-grain randomness
in the spirit of Beads. The modes and the shared Activity / Shape / Filter / Repeats /
Space controls are inspired by the Hologram Microcosm pedal and the Grainbloom MPC plugin
(MIT). No code from any of them is included. The implementation is `dsp/Granulator.h`,
wrapped by `SlotGranulator.h`.

- **Modes are voicings.** `Voice(mode)` returns a fixed table: even or random timing, the
  overlap range Activity sweeps, a Size multiplier, scatter (seconds) and reach (share of
  the buffer), random size, drift, reverse chance, intervals with a chance or a sequence,
  pan spread, diffusion and internal low and high cuts. The knobs mean the same in every
  mode, so a mode change only changes what new grains do. Intervals are octaves and fifths.
- **Shared decisions:** `Scheduler` decides when a grain starts (a phase counter every
  `size / overlap` samples in even modes; a per-sample chance of `overlap / size` while
  fewer than `overlap` grains play in random modes), and `Choose` makes each grain's
  pitch, length, reach, direction and pan. `PreviewCloud` runs both at a reduced rate,
  so the display shows the processor's own behavior.
- **Tempo sync** uses a host division for the spacing between grain launches.
  The scheduler retains fractional phase across samples and tempo changes and
  starts a fresh pulse when sync engages in continuously running modes. Phase is local to the slot. Size and the
  mode's pitch, direction and scatter still apply to each launch.
- **Pick Burst** detects a rising pick against the recent dry-input level across both
  channels. A pick starts or restarts three grain launches. A short lockout and a
  lower re-arm threshold keep sustain from continuously retriggering the burst.
  Freeze holds the read source while the detector keeps listening to live input.
  Rate sets the free spacing and a host division sets synced spacing. The editor
  shows one example burst relative to the pick and one complete pitch cycle for Arp.
- **Buffer and placement:** four seconds of stereo float history at the host rate,
  allocated in `Reset` (a `unique_ptr` in the prepared slot, so other modules pay
  nothing). As in Clouds, a grain at ratio `r` reads `size * r` samples while the record
  head moves `size` further; Position, scatter and reach spread the start over what
  remains, so reads never cross the head. Long grains shorten at high pitch to fit. A
  reversed grain reads the same span from its newest end, moving away from the head.
  Pitched grains add a random offset of up to a quarter grain: without it, even pitched
  grains read evenly spaced positions and partly cancel, up to 12 dB quieter.
- Grains transposed up a fifth or more read the recorded history through a
  40-tap, Blackman-windowed sinc interpolator. The cutoff scales with the
  interval so high input harmonics roll off before faster playback folds them
  into the output. The four shared filter tables are prepared during reset.
  Each pitched grain reserves room on both sides of its read position for the
  filter. Unison, lightly detuned and downward grains use cubic interpolation.
- **Window:** Shape moves the peak of a two-sided Hann window from 3% (percussive)
  through 50% to 97% (swell). Four allpasses per channel add the mode's diffusion.
- **Level:** each channel divides by its smoothed window sum raised to an exponent:
  1 when grains read the same audio in phase, falling to 1/2 as the mode decorrelates
  them (scatter, drift, intervals, reverse, random size). Overlapping grains stay
  within about 5 dB of the input in every mode; sparse settings are quieter because of
  the silence between grains.
- **Filter, Repeats, Space:** Filter is a two-pole TPT low- or high-pass on the grain
  sum, combined with the mode's own cuts and glided in octaves. Repeats passes the
  filtered sum through two one-pole high-passes (20–120 Hz) into the recording via a
  rational soft limiter; its gain at 100% is 0.95, a loop gain of 0.9, so tails decay.
  Space is the Clouds-derived `PlateTank`, fed with the grains only. The diffuser and the
  plate always run, and their blend amounts glide per sample, so changing Mode, Shape or
  Space does not click.
- **Freeze, bypass and Trails:** Freeze stops recording. It is transient performance
  state like Freeze Hold: rigs and scenes store it as off, and while it is held the
  plugin reports an infinite tail. A draining slot records silence even when frozen, so
  a re-enabled slot never plays the old buffer. Drain covers the buffer, the last grain
  and the plate's 8 s decay. Trails let the grains play out.
- **Determinism:** a fixed-seed xorshift generator reseeded in `Reset`; a settled rig
  renders identically for the same input. No latency is added.

## Capture effects

Freeze's Capture is the source window. It repeats every Capture minus the effective
Crossfade, bounded to a quarter of the window: 500 ms Capture and 20 ms Crossfade repeat every
480 ms. Stutter keeps the requested Window period and fades through zero even at 100% Gate
length. Reverse Delay plays backwards across two 50%-overlapped Hann-windowed read heads
with a 70 Hz feedback high-pass filter. Captured audio is transient and never saved in presets.

## Cabinet IR

A mono WAV loads through NAM's IR loader and the [adaptive convolver](modules/ir-processing.md), which
switches between direct and FFT convolution with zero added latency. Output 0 dB gives unity
gain for a unit impulse at the IR's native rate; the -18 dB default is the upstream NAM
cabinet headroom convention. IRs are not normalized. WAV parsing, resampling, history
allocation and prewarming happen off the audio thread; an invalid load keeps the current
selection, and a missing file keeps its path for relinking while the slot passes audio.

## A2 Full / Lite

Captures that Core reports as slimmable offer **A2 Lite**. Changing the size reloads and
prepares the model outside the audio thread and switches through the slot's normal fade, as
the [Core size API](https://github.com/sdatkinson/NeuralAmpModelerCore/blob/main/NAM/slimmable.h)
is not real-time safe. Every slot's `Full Quality` parameter stores the choice; requests from
the editor or host automation apply on the idle thread and may coalesce. Fixed-size captures
have no Lite mode. New slots start at Full Quality; the official shell's Slim control starts
at its smallest submodel, so A2 captures do not match it at default settings.

## Real-time behavior, latency and tails

Preparation, allocation and destruction happen outside the audio callback through the
prepared-slot exchange. Audio uses fixed storage, smoothed controls and bounded feedback.
5 ms fades cover bypass and replacement. Delay, reverb and modulation histories drain with
silence after bypass and then suspend: a muted delay stops writing feedback and clears its
8.1-second buffer in about nine seconds, reverbs drain for 30 seconds, modulation for 70 ms.
No callback clears a whole delay ring at once.

Built-in effects have no block buffering and report zero host compensation latency;
oversampled modules use causal filters without lookahead, so their dry, clean-low and bypass paths
pass through unshifted.
Delay, reverb and vibrato (8 ms center delay) delay the effected signal on purpose; that
effect time is not compensated. NAM sample-rate conversion reports its own latency, and
parallel lanes are aligned to the longer one. Host tail reporting follows serial and parallel
placement but caps the automatic tail at 60 seconds for the whole plugin; very long synced
echoes at high feedback can ring past it, so render a longer range for those.

Tests cover 44.1–192 kHz, variable blocks down to one frame, parameter extremes, finite
output, block-size independence, zero audio-thread allocation, echo timing, reverb decay,
bypass draining and reset, and project recall and editor gestures for every module in the
native editor. See [build.md](build.md) for the commands. Listening and host validation are
tracked in the [release checklist](release-checklist.md).

## Audition renders

The `nam-fx-audition` target renders one `.ngrid` preset and paired WAVs per
effect style, plus `measurements.csv`, for example:

```powershell
cmake --build build/windows/release --config Release --target nam-grid-clap nam-fx-audition
& .\build\windows\release\NeuralAmpModeler\Release\nam-fx-audition.exe .\build\windows\release\out\nam-grid.clap .\tmp\cosmic-audition cosmic
```

Output goes to the directory passed to the exporter; `tmp/` is gitignored.
These renders are generated developer artifacts: they are not checked in or
copied into release archives.

Pass `factory` instead of `cosmic` to export every factory module recipe at its
actual Mix and Output settings. It writes a full `.ngrid`, an eight-second mixed
impulse response and a synthetic-pluck WAV pair per recipe (quiet and 12 dB hotter
input), plus `factory-measurements.csv` with input gain, peak, last-half-second
tail RMS and single-render CPU timing at 48 kHz/128 frames.

Delays and reverbs also export `<label>-wet-impulse.wav`: Mix is set to 100%,
with one second of silence before a 0.1-amplitude impulse and 60 seconds of
response. Use this longer isolated wet response for decay estimates; the mixed
response remains useful for echo/dry ratios. Set `NAM_AUDITION_MODULE` to an exact
module name, such as `Digital Delay`, to render only that module's recipes.

To audition on a real instrument, set `NAM_AUDITION_GUITAR` to raw little-endian
float32 mono audio at 48 kHz, for example a guitar DI. Optionally set
`NAM_AUDITION_CAPTURE` to a `.nam` amp capture, which goes in Pre 4. The exporter
then writes `reference-guitar.wav` through the bare chain and one
`<label>-guitar.wav` per recipe. Drives, EQs, compressors and other pre-amp
modules render in Pre 1, before the capture. Delays, reverbs, chorus-type
modulation and mix tools render in Post 1, after it. Compare each render with the
reference for level, tone, echo timing and modulation rate.

The filenames use module/catalog positions for this export only; they are not
saved preset identities. The exporter isolates `NAM_GRID_HOME`, opens no audio
device, and does not install the rendered rigs. The synthetic measurements screen for
silence, non-finite output, excessive gain and runaway feedback; the guitar renders
show behavior on one instrument and input level. Neither replaces listening.

## Dynamic EQ

In **Bell** mode, a normalized TPT band-pass feeds a stereo-linked max-power
detector whose RMS window spans about two periods of the band frequency
(0.5 to 25 ms): high bands react to pick bursts, and low bands do not modulate
their own cycles. **Low shelf** and **High shelf** modes switch the detector to
second-order Butterworth low-pass and high-pass filters at `Frequency` while
applying symmetric bilinear TPT shelf filters (`dsp/PeakingEQ.h`). A 4:1
reduction curve with a 6 dB quadratic soft knee around Threshold applies up to
Range; Attack and Release smooth reduction. Shape transitions crossfade cleanly
to dry over 10 ms and clear filter state at zero wet blend. The Bell audio section
uses denominator damping `k / sqrt(G)` for centre gain `G`, so its half-depth
bandwidth stays consistent as cuts deepen. Range zero or Mix zero at unity
Output is exactly dry. The reduction meter reports blended centre attenuation; the
display models the same digital Bell or Shelf response and Mix. There is no
lookahead or reported latency.

## Shared DSP upgrades (Parametric EQ & Cubic Delay Interpolation)

- **Guitar EQ & Cut EQ (`SlotEQ.h`):** Guitar EQ retains its independent three-band
  `Active` path bit-identically (including for NAM slots) and adds `Blackface`
  (AB763), `Plexi` (1959), and `Top Boost` (AC30) passive three-pole RC tone stacks
  (original bilinear discretization of the passive TMB network topology from
  Yeh & Smith, DAFx-06), loudness-normalized at noon with `Mid freq` scaling the
  network register around 800 Hz and 10 ms voicing crossfades. Cut EQ adds
  selectable 6 / 12 / 18 / 24 dB/oct Butterworth high- and low-pass cascades
  (1-pole, 2-pole, 1+2-pole, and two-biquad 4-pole sections aligned to -3.01 dB
  at cutoff, defaulting to 12 dB/oct) with 10 ms slope crossfades.
- **Parametric EQ (`SlotUtility.h`):** The main bell and notch bands use
  per-sample zero-delay trapezoidal SVF equations (`grid_peaking::Coefficients`
  and `MakeNotch` in `dsp/PeakingEQ.h`) driven by per-sample smoothed parameters,
  eliminating 16-sample coefficient stepping at extreme `Q` values up to 20 while
  preserving settled transfer-function parity and exact dry bypass at 0 dB.
  Smoothed `uEQOutput` trim applies in `NAMStage` and `EQResponse` via the
  module's `Output` detail page.
- **Volume Pedal, Wah, and Auto Swell (`SlotUtility.h`, `SlotGuitarEffects.h`, `NeuralAmpModeler.cpp`):**
  MIDI CC messages broadcast to every Volume Pedal and Wah slot configured to the same CC (directly in CLAP/standalone and via primary-slot relay under VST3), while Volume Pedal's `Invert` header switch reverses travel (`1 - position`) for single-pedal parallel A/B crossfades. Wah adds `Crybaby` and `Vox` high-pass-biased voicings (combining the SVF high-pass and ADAA1-saturated band-pass outputs with position-dependent Q and 10 ms voicing crossfades) plus direct `MIDI CC` control. Auto Swell adds `Onset` retrigger mode with a 120 Hz 1-pole Butterworth detector high-pass filter and fast/slow onset-ratio re-arming (5 ms legato dip) while keeping `Gate` mode bit-identical.
- **Cubic delay interpolation (`SlotTimeEffects.h`, `StereoUtility.h`):** Moving
  and fractional delay taps across modulated delays, choruses, LoFi Tape, Shimmer,
  Frequency Shifter, Dual Delay, Multi-head Tape, and Utility Skew/Fine delay use
  four-point Catmull-Rom cubic interpolation (`BasicDelayLine::ReadSmooth`, falling
  back safely below 2 samples, and causal 3-point Lagrange below 1 sample in
  `StereoUtility`) to avoid half-sample `-3 dB` HF rolloff at `fs/4`.

The implementation is original MIT code derived from published mathematical
equations, with no external runtime or copied plugin code. The filter reference
is [Andrew Simper's TPT SVF derivation](https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf).

## Transient Shaper

A stereo-linked 3 ms power average feeds a peak envelope (0.5 ms attack, 25 ms
release). Two followers derived from it are compared in dB, so the action does
not depend on input level and a steady note gives no difference. The attack
detector compares the envelope with a copy that rises over 15 ms and falls with
it, so its difference covers the first milliseconds of a note. The sustain
detector compares a copy that holds each note's peak and falls with Recovery
against the envelope, so its difference grows as the note decays; a rise of
3 dB over the slow copy re-arms the hold, so Sustain follows the current note
rather than the previous peak. Sensitivity maps a 12 dB to 1.5 dB difference
onto full action. Attack and Sustain contribute bounded gain in dB, smoothed
over 0.3/2 ms followed by a 1 ms gain pole. A quiet guard fades the action
between -80 and -60 dBFS power.

Neutral Attack/Sustain and Mix zero are exactly dry at unity Output. No audio
is buffered and there is no lookahead or compensation latency, so the first
milliseconds of an attack pass before the boost or cut builds. It shapes the
existing decay rather than synthesizing sustain. This is an original MIT
design, not a circuit model or an SPL algorithm port.

## Harmonic Tremolo

Harmonic Tremolo runs in the shared modulation engine, so Rate, Tempo sync,
Stereo phase and Mix behave as in Auto Tremolo. A critically damped (Q 0.5)
TPT low-pass at Crossover forms the bass band; the treble band is the exact
remainder, so the bands always sum to the input and Depth 0 is the input
itself. Two gains in opposite phase dip the bands in turn, shaped by the same
tanh pulse as Auto Tremolo. Early-1960s split-band amp tremolos used separate
filters near 150 Hz and 650 Hz; one complementary split near their geometric
middle keeps the alternation without their fixed mid scoop. An additive
**Brownface** voicing runs two cascaded 1-pole TPT RC low-pass stages (−90° at
Crossover) against two cascaded 1-pole TPT RC high-pass stages (+90° at
Crossover) for a true 180° sweeping phase-cancellation notch while keeping
Depth 0 transparent. Crossover updates
on a 16-sample schedule from a smoothed control. No latency is added.

## Multiband Dynamics

Linkwitz-Riley 24 dB/octave crossovers (two cascaded TPT Butterworth sections)
split three bands; the low band also passes the high split's second-order
allpass, so the unprocessed bands sum to a flat-magnitude allpass of the input.
Depth blends each band's gain towards unity rather than mixing with the raw
input, so both paths share one phase response and partial Depth never comb
filters. Depth 0 is that allpass sum regardless of the other controls.

Each band has a stereo-linked max-power detector with attack/release of
48/280 ms (low), 22/280 ms (mid) and 13.5/130 ms (high) at Time 100%. Threshold
applies to the mid band; the low and high bands are offset by -3 and -10 dB.
Above a band's threshold the gain falls with a ratio of 20^(Downward); more
than 12 dB below it the gain rises with a ratio of 4^(Upward), limited to
+18 dB and faded out between -60 and -75 dBFS. Gains update every 8 samples
and ramp linearly in between. No lookahead or latency.

Low split, High split and Threshold are display controls: saved, automatable
parameters edited by dragging in the module display instead of knobs
(`effect_presentation::DisplayControl`). They are left out of the knob grid,
the modulation matrix and the docs control tables.

The workflow follows the parallel up/down multiband approach popularised by
Ableton's "OTT" Multiband Dynamics preset and Xfer OTT; this is an original
implementation, not a port of either.

## Graphic EQ

Seven symmetric TPT peaking bells in series use Q from half the span to their
neighbouring bands, about one octave on the Guitar voicing. Denominator damping
`k / sqrt(G)` makes opposite dB settings reciprocal, with matching boost/cut
bandwidth. The shared peaking equations live in `dsp/PeakingEQ.h`. Histories always
run; flat sliders with Level 0 return input exactly. Voicing selects three centre
sets (`GraphicEQVoicing.h`, shared with labels and response); changes glide in
octaves with a 10 ms time constant. Coefficient targets update every 16 samples
from smoothed gains and interpolate between updates. The display includes the
same bilinear frequency warping as the audio. No latency.

## Signal Monitor

The on-demand Signal Monitor is transient editor state, with no host parameters
or saved rig fields. A block-boundary request selects input (after IN), one physical
slot output, or final host output (after DC blocking, OUT gain and tuner mute).
The audible grid copies the selected slot's output independently of its module,
empty/bypass state or modulation quantum. Only one tap accumulates stereo peak,
energy and cross-product; bounded packets carry a generation so queued data from
an earlier selection cannot contaminate a newly opened view. Point and rig changes
clear the capture. Closed editors and closed panels skip this measurement work.
The UI calculates RMS/correlation with 300 ms exponential averaging; FFTs and
drawing also run on the UI thread. Capture buffers are allocated off audio.

The UI draws the spectrum at 384 log-spaced points: wide bands keep their loudest
bin, while low points interpolate inside one 4096-point FFT bin. A 6-second power
average, updated only while the spectrum is above the floor, feeds the resonance
markers: local maxima at least 6 dB above the mean of the surrounding third-octaves,
strongest three, a third-octave apart. Level history uses 50 ms columns of received
audio frames, not packet timing, keeping the louder channel's sample peak and RMS
for 20 seconds of monitoring. A packet that spans a column edge marks both columns
with its peak.
Closing the panel or editor stops its analysis. Reopening or selecting another
point resets history. DSP tests compare every slot tap to the existing follower
tap and verify exact audio identity with zero audio allocations.

## Pitch Shift

`SlotPitchShift.h` implements one fixed-interval stereo voice. `Classic` uses fractional moving read heads with a four-millisecond Hann crossfade at history jumps. `Tight` uses short grains for downward shifts and tracks a fast/slow peak envelope to defer splices across pick transients while safety headroom remains. Increasing the upward ratio extends each overlap to as much as 12 ms and searches farther back in the history, reducing the sound of repeated splices. `Smooth` extends the grain window (up to 85 ms, 14 ms Hann crossfade) with wider waveform-matching correlation spacing for cleaner polyphonic chords. A bounded search over past stereo waveforms aligns each new grain; no note/key detector or future samples are needed. Both channels share read positions and overlap weights, preserving channel isolation and inverted stereo. Delay storage is allocated in Reset; processing and transition searches allocate nothing.

Interval and Fine tune glide through the shared control smoother. Mix is linear, Output follows the blend, and removing the interval crossfades back to the direct voice. Mix zero at unity Output is exact dry; neutral unison at maximum High cut is also direct. A fourth-order Butterworth source low-pass reduces bandwidth before upward resampling; two wet output poles soften the shifted voice. All filters are causal and the dry path is unfiltered.

The musical wet delay varies with grain position, roughly a few to fifty milliseconds. Reported compensation latency is zero; the module contributes a conservative short tail allowance. Grain matching reduces steady-note cancellations but does not make chord/transient shifting transparent. Pitch shifting changes the spectrum intentionally: the aliasing audit is diagnostic and needs interpretation alongside pitch-accuracy and playing checks. The implementation is original NAM Grid MIT code; existing Shimmer and Frequency Shifter engines are unchanged.
