# Digital Black Gate

Digital Black Gate is an adapted Airwindows dynamics module; the other native mappings
are in [airwindows-outboard.md](airwindows-outboard.md). It belongs in Gate and has
three knobs, Enabled, a header Mode selector and its own stereo state.

Pressure6 was evaluated and left out. Its threshold is fixed and set by the Compress
amount (`1 - (0.9 A)^3`), so at guitar levels most of the knob does nothing and the
last tenth pumps hard. Butter Comp and Outboard Channel cover that character with
usable control ranges.

The module originally adapted Airwindows DigitalBlack and CStrip's gate section. Those reference headers and their MIT notices remain available for safety tests. The shipping **Digital Black Gate** now uses NAM Grid's original `dsp/DarkGate.h` and a single dark-tail hush behavior.

## Digital Black Gate

The existing Threshold, Hold, Mix and Output controls retain their storage keys, IDs, ranges and defaults. The old state-only Mode field and its Zero crossing/Hysteresis identities remain readable and round-trip for project compatibility, but are hidden in the editor and no longer select different DSP. No parameter or schema was added for the rebuild. Existing rigs intentionally sound different.

A linked peak detector uses an 8 ms peak hold and 25 ms decay, 6 dB downward hysteresis and an automatic 20 ms hold plus the user's extra Hold. Opening takes 1 ms; a cubic closing envelope reaches exact silence over approximately 40–180 ms, depending on preceding note duration. Timing does not use waveform zero-crossing estimation.

A separate linked 25 ms power envelope controls a blend with a two-pole TPT Butterworth low-pass. It starts darkening around 18 dB above Threshold and approaches full darkening around 6 dB below it. The nominal cutoff moves from 20 kHz toward 900 Hz, capped below host Nyquist. Darkening smooths over 15 ms; brightness restores over 0.3 ms, with a direct peak assist for stronger onsets. Strong settled notes use the exact dry path. Filter histories keep running across transparent endpoints without allocation.

This removes high-frequency tail content, including musical harmonics. It is not learned denoising and does not suppress low-frequency hum under a playing note. The blend changes phase as tails darken; dry/wet comparisons must include that coloration. All filtering is causal, without lookahead or reported compensation delay.

## Display and metering

The attenuation meter uses linked, 20 ms smoothed input/output power before Output. Instantaneous sample ratios would falsely show closure when the filter changes waveform phase. The meter includes tonal attenuation; exact closed gain uses the shared gate envelope as a fallback. Mix zero remains exactly dry at unity Output, and partial Mix retains the corresponding dry noise floor.

## Verification

The stage tests cover spectral darkening while retaining a quiet fundamental, strong-note unity, low notes, extra Hold, exact final silence, stereo proportionality, mono parity, legacy Mode equivalence, automation/block partitioning and audio-path allocation. Plugin contract tests retain the released metadata and saved algorithm identities. Benchmarks and listening observations belong in the PR and task artifacts.
