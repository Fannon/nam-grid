# Captures & cabinets

Load Neural Amp Modeler captures and impulse responses for cabinets, reverbs or sound design. The controls below shape their sound without changing the original files.

| Module | In short |
| --- | --- |
| [NAM](#nam) | Input drives the capture; EQ and Output shape its result. |
| [Cabinet IR](#cabinet-ir) | Convolution for cabinets, reverbs and textures, with a dry/wet blend. |

## NAM

![NAM capture parameter pane](../screenshots/modules/nam.png)

Load a `.nam` capture of an amp, pedal, or full rig. Bass, Mid, and Treble are NAM Grid's post-capture EQ, not the captured amp's original controls. Compatible A2 captures offer **Quality: A2 / A2 Lite** in the header; A2 Lite uses less CPU.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Input** | -40 to +40 dB | 0 dB | Drives the capture. |
| **Bass** | -12 to +12 dB | 0 dB | 150 Hz shelf after the capture. |
| **Mid** | -12 to +12 dB | 0 dB | Broad 800 Hz bell after the capture. |
| **Treble** | -12 to +12 dB | 0 dB | 3 kHz shelf after the capture. |
| **Output** | -40 to +40 dB | 0 dB | Level after the capture and its EQ. |
| **Low cut** | 0–300 Hz | 0 Hz | Removes low end after the capture; 0 is off. |
| **High cut** | 2000–20000 Hz | 20000 Hz | Removes highs after the capture; 20000 is open. |

**Display:** Right: the pink post-capture EQ curve over the live orange output spectrum, plus a subtle shaded backdrop of the capture's measured frequency response (normalized to `0 dB` at 1 kHz). Left: once NAM Grid finishes its fast automatic background measurement of the capture (cached on disk by content hash), the panel plots its measured Gain (orange, `-12` to `+36 dB`) and THD (purple, `0–100%`) across `-42` to `0 dBFS` with a live white cursor and shaded playing range showing where `Input` drives the capture. Before measurement finishes, the left panel shows the capture's live `IN > OUT` scatter cloud.

**Tips:**

- Set Input so the capture is driven as intended; its calibration in dBu shows in the display.

## Cabinet IR

![Cabinet IR parameter pane](../screenshots/modules/cabinet-ir.png)

Load a mono or stereo impulse response (`.wav`). Select **B** and click the file name or browse icon to load a second response and blend two mics, speakers or spaces in one slot. The **A** and **B** dots show which files are loaded. The slot chooses **Cabinet** or **Long IR** when you load a new file, and you can override it with **Length**. **Balance**, **Align**, and **Invert B** stay dimmed until both responses are loaded. IR levels vary, so match the wet volume with Input and Output. See [IR processing](ir-processing.md) for details.

| Control | Range | Start | What it does |
| --- | --- | --- | --- |
| **Input** | -36 to +18 dB | 0 dB | Gain into convolution; changes only the wet signal. |
| **Low cut** | 0–2000 Hz | 0 Hz | Wet high-pass, 12 dB/octave; 0 bypasses. |
| **High cut** | 200–20000 Hz | 20000 Hz | Wet low-pass, 12 dB/octave; 20000 bypasses. |
| **Pre-delay** | 0–500 ms | 0 ms | Delays the wet response, leaving dry timing unchanged. |
| **Output** | -36 to +18 dB | -18 dB | Wet level after convolution and cuts. Preserves the original cabinet gain. |
| **Balance** | 0–100% | 50% | Linear blend between IR A (0%) and IR B (100%). Dimmed until both IR A and IR B are loaded; when IR B is empty, IR A plays at 100% unmodified. |
| **Align** | -5 to +5 ms | 0 ms | Sub-millisecond causal time alignment between IR A and IR B with zero added latency. Positive delays IR B; negative delays IR A. Dimmed until both IR A and IR B are loaded. |
| **Mix** | 0–100% | 100% | Linear dry/wet blend; 0% passes the original signal unchanged. |

**Display:** Cabinet overlays the frequency response (including Balance, Invert B, Align, and the 12 dB/octave Low/High cut) over the live output spectrum, with a hover frequency/dB readout. Long IR shows the peak envelope on a time axis with a hover time readout. With both files loaded, faint curves show the Balance-weighted raw IR A and IR B responses, a compact legend identifies A, B and Blend, and subtle shading in Cabinet mode highlights phase cancellation below the in-phase sum. Hover for duration and blend settings.

**Tips:**

- Start at -18 dB Output and match the level with the strip below the editor.
- Pair a bright close mic (IR A) with a warmer or off-axis mic (IR B) and sweep **Align** slowly across +/-1 ms while watching the frequency response to lock in phase or shape midrange comb filtering. Toggle **Invert B** to check polarity if the low end thins out.
- For a reverb insert, check that the badge reads **Long IR**, start at 10–25% Mix, add 15–40 ms Pre-delay and use the cuts to keep the tail clear. On a send, use 100% Mix.
- Input and Output change level, with no saturation. Input changes how strongly new audio excites the IR; Output also adjusts an already ringing tail.
- Blend unusual resonances or textures with the dry signal. Pre-delay changes the spacing of cancellations at intermediate Mix settings.
