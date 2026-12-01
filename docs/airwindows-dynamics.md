# Digital Black Gate

Digital Black Gate is an adapted Airwindows dynamics module; the other native mappings
are in [airwindows-outboard.md](airwindows-outboard.md). It belongs in Gate and has
three knobs, Enabled, a header Mode selector and its own stereo state.

Pressure6 was evaluated and left out. Its threshold is fixed and set by the Compress
amount (`1 - (0.9 A)^3`), so at guitar levels most of the knob does nothing and the
last tenth pumps hard. Butter Comp and Outboard Channel cover that character with
usable control ranges.

The module originally adapted Airwindows DigitalBlack and CStrip's gate section, and
those MIT reference headers remain beside `scripts/vendor-airwindows-outboard.py`. The
shipping processor now uses NAM Grid's original MIT `DigitalBlackGate.h` with a
stereo-linked detector, rate-independent timing across 44.1–192 kHz, true -3 dB
downward hysteresis in Hysteresis mode and a 2 ms click-free open ramp.

## Digital Black Gate

| Control | Range | Default |
| --- | --- | --- |
| Threshold | −74…−10 dB | −55 dB |
| Hold | 0…200 ms | 0 ms |
| Mix | 0…100% | 100% |
| Output | −18…+6 dB, after Mix | 0 dB |
| Mode (header) | Zero crossing / Hysteresis | Zero crossing |

Threshold maps decibels directly (`10^(dB/20)`) over −74…−10 dB. **Zero crossing**
measures the stereo-linked half-cycle period so low notes hold longer than high ones
before closing with the signature `1 − cos` darkening fade into exact digital silence.
**Hysteresis** uses an 8 ms peak envelope with −3 dB downward hysteresis (`0.708 ×
Threshold`) and a smooth 40 ms closing ramp so sustained notes near Threshold stay open
without chattering. Both modes apply a 2 ms de-click open ramp, use a single linked
detector for stereo balance and mono parity, and crossfade cleanly across 10 ms mode
changes. **Hold** keeps either gate open for the selected milliseconds after the signal
drops below Threshold.

**Display and metering:** Because the darkening closure curve is nonlinear, the meter
measures actual stereo amplitude attenuation from input and blended output energy
before Output, using the gate opening as a silent fallback. It floors at 120 dB for
exact silence and reads **Atten** alongside live IN/OUT peak histories.

## Verification and cost

The DSP suite checks all five rates, both gate modes, exact dry, stereo, full
range automation, block invariance, zero processing allocations, true gate
silence and gate closure consistency. Host tests cover the mode choices, native
gestures, state recall and both ends of the parameter bank.

Use `nam-outboard-audition` for isolated stereo-wrapper measurements or the
[FX performance tool](fx-performance.md) for plugin callback measurements.
The module reports zero compensation latency. Continuous controls smooth over
20 ms; coefficients update every 32 samples on a persistent clock. Histories
drain with silence for one second on bypass before suspension.

Older named states receive descriptor defaults for missing controls while
retaining existing values. See [development.md](development.md) for compatibility.
Guitar listening in a DAW remains the final voicing check.
