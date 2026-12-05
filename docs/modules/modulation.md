# Modulation

Chorus, flanger, phaser, tremolo, rotary and ring modulation.

| Module | In short |
| --- | --- |
| [Chorus](#chorus) | Dry plus moving delay; Depth adds detune, Spread separates voices. |
| [Juno Chorus](#juno-chorus) | Mode chooses one or both moving voices; Brightness softens their wet tone. |
| [Flanger](#flanger) | Swept comb notches; Feedback sharpens them. |
| [Phaser](#phaser) | Selectable phase stages; Feedback deepens the resonant swirl. |
| [Auto Tremolo](#auto-tremolo) | Rate sets pulses, Depth sets dips; Pulse / feel adds sharper motion. |
| [Harmonic Tremolo](#harmonic-tremolo) | Bass and treble pulse in turn, the swirling brown-panel amp tremolo. |
| [Vibrato](#vibrato) | Fully wet pitch motion; Rate and Depth set speed and excursion. |
| [Rotary](#rotary) | Fast switches the rotation speed; Ramp time sets the transition. |
| [Uni-Vibe](#uni-vibe) | Uneven phase sweep; Vibrato mode removes the dry blend. |
| [Ring Modulator](#ring-modulator) | Frequency and Depth create metallic sidebands; Mix restores dry tone. |

## Chorus

![Chorus editor](../screenshots/modules/chorus.png)

A wide, moving chorus. Texture adds warmth and less regular motion; Spread separates the left and right voices.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Rate** | 0.05–10 Hz | 0.8 Hz | Speed of the modulation cycle. |
| **Depth** | 0–100% | 35% | Width of the pitch, delay or filter sweep. |
| **Texture** | 0–100% | 0% | Warmer tone and more uneven pitch movement; zero keeps a smooth sine sweep. |
| **Base delay** | 8–35 ms | 11 ms | Base delay around which chorus moves; shorter settings give tighter thickening. |
| **Spread** | 0–100% | 75% | Phase offset between left and right chorus voices; zero is centered, 100 is opposite motion. |
| **Mix** | 0–100% | 40% | Balance between dry sound and effect. |

In the header:

- **Tempo sync** locks Rate to your DAW tempo; **Division** then sets it in note values. See [tempo sync](README.md#tempo-sync).
- **Voices** (1 voice / 3 voices; starts at 1 voice) **3 voices** adds two more moving delays a third of a cycle apart, at slightly different depths and delays, for a lusher, denser chorus at the same overall level. Spread and Texture apply to every voice.

**Display:** The left and right delay times over two seconds.

## Juno Chorus

![Juno Chorus editor](../screenshots/modules/juno-chorus.png)

Classic Juno-style chorus from a subtle single voice to the combined shimmer, plus a fast, shallow I+II vintage mode based on Juno-60 measurements.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Brightness** | 0–100% | 80% | Treble retained in the wet voices; lower values soften the chorus. |
| **Width** | 0–100% | 100% | Width of the wet Juno voices; zero centers them while dry stereo remains intact. |
| **Mix** | 0–100% | 50% | Balance between dry sound and effect. |

In the header:

- **Mode** starts at I. Existing rigs retain their mode and sound.

| Mode | Motion | Wet channels |
| --- | --- | --- |
| I | 0.513 Hz triangle, 1.66-5.35 ms | Opposite sweeps |
| I+II | I and II voices combined | Stereo |
| II | 0.863 Hz triangle, 1.66-5.35 ms | Opposite sweeps |
| I+II vintage | 9.75 Hz sine-like, 3.3-3.7 ms | Same sweep, centered |

Vintage uses the measured Juno-60 rate and delay range ([measurements](https://github.com/pendragon-andyh/Juno60/blob/master/Chorus/README.md)), with a sine-like LFO and non-inverted wet channels ([circuit analysis](https://www.florian-anwander.de/roland_string_choruses/)). Width has no audible effect on its centered wet signal; dry stereo remains intact.

**Display:** The left and right delay times over two seconds; vintage shows its centered sweep over half a second.

## Flanger

![Flanger editor](../screenshots/modules/flanger.png)

A sweeping jet-like flanger. Feedback adds intensity; Feedback sign changes its character and darkness.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Rate** | 0.05–10 Hz | 0.25 Hz | Speed of the modulation cycle. |
| **Depth** | 0–100% | 65% | Width of the pitch, delay or filter sweep. |
| **Feedback** | 0–75% | 45% | Return the swept signal into itself for a more resonant, pronounced effect. |
| **Feedback sign** | 0–100% | 30% | In Classic, moves feedback from positive through zero to negative while darkening tone. In Jet + / Jet -, controls wet tone darkening independently of feedback polarity. |
| **Manual** | 3–15 ms | 3 ms | Base comb delay; with Depth at zero this produces a parked flanger tone. |
| **Stereo phase** | 0–100% | 0% | Phase offset between left and right modulation; zero retains the original motion. |
| **Mix** | 0–100% | 50% | Balance between dry sound and effect. |

In the header:

- **Tempo sync** locks Rate to your DAW tempo; **Division** then sets it in note values. See [tempo sync](README.md#tempo-sync).
- **Mode** selects **Classic** (original linear sweep), **Jet +** (exponential sweep down to 0.15 ms with positive feedback and decoupled tone), or **Jet -** (exponential sweep down to 0.15 ms with hollow negative feedback and decoupled tone); starts at **Classic**.

**Display:** The comb response at several points of the sweep.

## Phaser

![Phaser editor](../screenshots/modules/phaser.png)

A smooth, swirling phase effect. Sweep center moves the sweep into a different part of the guitar's tone.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Rate** | 0.05–10 Hz | 0.35 Hz | Speed of the modulation cycle. |
| **Depth** | 0–100% | 65% | Width of the pitch, delay or filter sweep. |
| **Feedback** | 0–75% | 15% | Return the swept signal into itself for a more resonant, pronounced effect. |
| **Sweep center** | 0–100% | 20% | Raises the center of the selected phase sweep. |
| **Stereo phase** | 0–100% | 0% | Phase offset between left and right modulation; zero retains the original motion. |
| **Mix** | 0–100% | 50% | Balance between dry sound and effect. |

**Stages** in the header selects 4, 6, 8 or 12 stages (starts at 6).

In the header:

- **Tempo sync** locks Rate to your DAW tempo; **Division** then sets it in note values. See [tempo sync](README.md#tempo-sync).

**Display:** The phaser response at several points of the sweep.

## Auto Tremolo

![Auto Tremolo editor](../screenshots/modules/auto-tremolo.png)

Rounded volume pulses. Pulse / feel sharpens them and, without tempo sync, speeds them up as you play harder.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Rate** | 0.05–10 Hz | 4 Hz | Speed of the modulation cycle. |
| **Depth** | 0–100% | 60% | How far the volume dips on each pulse. |
| **Pulse / feel** | 0–100% | 0% | In Auto, sharpens pulses and speeds them up with dynamics when tempo sync is off. In Optical, Triangle and Square, shapes the pulse curve at a steady rate. |
| **Stereo phase** | 0–100% | 0% | Phase offset between left and right modulation; zero retains the original motion. |
| **Mix** | 0–100% | 100% | Balance between dry sound and effect. |

In the header:

- **Tempo sync** locks Rate to your DAW tempo; **Division** then sets it in note values. See [tempo sync](README.md#tempo-sync).
- **Mode** selects **Auto** (envelope-accelerated pulse), **Optical** (constant-rate asymmetric photocell pulse), **Triangle** (constant-rate triangle with adjustable symmetry), or **Square** (constant-rate soft-edged square chopper); starts at **Auto**.

**Display:** The gain over two seconds, including the dry blend.

## Harmonic Tremolo

![Harmonic Tremolo editor](../screenshots/modules/harmonic-tremolo.png)

Splits the guitar into a bass and a treble band and pulses them in turn: while the bass dips, the treble comes up, and the other way round. The result is the softer, swirling tremolo of early-1960s brown-panel amps, with a hint of phaser movement rather than a plain volume chop. The two bands always add up to the original sound, so Depth 0 leaves the guitar unchanged and partial Mix never thins it out.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Rate** | 0.05–10 Hz | 5.5 Hz | Speed of the modulation cycle. |
| **Depth** | 0–100% | 60% | How far each band dips as bass and treble take turns. |
| **Shape** | 0–100% | 15% | Rounds or squares the swap between bass and treble; zero is a smooth sine. |
| **Crossover** | 200–2000 Hz | 500 Hz | Where bass and treble split. Lower values move more of the guitar into the treble band. |
| **Stereo phase** | 0–100% | 0% | Phase offset between left and right modulation; zero retains the original motion. |
| **Mix** | 0–100% | 100% | Balance between dry sound and effect. |

In the header:

- **Tempo sync** locks Rate to your DAW tempo; **Division** then sets it in note values. See [tempo sync](README.md#tempo-sync).
- **Voicing** selects **Classic** (complementary bass/treble crossfade) or **Brownface** (2-pole phase-shifting RC filters creating a sweeping crossover notch); starts at **Classic**.

**Display:** The gain of each band over two seconds, including the dry blend: bright for treble, faint for bass.

**Presets:** Brown-panel amp, Slow swirl, Synced throb, Subtle shimmer, Slow stereo pad and Brownface 6G9 swirl.

**Tips:**

- Place it after a clean or edge-of-breakup amp capture, where amp tremolo circuits sit. Before a driven amp, distortion fills in the dips.
- Stereo phase at 50% or more on a stereo rig moves the swirl across the speakers.

## Vibrato

![Vibrato editor](../screenshots/modules/vibrato.png)

Fully wet pitch modulation; Texture adds drift and darkening.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Rate** | 0.05–10 Hz | 4.5 Hz | Speed of the modulation cycle. |
| **Depth** | 0–100% | 15% | Width of the pitch, delay or filter sweep. |
| **Texture** | 0–100% | 0% | Warmer tone and more uneven pitch movement; zero keeps a smooth sine sweep. |
| **Rise** | 0–2000 ms | 0 ms | Time for pitch modulation to develop after a new phrase; zero gives immediate vibrato. |

In the header:

- **Tempo sync** locks Rate to your DAW tempo; **Division** then sets it in note values. See [tempo sync](README.md#tempo-sync).
- **Retrigger** selects **Gate** (reset Rise only after silence) or **Onset** (120 Hz detector low cut and onset-ratio retriggering on fresh legato attacks); starts at **Gate**.

**Display:** The delay sweep and its pitch excursion in cents.

## Rotary

![Rotary editor](../screenshots/modules/rotary.png)

A rotating-speaker simulation with separate horn and drum motion. The horn changes speed
faster than the drum. Short moving delays create Doppler pitch movement, while direction
changes brightness and level. Drive saturates the signal before the horn/drum split.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Slow rate** | 0.1–2 Hz | 0.8 Hz | Target rotation speed; the drum turns at 73 percent of the horn speed. |
| **Fast rate** | 2–10 Hz | 6 Hz | Target rotation speed; the drum turns at 73 percent of the horn speed. |
| **Ramp time** | 0.1–5 s | 1 s | Time constant for speed changes; larger values accelerate and slow down more gradually. |
| **Drive** | 0–18 dB | 1.5 dB | Soft saturation before the rotating-speaker modulation. |
| **Spread** | 0–100% | 80% | Stereo separation of horn/drum motion; zero centers the wet signal. |
| **Horn / drum** | -100–100% | 0% | Negative favors the low drum, positive the bright horn; center retains the original balance. |
| **Wet output** | -24 to +12 dB | 0 dB | Trims the rotor signal before Mix. Drive and the dry level stay the same. |
| **Mix** | 0–100% | 100% | Balance between dry sound and effect. |

In the header:

- **Fast** (Off / On, starts Off) Chooses the target speed. Ramp time controls the transition.

**Display:** The speed ramp and the horn and rotor motion.

**Tips:**

- Automate Fast to switch speeds. Ramp time sets how long the speaker takes to change.
- Try **Overdriven cabinet** for fully wet rotation at 9 dB of Drive with Wet output trimmed to suit a clean rig.

## Uni-Vibe

![Uni-Vibe editor](../screenshots/modules/uni-vibe.png)

A pulsing, uneven photocell-vibe sweep. Vibrato mode removes the dry sound for pitch movement.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Rate** | 0.05–10 Hz | 1.2 Hz | Speed of the modulation cycle. |
| **Depth** | 0–100% | 65% | Width of the pitch, delay or filter sweep. |
| **Sweep color** | 0–100% | 35% | Expands the uneven four-stage sweep for a deeper, more vocal swirl. |
| **Spread** | 0–100% | 0% | Offsets the right photocell sweep for stereo movement; zero retains the original sweep. |
| **Mix** | 0–100% | 100% | Balance between dry sound and effect. |

In the header:

- **Voicing** selects **Classic** (original optical sweep) or **Shin-ei 68** (asymmetric 1968 pole ratios with incandescent bulb and CdS photocell slew); starts at **Classic**.
- **Tempo sync** locks Rate to your DAW tempo; **Division** then sets it in note values. See [tempo sync](README.md#tempo-sync).
- **Vibrato mode** (off / on; starts off) Vibrato uses only the phase-shifted signal; chorus mode retains the selected dry/wet blend.

**Display:** The notches at three lamp positions.

## Ring Modulator

![Ring Modulator editor](../screenshots/modules/ring-modulator.png)

Multiplies the guitar with a band-limited carrier inside an oversampled stage (4× at 44.1/48 kHz, 2× at 88.2/96 kHz, with a phase-aligned dry reference for partial Mix) for cleaner metallic, inharmonic sidebands.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Frequency** | 1–5000 Hz | 110 Hz | Carrier frequency; adds sum/difference sidebands and metallic, often inharmonic tones. |
| **Depth** | 0–100% | 100% | Move from the original amplitude toward full bipolar ring modulation. |
| **High cut** | 200–20000 Hz | 6000 Hz | High-cut frequency of the processed signal. Lower values tame brightness and harshness. |
| **LFO rate** | 0.05–10 Hz | 1 Hz | Speed of the LFO that sweeps the carrier frequency. |
| **Sweep** | 0–100% | 0% | How far the LFO sweeps the carrier, up to two octaves either side of Frequency. Zero holds the carrier steady. |
| **Output** | -24 to +24 dB | 3 dB | Final level. Ring modulation thins the guitar; match bypass volume here. |
| **Mix** | 0–100% | 30% | Balance between dry sound and effect. |

In the header:

- **Tempo sync** locks LFO rate to your DAW tempo; **Division** then sets it in note values. See [tempo sync](README.md#tempo-sync).
- **Carrier** selects Sine, Triangle or softened Square (starts at Sine).

**Display:** The partials of a 110 Hz note and the sidebands the carrier creates.

**Presets:** Square chopper (a hard 6 Hz on/off tremolo: the Square carrier at 50% Depth), Robot growl (a 30 Hz carrier that roughens each note), Metallic bells (a 660 Hz carrier that turns chords into bell tones), Sci-fi sweep (the LFO swoops the carrier) and Synced warble (a quarter-note sweep). Each raises Output to match bypass.
