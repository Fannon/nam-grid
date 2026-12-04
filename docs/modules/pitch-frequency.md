# Pitch / Frequency

Fixed-interval pitch shifting, octaves, doubling and frequency shifting.

| Module | In short |
| --- | --- |
| [Pitch Shift](#pitch-shift) | One shifted voice for fixed-interval harmony, octaves or fine detuning. |
| [Mono Octaver](#mono-octaver) | Sub-octave layers follow single notes; Dry retains the pick attack. |
| [Stereo Doubler](#stereo-doubler) | Opposite detuning and delay suggest a second take; Spread widens it. |
| [Frequency Shifter](#frequency-shifter) | Hertz offsets make metallic sidebands; Feedback shifts each repeat. |

## Pitch Shift

![Pitch Shift editor](../screenshots/modules/pitch-shift.png)

Blend one shifted voice with the original guitar for fixed-interval harmony, or turn Mix to 100% to hear only the shifted voice. A fifth above stays seven semitones above every note: there is no key/scale tracking. Stereo channels retain their separation and receive the same interval.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Interval** | -24 to +24 st | +7 st | Fixed shift in semitones; +7 adds a fifth, -12 an octave below. Fractional settings allow pitch sweeps. |
| **Fine tune** | -50 to +50 cents | 0 cents | Small detuning of the shifted voice. Try +8 cents with low Mix for thickness. |
| **High cut** | 800–16000 Hz | 10000 Hz | Softens the shifted voice. Upward shifts also limit source bandwidth before resampling. Dry stays unfiltered. |
| **Output** | -18 to +6 dB | 0 dB | Final level after the blend. Match bypass volume. |
| **Mix** | 0–100% | 25% | Dry at zero, shifted only at 100%; lower blends add harmony beneath the original attack. |

In the header:

- **Mode** selects **Classic** (balanced 25 ms matched grains), **Tight** (short grains for downward riffs and longer overlaps as the upward interval rises), or **Smooth** (longer polyphonic overlap window for cleaner chords); starts at **Classic**.

Insertion starts with a modest fifth harmony. Presets add **Shifted fifth only**, **Octave above**, **Octave below**, **Subtle detuned blend**, **Tight riff octave down** and **Smooth poly fifth**. Try after an amp/cab for a distinct harmony voice, or before an amp to drive both voices together. Use separate parallel slots for more than one harmony interval.

The shifted voice uses short moving playback windows, with waveform alignment at their transitions. It adds a variable delay of roughly a few to fifty milliseconds in Classic and Tight modes at modest intervals, with longer wet delay on steep Tight upshifts or in Smooth mode; dry stays immediate and no host compensation delay is reported. Chords, transients and large shifts can smear or warble. This is a creative harmony effect rather than a transparent replacement for retuning a guitar. At Interval/Fine zero and maximum High cut, the voice is direct; lowering High cut still shapes the wet path.

**Display:** Live output spectrum and the selected interval. The spectrum is not a note detector.

## Mono Octaver

![Mono Octaver editor](../screenshots/modules/mono-octaver.png)

Add one or two octaves below single notes. A four-pole tracking filter follows the
fundamental, with its own level reference so high notes can still trigger the dividers.
High cut rounds the generated tone and a DC blocker clears the sub when you mute.
The tracker can follow the stereo difference when the summed signal cancels. The generated sub stays centered.
Play cleanly, since chords and weak fundamentals can confuse tracking.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Dry** | 0–100% | 100% | Level of the original guitar alongside the generated sub-octaves. |
| **1 oct down** | 0–100% | 50% | Level of this generated sub-octave. Best tracking comes from clean, single-note playing. |
| **2 oct down** | 0–100% | 0% | Level of this generated sub-octave. Best tracking comes from clean, single-note playing. |
| **High cut** | 80–5000 Hz | 1000 Hz | High-cut frequency for the generated sub-octaves; the dry guitar keeps its original tone. |
| **Tracking filter** | 80–1200 Hz | 450 Hz | Low-pass frequency in the tracking detector only; does not filter the dry or generated tone. |
| **Output** | -24 to +6 dB | 0 dB | Final level. Match bypass volume when comparing tones. |

**Display:** A 110 Hz note and the two sub-octave square waves.

## Stereo Doubler

![Stereo Doubler editor](../screenshots/modules/stereo-doubler.png)

Opposite pitch detuning and different short delays on the left and right suggest a second
take. Waveform matching smooths grain changes on sustained notes. Humanize adds independent
timing and pitch drift.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Detune** | 1–25 cents | 6 cents | Opposite pitch offsets in cents; higher settings make a wider, more obvious double. |
| **Delay** | 1–30 ms | 15 ms | Sets the average separation of the two voices, with a shorter left delay and longer right delay. |
| **Spread** | 0–100% | 100% | Spread of detuned voices; zero centers the wet pair, 100 keeps them on opposite sides. |
| **Humanize** | 0–100% | 0% | Adds slow, independent timing and pitch variation to the double; zero retains fixed offsets. |
| **High cut** | 1000–20000 Hz | 20000 Hz | Softens only the doubled voices; maximum bypasses this added filter. |
| **Output** | -24 to +6 dB | 2 dB | Final level. Match bypass volume when comparing tones. |
| **Mix** | 0–100% | 25% | Balance between dry sound and effect. |

**Display:** Pitch up and down against the stereo spread.

## Frequency Shifter

![Frequency Shifter editor](../screenshots/modules/frequency-shifter.png)

Move every partial by the same number of hertz for metallic, shifting, and continuously rising or falling textures. This is not a musical pitch shifter.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Shift** | -2000 to +2000 Hz | 2 Hz | Fixed hertz offset per pass; unlike a pitch shifter, every partial moves by the same number of hertz. |
| **Feedback** | 0–100% | 10% | Return shifted audio into the delay for progressively changing repeats. |
| **Delay** | 0.05–1000 ms | 20 ms | Time between shifted feedback passes; short settings smear, long settings make distinct echoes. |
| **Sideband** | -100 to +100% | 100% | Lower sideband at -100, ring modulation at zero, upper sideband at +100. |
| **High cut** | 200–12000 Hz | 8000 Hz | High-cut frequency of the processed signal. Lower values tame brightness and harshness. |
| **Spread** | 0–100% | 0% | Carrier phase difference between channels; widens the shifted texture. |
| **Mix** | 0–100% | 30% | Balance between dry sound and effect. |

In the header:

- **Mode** selects **Wide** (±2000 Hz on both channels), **Fine 20 Hz** (scales Shift to ±20 Hz for subtle detune and barberpole phasing), **Stereo Bipolar** (+Hz left, −Hz right across ±2000 Hz), or **Fine Bipolar** (+Hz left, −Hz right within ±20 Hz); starts at **Wide**.

**Display:** How each pass through the feedback moves the partials. The columns cover only the passes that remain audible, so low Feedback spreads fewer passes across the chart.

At 100% Feedback the repeats nearly sustain but always fade, so a long delay builds a wall of shifting echoes and then dies away instead of ringing forever. Repeats also lose the lowest frequencies, which keeps repeated downward shifts from piling up into a low drone or a DC offset; the first, directly shifted pass keeps its low end.
