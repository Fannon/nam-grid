# Reverb

Rooms, plates, halls, springs, shimmer and ambient echoes.

Settings' **Trails** toggle lets every bypassed delay and reverb ring out: new playing stops reaching it, and its tail continues over the dry signal. It is off by default; see [rig behaviour in Settings](../ui.md#rig-behaviour).

Settings' **Keep dry level** toggle applies to every delay and reverb in the rig. Off (the default), Mix crossfades from dry to wet. On, the dry signal stays at unity and Mix sets the wet level: 100% gives full dry plus full wet. Whole-signal Output trims still affect both, so high Mix settings can raise the total level. Mix 0% stays dry in both laws.

| Module | In short |
| --- | --- |
| [Room](#room) | Short reflections for intimacy; Size changes spacing, Decay the tail. |
| [Dense Plate](#dense-plate) | Dense, smooth tail; Pre-delay keeps the dry attack distinct. |
| [Cloud](#cloud) | Long moving wash; Damping and Low cut keep the tail clear. |
| [Hall](#hall) | Wide reflection spacing and a long tail; Pre-delay adds separation. |
| [Spring Reverb](#spring-reverb) | Dwell excites the spring; Drip adds splash, Damping tames treble. |
| [Shimmer Reverb](#shimmer-reverb) | Pitch and Amount build rising/falling tails; Freeze sustains them. |
| [Pedal Plate](#pedal-plate) | A quick, bright pedal plate with pre-delay to keep pick attack clear. |
| [Guitar Hall](#guitar-hall) | A rack-style hall with adjustable early reflections and brightness. |
| [Space Reverb](#space-reverb) | Expansive ambient space reverb with deep stereo bloom and a wide modulated tail. |
| [Cosmic Echo](#cosmic-echo) | Valhalla Supermassive-inspired; Warp spreads echoes into a wash, Density then thickens it. |

## Room

![Room editor](../screenshots/modules/room.png)

A close, supportive room that adds depth without pushing the guitar far back.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Decay** | 0.15–30 s | 0.8 s | Tail decay time. Higher values let notes overlap into a larger ambient wash. |
| **Size** | 25–200% | 80% | Tank scale and reflection spacing. Larger settings sound more open; Decay controls how long they last. |
| **Damping** | 800–12000 Hz | 6500 Hz | Treble damping in the reverb. Lower settings make the tail darker than the dry signal. |
| **Pre-delay** | 0–200 ms | 8 ms | Gap before the reverb starts; separates the pick attack from the tail. |
| **Modulation** | 0–100% | 10% | Movement of the reverb delay lines; adds a gently shifting tail. |
| **Low cut** | 0–500 Hz | 120 Hz | Remove bass from the reverb send to keep the tail from getting boomy. |
| **Bass decay** | 20–100% | 65% | Tail time below 200 Hz as a percentage of Decay. Lower it to clear space between chords. |
| **Mix** | 0–100% | 12% | Dry/wet balance, or wet level with Settings' **Keep dry level** on. |

In the header:

- **Stereo wet** (off / on; starts on) Stereo wet spread; off folds the reverb to center while preserving dry stereo.

**Display:** Pre-delay, early reflections and the decay to -60 dB on a logarithmic time axis, with the low (amber) and high (gray) bands' decay.

**Tips:**

- Raise Pre-delay to keep the pick attack in front of the tail.

## Dense Plate

![Dense Plate editor](../screenshots/modules/dense-plate.png)

A smooth, dense plate that sits easily behind picked notes and chords.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Decay** | 0.15–30 s | 2.4 s | Tail decay time. Higher values let notes overlap into a larger ambient wash. |
| **Size** | 25–200% | 100% | Tank scale and reflection spacing. Larger settings sound more open; Decay controls how long they last. |
| **Damping** | 800–12000 Hz | 6500 Hz | Treble damping in the reverb. Lower settings make the tail darker than the dry signal. |
| **Pre-delay** | 0–200 ms | 20 ms | Gap before the reverb starts; separates the pick attack from the tail. |
| **Modulation** | 0–100% | 15% | Movement of the reverb delay lines; adds a gently shifting tail. |
| **Low cut** | 0–500 Hz | 120 Hz | Remove bass from the reverb send to keep the tail from getting boomy. |
| **Ducking** | 0–100% | 0% | Ducks only the wet reverb while playing and restores it between phrases; zero is off. |
| **Mix** | 0–100% | 18% | Dry/wet balance, or wet level with Settings' **Keep dry level** on. |

In the header:

- **Stereo wet** (off / on; starts on) Stereo wet spread; off folds the reverb to center while preserving dry stereo.

**Display:** Pre-delay, early reflections and the decay to -60 dB on a logarithmic time axis, with the low (amber) and high (gray) bands' decay.

**Tips:**

- Raise Pre-delay to keep the pick attack in front of the tail.

## Cloud

![Cloud editor](../screenshots/modules/cloud.png)

A long, slowly moving stereo wash for pads and ambient playing.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Decay** | 0.15–30 s | 6 s | Tail decay time. Higher values let notes overlap into a larger ambient wash. |
| **Size** | 25–200% | 150% | Tank scale and reflection spacing. Larger settings sound more open; Decay controls how long they last. |
| **Damping** | 800–12000 Hz | 5000 Hz | Treble damping in the reverb. Lower settings make the tail darker than the dry signal. |
| **Pre-delay** | 0–200 ms | 30 ms | Gap before the reverb starts; separates the pick attack from the tail. |
| **Modulation** | 0–100% | 40% | Movement of the reverb delay lines; adds a gently shifting tail. |
| **Low cut** | 0–500 Hz | 150 Hz | Remove bass from the reverb send to keep the tail from getting boomy. |
| **Ducking** | 0–100% | 0% | Ducks only the wet reverb while playing and restores it between phrases; zero is off. |
| **Mix** | 0–100% | 30% | Dry/wet balance, or wet level with Settings' **Keep dry level** on. |

In the header:

- **Stereo wet** (off / on; starts on) Stereo wet spread; off folds the reverb to center while preserving dry stereo.

**Display:** Pre-delay, early reflections and the decay to -60 dB on a logarithmic time axis, with the low (amber) and high (gray) bands' decay.

**Tips:**

- Raise Pre-delay to keep the pick attack in front of the tail.

## Hall

![Hall editor](../screenshots/modules/hall.png)

A wide, spacious hall with a long tail and separate bass and treble damping.

Try **Long hall, tight bass** for a lingering tail above palm-muted riffs. Low cut controls how much bass enters the hall. Bass decay sets how long it rings.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Decay** | 0.15–30 s | 3.2 s | Tail decay time. Higher values let notes overlap into a larger ambient wash. |
| **Size** | 25–200% | 120% | Tank scale and reflection spacing. Larger settings sound more open; Decay controls how long they last. |
| **Damping** | 800–12000 Hz | 6000 Hz | Treble damping in the reverb. Lower settings make the tail darker than the dry signal. |
| **Pre-delay** | 0–200 ms | 25 ms | Gap before the reverb starts; separates the pick attack from the tail. |
| **Modulation** | 0–100% | 20% | Movement of the reverb delay lines; adds a gently shifting tail. |
| **Low cut** | 0–500 Hz | 120 Hz | Remove bass from the reverb send to keep the tail from getting boomy. |
| **Ducking** | 0–100% | 0% | Ducks only the wet reverb while playing and restores it between phrases; zero is off. |
| **Bass decay** | 20–100% | 90% | Tail time below 200 Hz as a percentage of Decay. |
| **Mix** | 0–100% | 22% | Dry/wet balance, or wet level with Settings' **Keep dry level** on. |

In the header:

- **Stereo wet** (off / on; starts on) Stereo wet spread; off folds the reverb to center while preserving dry stereo.

**Display:** Pre-delay, early reflections and the decay to -60 dB on a logarithmic time axis, with the low (amber) and high (gray) bands' decay.

**Tips:**

- Raise Pre-delay to keep the pick attack in front of the tail.

## Spring Reverb

![Spring Reverb editor](../screenshots/modules/spring-reverb.png)

Splashy, spring-like repeats with extra edge when you push Dwell.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Decay** | 0.3–4 s | 1.8 s | Tail decay time. Higher values let notes overlap into a larger ambient wash. |
| **Dwell** | 0–12 dB | 3 dB | Drive the spring send harder for more excitation and soft saturation. |
| **Drip** | 0–100% | 60% | Amount of spring dispersion: adds the splashy, metallic drip to attacks. |
| **Damping** | 800–12000 Hz | 5000 Hz | Treble damping in the reverb. Lower settings make the tail darker than the dry signal. |
| **Pre-delay** | 0–200 ms | 0 ms | Time before the spring is excited; zero retains the immediate spring response. |
| **Output** | -12 to +12 dB | 0 dB | Final level. Match bypass volume when comparing tones. |
| **Mix** | 0–100% | 18% | Dry/wet balance, or wet level with Settings' **Keep dry level** on. |

In the header:

- **Stereo wet** (off / on; starts on) Stereo wet spread; off folds the reverb to center while preserving dry stereo.
- **Tank** (Classic / Dispersive; starts at Dispersive) **Classic** is the original diffuse spring. **Dispersive** models a real spring's chirp: in each echo the lows arrive first and the highs follow, up to the tank's cutoff around 4.4 kHz, which gives the drip on picked notes. Drip sets the chirp's strength, from none at 0% to a full sweep of about 20 ms. Decay, Dwell, Damping, Pre-delay and the wet level keep their meaning. It uses about four times Classic's CPU.

**Display:** The spring decay; Drip and Dwell shape the reflections.

## Shimmer Reverb

![Shimmer editor](../screenshots/modules/shimmer.png)

A reverb whose tail climbs or falls in pitch with each pass, in the style of classic studio shimmers: a pitch shifter sits inside the tail, so layers stack for as long as the reverb rings. Freeze holds the tail and stops new input.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Decay** | 0.5–20 s | 5 s | Tail decay time below the Damping frequency. Higher values let notes overlap into a larger ambient wash. |
| **Damping** | 800–12000 Hz | 6000 Hz | Above this frequency the tail decays about three times faster than Decay, as in Hall. Each pitch step is also darkened below it, so lower settings make the higher layers fade sooner. |
| **Pitch** | -24 to +24 st | 12 st | Semitone interval on each pitched reverb pass. Positive climbs, negative falls. |
| **Bloom** | 0–100% | 0% | Fades each note into the reverb, over up to about 1.4 s. Turn it up to make a chord swell into the shimmer or soften the onset of a percussion hit. The dry attack stays immediate; sustained and legato notes keep the full reverb. |
| **Amount** | 0–100% | 25% | Share of the tail shifted by Pitch on each pass. Low settings add a halo an octave up; high settings stack several layers. The tail never rings longer than Decay, so even 100% never runs away; high settings move the tail up into the Damping range, where it fades sooner. |
| **Modulation** | 0–100% | 30% | Movement of the reverb delay lines; adds a gently shifting tail. |
| **Density** | 0–100% | 100% | How densely the reverb blends its echoes. Low settings leave distinct reflections and 100% makes a smooth wash. |
| **Mix** | 0–100% | 25% | Dry/wet balance, or wet level with Settings' **Keep dry level** on. |

In the header:

- **Freeze** (Off / On; starts Off) Sustain the tank and stop feeding new notes; release to return to the normal decay.

Try **Bright octave stack** for a prominent octave in a dense tail. Raise Amount to bring the pitched layers forward, then set Density for the space you want behind them. Turn on **Keep dry level** in Settings to bring up the shimmer while holding the dry level steady.

**Display:** The decay with the pitch steps each pass adds. With Bloom up, the start of the fill rises over the swell, and the footer gives the swell time.

## Pedal Plate

A compact, bright plate for rhythm depth or lead sustain. Try **Compact guitar plate** with a low Mix for a live rig. **Clear lead plate** leaves a longer gap after each pick. [Dense Plate](#dense-plate) offers direct control over decay, damping and modulation.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Input** | -18 to 0 dB | 0 dB | Sets the plate send level. At 0 dB the send is at unity. |
| **Sustain** | 0–100% | 50% | Turn up for a longer tail. |
| **Resolution** | 25–100% | 100% | Lower settings spread out the late tail and darken the decay. When the reverb runs at a reduced rate, it filters bright pick noise from the wet send. |
| **Pre-delay** | 0–200 ms | 15 ms | Gap before the plate send, in milliseconds. Separates the attack without changing the tank size. |
| **Low cut** | 0–500 Hz | 100 Hz | Remove bass from the plate send. Zero is off; higher values keep driven guitar from making the tank boomy. |
| **Output** | -18 to +6 dB | 0 dB | Final level. Match bypass volume when comparing tones. |
| **Mix** | 0–100% | 18% | Dry/wet balance, or wet level with Settings' **Keep dry level** on. |

**Display:** How full the reverb is over time.

## Guitar Hall

A rack-style hall for chords and lead lines. Try **Close guitar hall** for a little space around a live guitar. Turn Position up for later, softer and darker reflections. [Hall](#hall) provides explicit decay, size and damping controls.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Sustain** | 0–95% | 50% | Hall length. A relative amount, not a decay time. |
| **Resolution** | 25–100% | 100% | Lower settings spread out the late tail and darken the decay. When the reverb runs at a reduced rate, it filters bright pick noise from the wet send. |
| **Brightness** | 0–100% | 50% | Brightness of the hall. Lower is darker and softer, higher keeps more pick detail. |
| **Early level** | 0–100% | 50% | Level of the hall's early reflections; adds a closer, more defined room around the long tail. |
| **Output** | -18 to +6 dB | 0 dB | Final level. Match bypass volume when comparing tones. |
| **Position** | 0–100% | 50% | Moves the early reflections from near to far, making them later, quieter and darker. The late tail keeps its size. |
| **Mix** | 0–100% | 20% | Dry/wet balance, or wet level with Settings' **Keep dry level** on. |

**Display:** How full the reverb is over time, with the early reflections.

## Space Reverb

![Space Reverb editor](../screenshots/modules/galactic-space.png)

Try **Clear chord changes** for picked rhythm parts, **Singing space lead** when you want **Ducking** to keep phrases clear, or **Infinite pad swell** to carry one chord into the next. Lower **Replace** holds notes longer. Raise it when the previous chord masks the next one, or raise **Ducking** to keep the long tail intact and let it bloom between phrases. For rhythmic repeats, try [Cosmic Echo](#cosmic-echo).

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Replace** | 5–100% | 50% | How quickly new notes replace the existing wash. Lower settings hold a vast, cavernous decay; higher settings clear faster for clean chord changes. |
| **Brightness** | 5–100% | 50% | High-frequency sheen and damping in the space. Lower settings create a deep, dark velvet bed; higher settings open an airy, starry tail. |
| **Detune** | 0–100% | 35% | Multi-voice stereo modulation inside the bloom and tail; adds lush, chorused motion and width. |
| **Size** | 5–100% | 60% | Scales both the billowing bloom diffusers and the reverb cavern, together with Resolution. Changes fade between delay lengths. |
| **Output** | -18 to +6 dB | 0 dB | Final level. Match bypass volume when comparing tones. |
| **Resolution** | 25–100% | 100% | Lower settings stretch the reflection spacing and darken the tail for a vintage clock-stretched feel. |
| **Ducking** | 0–100% | 0% | Ducks only the wet reverb while playing and restores it between phrases; zero is off. |
| **Mix** | 0–100% | 25% | Dry/wet balance, or wet level with Settings' **Keep dry level** on. |

**Display:** The plot sketches the bloom and target decay by frequency band. Lower Resolution also limits the treble cutoff. The peak of the swell and the audible tail depend on what you play.

## Cosmic Echo

![Cosmic Echo editor](../screenshots/modules/cosmic-echo.png)

Six ambient echo and reverb styles from David Braun's MIT Faust reconstruction of the Valhalla Supermassive algorithms, alongside original NAM Grid halls, chamber, plate and echo networks. See [Cosmic Echo](cosmic-echo.md) for the styles.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Time** | 20–8000 ms | 225 ms | Delay-line time scale. Warp spreads shorter lines below this value. |
| **Warp** | 0–100% | 65% | Spread the delay-line lengths: zero aligns them for echoes, higher values create uneven spacing and more reverb-like texture. |
| **Feedback** | 0–98% | 65% | Longer repeats and sustain. In Sagittarius and Centaurus it also changes how the sound builds up. |
| **Density** | 0–100% | 85% | Rotate signals between the delay lines. Low values leave distinct echoes; high values build a denser stereo field. Interacts with Warp. |
| **High cut** | 200–16000 Hz | 7500 Hz | Treble cut on the effect. Virgo and the original NAM Grid styles damp the feedback path. |
| **Modulation** | 0–100% | 30% | Depth of the slow stereo modulation. More adds pitch movement and chorus. |
| **Mix** | 0–100% | 20% | Dry/wet balance, or wet level with Settings' **Keep dry level** on. |

In the header:

- **Style** selects the space and starts at Aurora Hall. Switching fades out the old tail. See [the styles](cosmic-echo.md#styles).

**Display:** The measured wet response to one impulse above a network sketch of the style's 4 or 16 delay lines. Separate spikes are distinct echoes; Warp spreads the delay lines into a wash and Density then thickens it. The lower sketch shows base line times and modulation halos on its own time scale. At Warp 0, Density changes little in the first six styles and line markers can overlap. Aurora Hall keeps some spacing and adds short diffusers inside its eight main loops.

**Tips:**

- Start with low Warp for rhythmic echoes, then raise Warp and Density for an ambient wash.
- For an Aurora Hall guitar hall, try Time 225 ms, Warp 65%, Feedback 65%, Density 85%, High cut 7500 Hz, Modulation 30% and Mix 20%. Raise Time and Feedback for longer washes.

For the complementary Cosmic Echo styles, see [the audition guide](cosmic-echo.md#complementary-styles).
