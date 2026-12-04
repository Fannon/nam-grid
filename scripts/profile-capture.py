#!/usr/bin/env python3
"""Measure a NAM capture or WAV impulse response offline and write a local report."""
import argparse
import hashlib
from html import escape
import json
import math
import os
from pathlib import Path
import subprocess
import sys
from tempfile import NamedTemporaryFile

ROOT = Path(__file__).resolve().parents[1]
SCHEMAS_URL = "https://raw.githubusercontent.com/Fannon/nam-grid/main/docs/public/schemas"
COLORS = ("#1771a7", "#b94738", "#287a51", "#7546a2", "#976024", "#91516b", "#216e75", "#344150")


def default_profiler(kind):
    platform = "windows" if sys.platform == "win32" else "macos" if sys.platform == "darwin" else "linux"
    build = ROOT / "build" / platform / "release" / "NeuralAmpModeler"
    name = f"nam-{'ir' if kind == 'ir' else 'capture'}-profile"
    if platform == "windows":
        name += ".exe"
    return next((p for p in (build / name, build / "Release" / name) if p.is_file()), build / name)


def chart(title, y_units, series, x_ticks, x_transform=lambda x: x):
    """Render a static chart. Missing measurements break the line."""
    plot_left, plot_right, plot_top, plot_bottom = 62, 740, 18, 213
    ymin, ymax = 0., 0.
    for _, _, _, points in series:
        for _, value in points:
            if value is not None:
                ymin, ymax = min(ymin, value), max(ymax, value)
    padding = max(.01, .06 * (ymax - ymin))
    ymin, ymax = ymin - padding, ymax + padding
    xmin, xmax = x_transform(x_ticks[0][0]), x_transform(x_ticks[-1][0])

    def x_at(x):
        return plot_left + (plot_right - plot_left) * (x_transform(x) - xmin) / (xmax - xmin)

    def y_at(y):
        return plot_bottom - (plot_bottom - plot_top) * (y - ymin) / (ymax - ymin)

    svg = [
        f'<svg viewBox="0 0 760 247" role="img" aria-label="{escape(title)}">',
        f'<text x="8" y="12">{escape(y_units)}</text>',
    ]
    for i in range(5):
        value = ymin + (ymax - ymin) * i / 4
        y = y_at(value)
        svg.append(f'<path class="grid" d="M {plot_left} {y:.2f} H {plot_right}"/>')
        svg.append(f'<text x="{plot_left - 8}" y="{y + 4:.2f}" text-anchor="end">{value:.3g}</text>')
    for value, label in x_ticks:
        x = x_at(value)
        svg.append(f'<path class="grid" d="M {x:.2f} {plot_top} V {plot_bottom}"/>')
        svg.append(f'<text x="{x:.2f}" y="{plot_bottom + 20}" text-anchor="middle">{escape(label)}</text>')
    legend = []
    for label, color, dashed, points in series:
        path, drawing = [], False
        for x, y in points:
            if y is None:
                drawing = False
                continue
            path.append(f'{"L" if drawing else "M"} {x_at(x):.2f} {y_at(y):.2f}')
            drawing = True
        dash = ' stroke-dasharray="6 4"' if dashed else ""
        if path:
            svg.append(f'<path stroke="{color}" stroke-width="2.4" fill="none" d="{" ".join(path)}"{dash}/>')
        legend.append(f'<span><i style="border-color:{color};border-style:{"dashed" if dashed else "solid"}"></i>{escape(label)}</span>')
    svg.append("</svg>")
    return f"<section><h2>{escape(title)}</h2>{''.join(svg)}<div class='legend'>{''.join(legend)}</div></section>"


def summarize(report):
    """Find the contiguous measured low-level band around the 1 kHz reference."""
    low_level = [row for row in report["frequency_response"] if row["input_peak_dbfs"] == -30.]
    reference = min(range(len(low_level)), key=lambda index: abs(low_level[index]["frequency_hz"] - 1000.))
    summary = []
    for channel in range(report["output_channels"]):
        response = [row["channels"][channel]["fundamental_gain_db"] for row in low_level]
        quiet, loud = (next(row["channels"][channel]["gain_db"] for row in report["gain_sweep"]
                            if row["input_peak_dbfs"] == level) for level in (-30., -6.))
        band = None
        if response[reference] is not None:
            floor = response[reference] - 6.
            low = high = reference
            while low > 0 and response[low - 1] is not None and response[low - 1] >= floor:
                low -= 1
            while high + 1 < len(response) and response[high + 1] is not None and response[high + 1] >= floor:
                high += 1
            band = [low_level[low]["frequency_hz"], low_level[high]["frequency_hz"]]
        summary.append({"low_level_band_hz": band, "gain_at_minus_30_db": quiet, "gain_at_minus_6_db": loud})
    return summary


def render_report(name, report):
    response = report["frequency_response"]
    drive = report["gain_sweep"]
    channel_count = report["output_channels"]
    freq_series, gain_series, thd_series = [], [], []
    levels = sorted({row["input_peak_dbfs"] for row in response})
    for channel in range(channel_count):
        color = COLORS[channel]
        label = f"Output {channel + 1}"
        for level in levels:
            points = [(row["frequency_hz"], row["channels"][channel]["fundamental_gain_db"])
                      for row in response if row["input_peak_dbfs"] == level]
            freq_series.append((f"{label} at {level:.0f} dBFS peak", color, level == levels[0], points))
        for series, metric in ((gain_series, "gain_db"), (thd_series, "thd_percent")):
            points = [(row["input_peak_dbfs"], row["channels"][channel][metric]) for row in drive]
            series.append((label, color, False, points))

    first, last = response[0]["frequency_hz"], response[-1]["frequency_hz"]
    freq_ticks = [(hz, f"{hz / 1000:g} kHz" if hz >= 1000 else f"{hz:g} Hz")
                  for hz in (40, 100, 250, 500, 1000, 2000, 4000, 8000, 16000) if first <= hz <= last]
    freq_ticks.insert(0, (first, f"{first:g} Hz"))
    if freq_ticks[-1][0] != last:
        freq_ticks.append((last, f"{last / 1000:g} kHz"))
    level_ticks = [(level, f"{level:g}") for level in (-42, -36, -30, -24, -18, -12, -6, 0)]
    metadata = report["metadata"]
    info = [
        ("Architecture", report["architecture"]),
        ("Sample rate", f"{report['sample_rate_hz']:g} Hz" + (" (assumed)" if report["assumed_sample_rate"] else "")),
        ("Capture", metadata.get("name")), ("Make", metadata.get("gear_make")), ("Model", metadata.get("gear_model")),
        ("Modeled by", metadata.get("modeled_by")), ("Input calibration (dBu)", metadata.get("input_level_dbu")),
        ("Output calibration (dBu)", metadata.get("output_level_dbu")),
    ]
    descriptions = "".join(f"<div><dt>{escape(label)}</dt><dd>{escape(str(value))}</dd></div>"
                           for label, value in info if value is not None and value != "")
    response_chart = chart("Frequency profile", "Fundamental gain (dB)", freq_series, freq_ticks, math.log10)
    gain_chart = chart("Gain vs. input level at 1 kHz", "RMS gain (dB)", gain_series, level_ticks)
    thd_chart = chart("Harmonic distortion vs. input level at 1 kHz", "THD (%)", thd_series, level_ticks)
    window = report["window_seconds"]
    summary = []
    for i, channel in enumerate(report["summary"], 1):
        band = channel["low_level_band_hz"]
        span = f"{band[0]:g}–{band[1]:g} Hz" if band else "Unavailable"
        quiet, loud = (channel[key] for key in ("gain_at_minus_30_db", "gain_at_minus_6_db"))
        format_gain = lambda value: f"{value:+.1f} dB" if value is not None else "Unavailable"
        summary.append(f"<tr><th scope='row'>Output {i}</th><td>{span}</td>"
                       f"<td>{format_gain(quiet)}</td><td>{format_gain(loud)}</td></tr>")
    return render_page(name, descriptions, f"""
<section><h2>Measured band and gain</h2><table>
<thead><tr><th>Channel</th><th>Low-level band</th><th>Gain at −30 dBFS</th><th>Gain at −6 dBFS</th></tr></thead>
<tbody>{''.join(summary)}</tbody></table>
<p>The low-level band lists measured frequencies around 1 kHz above the reference minus 6 dB.
The sweep does not estimate response outside its measured points.</p></section>
{response_chart}{gain_chart}{thd_chart}
<p>Input levels are in dBFS peak. RMS gain uses AC output, so a DC offset does not inflate the result.
Each probe starts from fresh model state and uses {window:.3f} s of tone to settle, then {window:.3f} s to measure.
THD sums harmonics 2–10 below Nyquist. The response of a nonlinear capture depends on the input level
and stimulus. These measurements do not identify the original amp settings or device.</p>
""")


def render_ir_report(name, report):
    response = report["frequency_response"]
    duration = report["duration_seconds"]
    channels = ["Mono"] if report["channels"] == 1 else ["Left", "Right"]
    info = [("Sample rate", f"{report['sample_rate_hz']:g} Hz"), ("Channels", "/".join(channels)),
            ("WAV duration", f"{report['source_duration_seconds'] * 1000:g} ms"),
            ("Peak arrival", f"{report['peak_seconds'] * 1000:g} ms"),
            ("95% energy elapsed", f"{report['energy_95_seconds'] * 1000:g} ms")]
    if duration < report["source_duration_seconds"]:
        info.append(("Analyzed duration", f"{duration:g} s"))
    descriptions = "".join(f"<div><dt>{escape(label)}</dt><dd>{escape(value)}</dd></div>" for label, value in info)
    magnitude = ""
    if response:
        series = [(label, COLORS[i], False, [(row["frequency_hz"], row["relative_db"][i]) for row in response])
                  for i, label in enumerate(channels)]
        first, last = response[0]["frequency_hz"], response[-1]["frequency_hz"]
        ticks = [first, *(hz for hz in (100, 250, 500, 1000, 2000, 4000, 8000, 16000) if first < hz < last), last]
        labels = [(hz, f"{hz / 1000:.3g} kHz" if hz >= 1000 else f"{hz:.3g} Hz") for hz in ticks]
        magnitude = chart("Frequency response", "Relative magnitude (dB)", series, labels, math.log10)
    points = [(row["time_seconds"], row["remaining_db"]) for row in report["energy_decay"]]
    time_ticks = [(duration * i / 4, f"{duration * i * 250:.3g} ms" if duration < 1 else f"{duration * i / 4:.3g} s")
                  for i in range(5)]
    decay = chart("Energy decay", "Remaining energy (dB)", [("All channels", COLORS[2], False, points)], time_ticks)
    return render_page(name, descriptions, f"""{magnitude}{decay}
<p>The frequency plot averages power in one-twelfth-octave bands and uses the strongest band across both channels as 0 dB.
The decay plot shows the energy remaining in the analyzed portion of the WAV, summed across channels.</p>
""")


def render_page(name, descriptions, body):
    return f"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{escape(name)} · Capture profile</title>
<style>
body {{ margin: 0 auto; padding: 2rem 1rem; max-width: 820px; font: 16px system-ui, sans-serif; color: #233039; background: #f5f7f8; }}
h1 {{ overflow-wrap: anywhere; }} h2 {{ font-size: 1.15rem; margin: 0 0 .75rem; }}
section {{ margin: 1rem 0; padding: 1rem; border: 1px solid #d5dfe5; border-radius: 6px; background: white; }}
dl, .legend {{ display: flex; flex-wrap: wrap; gap: .75rem 1.5rem; }} dt, p {{ color: #435665; }} dd {{ margin: 0; }}
table {{ border-collapse: collapse; width: 100%; }} th, td {{ text-align: left; padding: .5rem; border-bottom: 1px solid #d5dfe5; }}
svg {{ width: 100%; height: auto; }} svg text {{ font-size: 11px; fill: #435665; }} .grid {{ stroke: #d3dfe5; }}
.legend {{ font-size: .88rem; }} .legend i {{ margin-right: .4rem; display: inline-block; vertical-align: middle; width: 1rem; border-width: 2px 0 0; }}
</style>
<main><h1>{escape(name)}</h1><dl>{descriptions}</dl>{body}
<p><a href="profile.json">Download measurements (JSON)</a></p></main></html>
"""


def capture_hash(path):
    digest = hashlib.sha1()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def write_sidecar(capture, report):
    if report["kind"] == "ir":
        path = capture.with_name(capture.name + ".profile.json")
        sidecar = report
    else:
        path = capture.with_suffix(".profile.json")
        # Keep only the measurements used by the browser. The full report remains in --output.
        sidecar = {key: report[key] for key in ("$schema", "schema", "kind", "capture_sha1", "output_channels", "summary")}
        sidecar["frequency_response"] = [
            {"frequency_hz": row["frequency_hz"], "input_peak_dbfs": row["input_peak_dbfs"],
             "channels": [{"fundamental_gain_db": channel["fundamental_gain_db"]} for channel in row["channels"]]}
            for row in report["frequency_response"]
        ]
        sidecar["gain_sweep"] = [
            {"input_peak_dbfs": row["input_peak_dbfs"],
             "channels": [{key: channel[key] for key in ("gain_db", "fundamental_gain_db", "thd_percent")}
                          for channel in row["channels"]]}
            for row in report["gain_sweep"]
        ]
    temporary = None
    try:
        with NamedTemporaryFile(mode="w", encoding="utf-8", dir=path.parent, delete=False) as stream:
            temporary = Path(stream.name)
            json.dump(sidecar, stream, indent=2)
            stream.write("\n")
        os.replace(temporary, path)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path, help="Local .nam capture or .wav impulse response")
    parser.add_argument("--output", type=Path, required=True, help="Directory for profile.json and report.html")
    parser.add_argument("--profiler", type=Path, help="Path to the standalone profiler for this file type")
    parser.add_argument("--sidecar", action="store_true", help="Also write a .profile.json next to the input file for NAM Grid")
    args = parser.parse_args()
    kind = {".nam": "nam", ".wav": "ir"}.get(args.capture.suffix.lower())
    if kind is None or not args.capture.is_file():
        parser.error("capture must be an existing .nam or .wav file")
    profiler = args.profiler or default_profiler(kind)
    if not profiler.is_file():
        target = "nam-ir-profile" if kind == "ir" else "nam-capture-profile"
        parser.error(f"Build the {target} target first (profiler not found at {profiler})")
    identity = capture_hash(args.capture) if args.sidecar else None
    proc = subprocess.run([str(profiler.resolve())], input=json.dumps({"model_path": str(args.capture.resolve())}),
                          capture_output=True, encoding="utf-8", errors="replace", check=False)
    if proc.returncode:
        parser.exit(1, proc.stderr or "The capture profiler failed.\n")
    report = json.loads(proc.stdout)
    report["$schema"] = f"{SCHEMAS_URL}/{kind}-profile.schema.json"
    report["kind"] = kind
    report["file_name"] = args.capture.name
    if kind == "nam":
        report["summary"] = summarize(report)
    if identity is not None:
        if capture_hash(args.capture) != identity:
            parser.exit(1, "The input file changed during analysis. Run the profiler again.\n")
        report["capture_sha1"] = identity
    html = (render_ir_report if kind == "ir" else render_report)(args.capture.name, report)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "profile.json").write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    path = args.output / "report.html"
    path.write_text(html, encoding="utf-8")
    print(path)
    if args.sidecar:
        print(write_sidecar(args.capture, report))


if __name__ == "__main__":
    main()
