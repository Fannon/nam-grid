# Dynamics

Compression, transient shaping and limiting. For noise gating and reduction, see [Gate](gate.md).

| Module | In short |
| --- | --- |
| [Pedal Comp](#pedal-comp) | Guitar sustain pedal: Sustain evens out notes, Blend keeps the pick, Pickup suits your guitar. |
| [Smooth Compressor](#smooth-compressor) | Gentle leveling; Attack preserves pick, Makeup restores level. |
| [Punch Compressor](#punch-compressor) | Firmer compression; slow Attack and parallel Mix retain punch. |
| [Opto Compressor](#opto-compressor) | Slow program-dependent optical leveling with a two-stage release. |
| [Butter Comp](#butter-comp) | Stereo-linked leveling for picks and chords, with optional warmth and parallel Mix. |
| [Outboard Channel](#outboard-channel) | Channel strip: cuts, compression and saturation in one module. |
| [Transient Shaper](#transient-shaper) | Attack shapes the pick, Sustain the decay; works at any input level. |
| [Multiband Dynamics](#multiband-dynamics) | Three-band upward and downward compression; drag the display to set splits and Threshold. |
| [Peak Limiter](#peak-limiter) | Fast peak control; Ceiling and Release set grip and recovery. |

## Pedal Comp

![Pedal Comp editor](../screenshots/modules/pedal-comp.png)

A guitar compressor in the spirit of sustain pedals, for electric and acoustic guitar. One
**Sustain** knob sets how much it evens out your playing; the level follows automatically, so
a typical note stays about as loud as bypass while quiet notes and decaying tails come up.
Its Sustain range and timing were calibrated against recordings of a Ross-type compressor pedal.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Sustain** | 0–100% | 40% | Amount of compression, over the range of a classic sustain pedal's knob. 0% only catches the hardest picks; at 100% loud notes come down by about 7 dB more than quiet ones. |
| **Attack** | Fast / Slow | Slow | **Fast** clamps the pick for the classic snappy, squashed pedal sound. **Slow** lets about 20 ms of pick through first, which sounds more natural. |
| **Body / Pick** | -100 to +100% | 0% | What the compressor reacts to; the tone itself never changes. Toward **Pick** it smooths bright pick attacks and lets low notes bloom; toward **Body** it keeps the pick snap and evens out loud low strings. |
| **Level** | -12 to +12 dB | 0 dB | Final level. |
| **Blend** | 0–100% | 70% | Mixes dry guitar back in for a natural attack with compressed sustain underneath. |

In the header:

- **Pickup** (Single coil, Humbucker, Acoustic; starts at Humbucker) tells the detector what to expect. It never changes the tone. Single coil is about 5 dB more sensitive than Humbucker. **Acoustic** is for piezo, transducer and other acoustic pickups: it follows the body of each note rather than every pick spike and ignores body boom and piezo quack, so strumming does not pump.

**Display:** The settled compression curve for steady notes, with a dot at the live input, the gain reduction bar and the input/output history.

**Presets:** Light always-on, Snappy clean picking, Long lead notes and Acoustic strumming. Presets keep your Pickup choice, except Acoustic strumming, which selects Acoustic.

**Tips:**

- Start with the default and listen to note tails. If the pick sounds choked, switch Attack to Slow, lower Blend or turn Body / Pick toward Body.
- Sustain is calibrated for ordinary interface gain staging, with normal playing peaking around -9 dBFS on a DAW meter. Keep your input set for your captures; if Sustain barely does anything, choose Single coil or raise Sustain, and if it squashes even at low Sustain, choose Humbucker.
- Release follows your playing: after a short pick it recovers quickly, after a long held note it eases back over about a second.
- Like any sustainer, it raises the noise between notes along with the tails. If that bothers you, add a gate after it; a gate before it would cut the tails it is sustaining.

## Smooth Compressor

![Smooth Compressor editor](../screenshots/modules/smooth-compressor.png)

Optical-style 15 ms RMS compressor starting with gentle 2.5:1 compression and a soft 9 dB knee for smooth leveling and sustain. Short peaks recover quickly. Sustained chords build up more gain reduction in the slow release stage, so the level comes back gradually between phrases.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Threshold** | -48 to 0 dB | -24 dB | Level above which compression starts. |
| **Release** | 40–600 ms | 150 ms | How quickly compression lets go after a loud note; a slower optical memory follows sustained notes. |
| **Makeup** | 0–18 dB | 6 dB | Level compensation after compression; compare with bypass at similar loudness. |
| **Attack** | 0.5–50 ms | 10 ms | How quickly compression catches a note. Slower attack lets more pick transient through. |
| **Ratio** | 1–20:1 | 2.5:1 | Compression ratio above the fixed 9 dB knee; 2.5:1 retains the original Smooth response. |
| **Detector cut** | 0–500 Hz | 0 Hz | 12 dB/oct high-pass removing bass only from the compressor detector, preserving audible lows; zero is off. |
| **Mix** | 0–100% | 100% | Balance between dry sound and effect. |

**Display:** The steady-tone RMS compression curve (against peak input) with a dot at the live input, and the history before makeup.

**Presets:** Clean guitar leveling and Even bass notes.

**Tips:**

- Lower Threshold until the gain reduction reads 3 to 6 dB on normal playing, then match loudness with Makeup.

## Punch Compressor

![Punch Compressor editor](../screenshots/modules/punch-compressor.png)

Peak-hold VCA-style compressor starting with firmer 4:1 compression, a 3 dB knee, and a slower default attack. Strong picks get a little extra time before the compressor grips the body of the note. A 4 ms peak hold prevents low-note ripple, and program-adaptive release snaps back faster after short transients than after sustained chords. Mix gives parallel compression.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Threshold** | -48 to 0 dB | -18 dB | Level above which compression starts. |
| **Release** | 40–600 ms | 100 ms | Base recovery after loud notes; short pick transients recover faster than sustained chords. |
| **Makeup** | 0–18 dB | 2 dB | Level compensation after compression; compare with bypass at similar loudness. |
| **Attack** | 0.5–50 ms | 25 ms | Use 0.5–1 ms to catch peaks. From 1 to 6 ms the compressor gradually lets more of a hard pick through. Longer settings keep that emphasis and slow the attack further. |
| **Ratio** | 1–20:1 | 4:1 | Compression ratio above the fixed 3 dB knee; 4:1 retains the original Punch response. |
| **Detector cut** | 0–500 Hz | 0 Hz | 12 dB/oct high-pass removing bass only from the compressor detector, preserving audible lows; zero is off. |
| **Mix** | 0–100% | 80% | Balance between dry sound and effect. |

**Display:** The compression curve with a dot at the live input, and the history before makeup.

**Presets:** Tight picking and Parallel punch.

**Tips:**

- Keep Attack around 20 to 30 ms to let the pick through, and use Mix to bring back dynamics.

## Opto Compressor

Slow RMS optical-style leveling with a wide 12 dB knee and a deliberately slow, program-scaled attack. Its gain reduction has two release stages: a fast envelope recovers promptly after short peaks, while a slow memory envelope holds gain down after sustained loud passages and lets go over seconds. Steady tones settle on the same RMS curve the display shows.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Threshold** | -48 to 0 dB | -20 dB | Level above which leveling starts. |
| **Release** | 40–600 ms | 300 ms | Base for both release stages; the slow memory stage runs several times longer, so held chords keep the level steadier between phrases. |
| **Makeup** | 0–18 dB | 3 dB | Level compensation after leveling. |
| **Attack** | 0.5–50 ms | 10 ms | Scaled internally to a slower optical attack (about 6–120 ms effective); higher values let more transient through. |
| **Ratio** | 1–10:1 | 3:1 | Leveling firmness above the fixed 12 dB knee. |
| **Detector cut** | 0–500 Hz | 0 Hz | High-pass in the detector only, so bass does not drive the leveling as hard. |
| **Mix** | 0–100% | 100% | Parallel dry/wet blend. |

**Display:** The steady-tone RMS leveling curve with a dot at the live input, and the history before makeup.

**Presets:** Steady vocal ride, Slow bass leveling and Gentle bus settle.

**Tips:**

- Lower Threshold until gain reduction moves gently on sustained playing, then leave short picks alone — the slow attack is the point.
- If pumping appears on bass-heavy material, raise Detector cut before shortening Release.

## Butter Comp

![Butter Comp editor](../screenshots/modules/butter-comp.png)

Butter Comp evens out picks before an amp and holds a stereo rig together after chorus or delay. A loud note on either side turns both sides down equally. An 85 Hz filter in the detector lets low strings ring without rolling bass out of the guitar signal.

The **Style** selector in the header starts on **Silk** for clean leveling. **Cream** brings out even harmonics as compression builds. **Snap** catches the pick and recovers sooner between strums, with a lighter harmonic edge.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Compress** | 0–100% | 35% | Turn up to bring more of the note into compression. At 0% the cell passes dry audio. Automatic makeup fades out below −58 dBFS. |
| **Speed** | 0–100% | 50% | Turn up for quicker attack and recovery between picks. Turn down for a slower response to sustained chords. |
| **Output** | -18 to +6 dB | -1 dB | Final level. Match bypass volume before judging compression. |
| **Mix** | 0–100% | 100% | Parallel blend of dry and compressed sound. |

**Display:** Gain reduction, input and output over time.

**Presets:** Silk leveling, Cream sustain, Snap rhythm and Thick parallel.

Makeup uses a fixed guitar-level reference. Hot post-amp signals receive more reduction,
so raise Output to match bypass loudness when needed.

## Outboard Channel

![Outboard Channel editor](../screenshots/modules/outboard-channel.png)

Low and high cuts feed a stereo-linked soft-knee compressor, followed by soft saturation. The cuts and compressor use relative amounts rather than Hz or milliseconds.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Input** | -18–18 dB | 0 dB | Level into the complete strip, independent of final Output and the parallel dry path. |
| **Low cut** | 0–100% | 0% | Removes low end; 0% is off. A relative amount, not a frequency. |
| **High cut** | 0–100% | 100% | Removes highs; 100% is open, lower is darker. A relative amount, not a frequency. |
| **Compress** | 0–100% | 20% | Compression amount; a relative intensity rather than a threshold or ratio. |
| **Comp speed** | 0–100% | 25% | Recovery speed; higher recovers faster. A relative amount, not a time. |
| **Saturate** | 0–100% | 15% | Soft saturation after compression. At 0% the saturation is off. |
| **Output** | -18 to +6 dB | 0 dB | Final level. Match bypass volume before judging compression. |
| **Mix** | 0–100% | 100% | Parallel blend of dry and compressed sound. |

**Display:** The cuts over the output spectrum and gain-reduction history on a 0–16 dB scale. The title shows the live gain reduction; hover over the graph for its explanation.

**Presets:** Tight rhythm bus trims boom and fizz from a high-gain rhythm and evens out palm mutes. Clean parallel glue levels clean parts while the dry blend keeps each pick attack. Pushed lead compresses and saturates harder for a forward, sustaining solo. Each stays close to bypass loudness. Its Input assumes guitar level after an amp and cab; turn Input down for hot signals, or up for quiet ones.

## Transient Shaper

![Transient Shaper editor](../screenshots/modules/transient-shaper.png)

Shapes the start and the decay of each note independently. Attack boosts or softens the first milliseconds after you pick; Sustain raises or shortens the note as it fades. Unlike a compressor, it has no threshold: it follows changes in level, so the same settings work on a DI, after an amp or on bass. It adds no latency, so it reacts to a pick rather than anticipating it.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Attack** | -12 to +12 dB | 3 dB | Boost or soften the first milliseconds of each picked note. |
| **Sustain** | -12 to +12 dB | -1 dB | Raise or reduce each note as it decays. Raising it also raises noise between notes. |
| **Recovery** | 20–500 ms | 100 ms | How long a note's peak is remembered. Longer values let Sustain act more strongly on slow decays. |
| **Sensitivity** | 0–100% | 50% | How small a change in level counts as a full attack or decay. |
| **Output** | -24 to +12 dB | 0 dB | Final level after Mix. Attack boosts raise peaks, so leave headroom. |
| **Mix** | 0–100% | 100% | Balance between dry and shaped sound; zero is exactly dry at 0 dB Output. |

**Display:** Input and output level over time. Attack boosts show as output peaks above the input; Sustain cuts as tails below it. The footer meter shows cuts only.

**Presets:** Defined picking, Soft acoustic, Tight palm mutes and Gentle note sustain.
Gentle note sustain leaves Attack neutral and blends a restrained decay lift with
the dry sound; use it on held guitar or bass notes rather than to emphasize the pick.

**Tips:**

- Place it before a drive or amp capture to change how hard each pick hits the gain stage, or after the amp to change the finished sound.
- Sustain shapes decays that already exist; for more sustain at the amp, use a compressor before it.

## Multiband Dynamics

![Multiband Dynamics editor](../screenshots/modules/multiband-dynamics.png)

Splits the sound into low, mid and high bands and compresses each one on its own, in both directions: loud passages are pushed down, quiet ones brought up. At full settings this is the dense, "over the top" multiband sound; with Upward at zero it is a regular multiband compressor that evens out boomy lows or spiky highs without pumping the rest. Mix (called Depth in host automation) blends the result with the dry sound for parallel compression.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Mix** | 0–100% | 40% | Blend of the processed bands with the dry sound. 100% is fully processed. |
| **Down comp** | 0–100% | 50% | How hard each band is pushed down above its threshold, from 1:1 to 20:1. |
| **Up comp** | 0–100% | 40% | How much quiet passages in each band are raised, from 1:1 to 4:1. Zero gives a regular multiband compressor. |
| **Time scale** | 10–1000% | 100% | Scales every band's attack and release; lower values react faster and pump more. |
| **Low gain** | -12 to +12 dB | 0 dB | Level of the low band after its compression. |
| **Mid gain** | -12 to +12 dB | 0 dB | Level of the mid band after its compression. |
| **High gain** | -12 to +12 dB | 0 dB | Level of the high band after its compression. |
| **Output** | -24 to +12 dB | 2 dB | Final level after Mix. Match bypass loudness when comparing. |

Down comp, Up comp and Time scale apply to all three bands. Each band has its own detector, so a loud bass note can trigger low-band compression without the same gain change in the mids and highs. Low/Mid/High gain are output trims after compression; they do not drive the detectors. Mix blends those processed bands with dry, then Output adjusts the final level. At Mix 0%, band gain and compression have no effect.

In the display:

- **Low split** (40–1000 Hz; starts at 150 Hz) and **High split** (1000–12000 Hz; starts at 2500 Hz): drag the vertical lines to move where the bands divide.
- **Threshold** (-60 to 0 dB; starts at -30 dB): drag up or down anywhere else. It is the mid band's threshold; the low and high bands sit 3 and 10 dB lower, following a guitar's typical spectrum. Upward compression starts 12 dB below each band's threshold.
- Double-click resets the nearest split, or Threshold. All three are saved with the rig and can be automated in your DAW.

Downward and Upward map to ratios exponentially: Downward 50% is about 4.5:1, Upward 50% is 2:1. Upward gain is limited to +18 dB and fades out below -60 dBFS, so silence and hiss between notes are not raised. The detectors have no lookahead, so the start of a sudden note passes before a band's gain changes; heavy upward settings can raise peaks.

**Display:** LOW, MID and HIGH show independent detector levels as grey bars, with a bright marker at the level after dynamic gain. Each band shows its own downward threshold (solid amber) and upward threshold (dashed blue); inactive compression directions hide their lines and shaded regions. The numbers under each band name are its downward / upward thresholds in dBFS. Below, GR means gain reduction and Lift means upward gain, in dB; the signed meter extends left for reduction and right for lift. These readings precede band output gains, Mix and Output. Drag the vertical dividers to set the crossovers; their labels show the split frequencies.

**Presets:** Start with Gentle glue for downward-only leveling. Fast and tight reacts sooner; Clean sparkle lifts quieter detail. Over the top is the deliberately extreme choice. Selecting any factory preset restores its Threshold and splits as well as the knobs. Fast and tight uses 120 Hz / 3 kHz; the other recipes use 150 Hz / 2.5 kHz, all with a -30 dB threshold reference.

**Tips:**

- Set Threshold first: play your loudest part and drag until the mid band's GR meter shows a few dB.
- Like any zero-latency crossover, the bands shift phase around the splits. Mix blends with a matching dry signal, so partial Mix never comb filters, but a parallel lane without this module can.

## Peak Limiter

![Peak Limiter editor](../screenshots/modules/peak-limiter.png)

Peak control for the end of the rig. The header **Mode** starts on **Limiter**, which uses
a short attack, peak hold and two recovery times to keep low notes steady. **Clipper**
shapes peaks directly for a more driven sound. Both modes oversample their nonlinear
paths. Clipper leaves up to 1.5 dB of headroom on fast transitions to reduce
intersample overshoot. Reconstruction trim keeps output samples under Ceiling.
Intersample peaks between those samples can still exceed it. The resampling filters shift phase even
below the ceiling, so parallel blending can change the high-frequency response.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Input** | 0–24 dB | 0 dB | Gain before clipping and limiting; pushes the signal into the selected ceiling. |
| **Ceiling** | -24 to 0 dB | -1 dB | Peak target. With no lookahead, it is not a guaranteed true-peak ceiling. |
| **Release** | 10–500 ms | 75 ms | How quickly gain recovers after a loud peak; short settings can sound more aggressive. |
| **Clip** | 0–100% | 0% | Soft-clips peaks from 3 dB below the ceiling before limiting, so the gain moves less on fast transients. Adds harmonics; 0% is off. |

**Display:** Input and output level history. The red strip marks intervals where
the oversampled input crossed Ceiling after Input gain. Amber shading shows gain
reduction. The dashed line shows the current threshold on the input scale.
Turning Input or Ceiling leaves earlier red marks in place.

**Presets:** Louder, controlled and Rounded clipper. Leave Input at zero for light peak protection.

**Tips:**

- Use it last in Post to protect your DAW from peaks; keep Clip low for clean tones.
