# Profile a NAM capture or IR offline

The capture profiler runs a local `.nam` through NAM Core at its training sample
rate and writes a report you can open in any browser. The tool builds separately
from NAM Grid. It does not open a plugin instance, scan the capture library, or
send the model or the measurements anywhere.

After building NAM Grid or configuring its build directory, build the optional
profiler target and run the Python wrapper. Substitute your platform and file:

```bash
cmake --build build/macos/release --config Release --target nam-capture-profile
python3 scripts/profile-capture.py "My Clean Amp.nam" --output tmp/capture-profile --sidecar
```

Open `tmp/capture-profile/report.html` for the plots and `profile.json` in the
same directory for the raw measurements. Use `--profiler` if you build in a
different directory.

The optional `--sidecar` writes `My Clean Amp.profile.json` beside the capture.
Select the capture in the NAM Grid browser to see the two response curves with
the measured low-level band shaded, plus a plot of the 1 kHz RMS gain sweep.
Each sweep point stores RMS gain, fundamental gain and harmonic distortion in the sidecar.
The sidebar loads the measurements for the first output. The HTML report shows
all outputs. NAM Grid checks the sidecar's fingerprint against its library
index, so rescan after replacing a capture. To display an older `profile.json`
report, copy it beside the corresponding NAM file and give it the same base name.

The purple bars show total harmonic distortion (THD) at −42, −30 and −12 dBFS,
representing softer through harder picks. The bars use a 0–100% scale. Hover the
capture name for exact values and ratings derived from the measurements. Gain
uses the middle probe. Pick response compares the soft and hard probes, and
compression uses the change in fundamental gain over the sweep. Tone and midrange
compare bands of the quiet frequency response. The ratings describe how the
capture responds to the test tones. Each rating requires its relevant measurements.
Regenerate older sidecars to include any missing measurements.

The frequency plot measures the gain of the fundamental at two input levels
(−30 and −12 dBFS peak). The reported low-level band is the contiguous set of
measured points around 1 kHz no more than 6 dB below the 1 kHz reading. For
nonlinear captures the curves depend on the stimulus and level. The profiler
does not infer an amp's physical gain setting from the curves.

The level sweep measures AC RMS gain and harmonic distortion at 1 kHz from
−42 to 0 dBFS peak. RMS gain excludes any DC offset. THD uses harmonics 2 through
10 below Nyquist and is reported only when a fundamental is measurable.
Each measurement starts with a fresh model, uses the full-quality submodel
when applicable, and measures after a quarter second of steady tone. Each
output of a mono-input capture is reported separately. Older captures without
a training sample rate are measured at 48 kHz and marked as such.

## Profile a WAV impulse response

Build the separate WAV profiler and use the same Python wrapper with a mono or
stereo IR. It analyzes the source WAV at its recorded sample rate.

```bash
cmake --build build/macos/release --config Release --target nam-ir-profile
python3 scripts/profile-capture.py "My Cabinet.wav" --output tmp/ir-profile --sidecar
```

The frequency plot averages power in one-twelfth-octave bands from 30 Hz to
20 kHz or Nyquist. Its strongest band is 0 dB. Stereo channels share that
reference, so a quieter channel stays visible as quieter. The decay plot
shows the energy remaining over time, summed across channels. The report
also gives the peak arrival and the time by which 95% of the energy has arrived.
Analysis uses up to the first 30 seconds of an 8–384 kHz WAV up to 128 MiB.
The plots describe the WAV before slot EQ, resampling, or convolution settings.

The IR sidecar keeps the WAV extension, for example `My Cabinet.wav.profile.json`.
This gives a WAV and a NAM capture with the same base name distinct sidecars.
NAM Grid reads the prepared sidecar on selection, including from an identical
indexed copy when the selected IR has no profile of its own.

## JSON Schemas

The profiles use Draft 2020-12 schemas. Older NAM sidecars can omit `kind` and
the schema URL. The IR format declares `kind` as `ir`. The browser also checks
the fingerprint when present and verifies ordering and channel counts.
The schema URLs point to the files on GitHub so they are available between site releases.

- [NAM capture profile schema](https://raw.githubusercontent.com/Fannon/nam-grid/main/docs/public/schemas/nam-profile.schema.json)
- [WAV impulse response profile schema](https://raw.githubusercontent.com/Fannon/nam-grid/main/docs/public/schemas/ir-profile.schema.json)
