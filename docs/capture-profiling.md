# Profile a NAM capture offline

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
