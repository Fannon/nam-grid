# Editor

Build your rig in the grid, then use the panel below it to shape the selected module. The main controls stay visible while you browse sounds, so you can compare tones without losing your place.

![NAM Grid editor with an example rig and its amp capture selected](screenshots/grid.png)

## Find your way around

| Area | What you can do |
| --- | --- |
| **Header** | Switch [scenes](performance.md#performance-scenes), load or save [rigs](presets.md), **Undo / Redo**, open **Modulation**, the [tuner](tuner.md), and **Settings**. |
| **Grid** | Arrange modules across Pre, lanes A/B, and Post. See [Grid & routing](grid.md). |
| **Module editor** | Adjust the selected module, switch its mode, and view its response. |
| **IN / OUT** | Set the level entering and leaving the whole rig. |
| **Macros** | Adjust four assignable controls below IN. Double-click a label to name it; names and values are saved with the rig. |
| **A/B** | Balance the two parallel lanes. **Routing** opens their [level, timing, and split controls](grid.md#routing). |

Modulation and Tuner have icons beside their names, and the gear icon opens **Settings**. Beside the preset arrows sit **New**, **Save**, **Undo** (`Ctrl/Cmd+Z`), and **Redo** (`Ctrl/Cmd+Shift+Z` or `Ctrl/Cmd+Y`); hover over any icon for help. A divider and subtly lighter background mark the parameter area below the grid, including when auditioning modules in the browser.

Visualizations use the same black as the grid, with matching space above, below and to the right of the module display.

## Build and arrange a rig

Each grid card is one slot. Click **+ Add module** or a module's name to choose a module in the [library browser](browser.md), which lets you audition before you commit. Click the card's header to select it for editing, and click its slot ID (such as **A1** or **Pre1**) to bypass or enable it: a filled ID runs, an outlined, dimmed one is bypassed. A card with a mode selector shows the chosen style in muted text under the module name, and the module header repeats it next to the name, so a rig can be read at a glance.

Drag cards to move, swap or copy modules, or right-click a card for **Clear**, **Copy**, **Move** and **Swap**; the [mouse and keyboard](#mouse-and-keyboard) table lists the drag modifiers. Controls and bypass travel with the module, while host automation stays with the slot. Moving modules never copies or deletes files on disk.

You can also drag external files from Explorer or Finder directly onto the window: drop a `.nam` capture or `.wav` impulse response (or two `.wav` files at once for a dual-IR blend) onto any grid card or the module editor, or drop an `.ngrid` rig preset anywhere on the editor to load it.

Use **Undo** (`Ctrl/Cmd+Z`) and **Redo** (`Ctrl/Cmd+Shift+Z` / `Ctrl/Cmd+Y`) to step through up to 24 recent rig and parameter edits. Continuous knob drags coalesce into one step, and parameter-only recalls apply smoothly without reloading captures or interrupting audio.

Delete or Backspace clears the selected module when the grid is open. While typing, these keys edit the text. Escape closes Settings (whose changes save immediately) or cancels the preset browser and any audition, including while searching.

## Inspect the signal

Click the global input/output meters or a grid slot's output meter to
open the [Signal Monitor](modules/utility-volume.md#signal-monitor) at that point.
Every active slot shows its input on the left and its output on the right, like the
stereo **IN** and **OUT** meters beside their knobs. Clicking a slot's input meter is a
shortcut to the preceding slot's output monitor; for Pre 1 it opens the input monitor.
It uses the lower editor panel and leaves every module slot available. Click
another point to move it; select a module or the tuner, press **Escape**, or click
**Close** to return. The same meter also toggles it closed. Monitoring is
transient and is not saved with the rig.

## Shape a module

Every module editor uses the same layout:

- **Top row:** slot ID, category badges, then the module name with its selected mode. Click the slot ID to enable or bypass the module, as on its grid card; both control the same automatable Enabled parameter. Hover over the name for a description of the module. Quick-star, browser and previous/next align on the right.
- **Options:** tempo sync and sound-specific choices such as **Style**, **Mode**, **Quality** or **Heads**, on the right below the top row. Click a two-choice option to toggle it; longer lists open a menu.
- **Knobs** fill from the left, with **Output** before **Mix**. Each row fits up to five controls. Modules with up to eight knobs use four columns.
- **Display:** a visual guide to the module's response or your playing, with that module's input, output and gain in its footer.

Drag a knob or click its value to type a number; double-click restores its starting value, and right-click assigns [modulation](performance.md). Every knob and **Enabled** can be automated by your DAW; other header options are saved with the rig but cannot be automated.

The pointer becomes a text cursor over an editable value. Click the number below
the knob, type the new value, and press **Enter** to apply it or **Escape** to cancel.

Every built-in module except NAM and Cabinet IR has a **Presets** menu in the top row, between the module name and
the browser button. Choosing a preset sets that module's controls; Smart Gate user presets
also restore the learned noise profile by preparing a replacement gate. The rest of the rig
is unchanged. The button shows the preset's name while its controls and any saved profile
match. The rig or project stores the resulting values and profile, not a link to the preset.

- **Factory presets** come first: a few established starting points for most modules, listed
  in [Rig presets](presets.md#choosing-useful-starting-points). Factory entries are read-only.
- **Your presets** follow after a divider. **Save current as...** saves this module's
  current controls and, for Smart Gate, its learned profile as a new preset, also when you started from a factory preset.
  Type a name and press **Enter** to save it in the module's preset folder; **Escape** cancels.
  The new preset appears in the menu immediately. Saving with an existing name asks before replacing it.
- **Show presets folder** opens the folder in Explorer or Finder; rename or delete presets
  there.

Your presets are `.json` files in `Module Presets/<module>` inside your first preset folder
(by default `Documents/NAM Grid/Presets`). Presets in the same place in your other preset
folders also appear, so you can share a preset by copying its file. A preset stores only
that module's controls, under their permanent names, so it works in any slot. Presets from
older versions load, with newer controls at their defaults; files from a newer NAM Grid, or
that cannot be read, are skipped and counted at the end of the menu. They are not listed in
the library browser.

Previous/next stays within the current effect category or capture/IR folder. Adding a module gives you useful electric-guitar [starting settings](modules/README.md#starting-settings), with acoustic and bass suggestions.

### Displays and meters

Displays help answer practical questions: Is the compressor working? How dark are the repeats? Where is the EQ cutting? Some show live audio; others sketch the current settings. Their labels identify which is which.

Many displays are directly interactive: drag band nodes or cutoff handles on EQ graphs (use the mouse wheel over bell or dynamic nodes to adjust Q), drag threshold/ceiling/drive handles on Compressor, Limiter, Gate, and Drive plots, and double-click any handle to reset it to its starting default.

Hover over a graph for its explanation, colour legend and axis ranges. Captions
show live measurements and useful derived information. Displays whose footer would
only repeat a legend or scale leave it to the hover help and use that row for the
chart; footers with live values, such as decay times and dynamics scales, stay.

Frequency charts, including the Signal Monitor spectrum, show a vertical line
at the pointer and a label such as **698.5 Hz | F5**. The frequency follows that
chart's axis, including partial-width and linear-frequency plots. The note names
the nearest equal-tempered pitch at A4 = 440 Hz. Move outside the chart to clear
the readout. Hovering leaves knob values and saved rigs unchanged.

Time-based displays, such as delay repeats, reverb decays, modulation and
slice patterns, mark 10, 20, 40, 100, 200 and 400 ms and 1, 2, 4, 10, 20 and 40 s with faint dotted
lines. Only marks that fit the chart's time span are drawn, and marks too close
together are skipped. Reverb decays use a logarithmic time axis, and the LoFi
Tape and tuner histories count back from now. Hover over these charts for the
exact time at the pointer, in the same way as frequency charts.

Compressor and limiter gain-reduction displays use a 0–16 dB scale, giving typical
2–4 dB compression more room while allowing heavier reduction. Outboard Channel
and Butter Comp histories mark 2, 4, 8 and 12 dB. The numeric GR readout continues
above 16 dB even when the graph or bar reaches its edge. A red lower edge on a
history, or a red tip on a bar, marks reduction beyond 16 dB; it indicates heavy
compression, not digital clipping. Gate attenuation displays
keep their wider scales. The Peak Limiter history spans the full display. A red
strip along the top marks the intervals where the input crossed Ceiling after
Input gain. The dashed line shows the current threshold on the input scale.

Use the **level meters** in the display footer to compare tones at similar volume. They read the same scale as the slot meters, -60 to +6 dBFS, with `-12` and `-6 dB` reference ticks:

- **Gain near 0 dB** means the module adds little overall level—useful for a fair bypass comparison.
- The bar is RMS over the last 0.4 seconds; the tick is the held peak. The two numbers read RMS, then peak, in dB.
- Red above 0 dBFS warns of a hot level. On the main **IN** and **OUT** meters (which include `-12 / -6 / 0 dB` scale cues), click the top red clip cap to clear it, or click the meter body to open Signal Monitor. Between modules this is headroom information; at **OUT**, it is the level sent to your DAW.

Turn all displays on or off in **Settings > Visualizations**. This changes only the display, never the sound or saved settings. The [module guide](modules/README.md) explains each module's display.

## Settings

The gear icon in the header opens **Settings**, which manages your capture, IR and preset folders (see [library folders](browser.md#library-folders)) and a few preferences:

![Settings with library folders, rig behaviour and documentation buttons](screenshots/settings.png)

- **Visualizations** turns all module displays on or off.
- **Main macros** shows or hides the four knobs below IN. They are shown by default; unassigned macros are dimmed. Hiding them preserves their values, names and assignments.
- **Preset switch** chooses how rigs change while you play; see [rig presets](presets.md#switching-while-you-play).
- **Startup rescan** rescans your folders whenever NAM Grid starts.
- **UI scale** (under **Display**) opens a dropdown to scale the editor window from `100%` to `200%`, automatically limiting options that would exceed your monitor.
- **Browser text** (under **Display**) opens a dropdown to choose **Small**, **Normal**, **Large**, or **Larger** row height and font size in the library browser.
- **Settings folder** opens the folder that stores these choices; see [where settings are stored](troubleshooting.md#where-are-my-settings-stored).
- The footer buttons open this documentation, the source code and the issue tracker.

### Rig behaviour

Settings also holds **Trails** and **Keep dry level**. These affect the whole rig
and stay saved with that rig and its scenes, independently of user preferences.
Both are off by default.

![Rig behaviour switches in Settings: Trails and Keep dry level, saved with the rig](screenshots/rig-behaviour.png)

- **Trails:** bypassed delays and reverbs ring out instead of stopping. After the 5 ms bypass fade, new playing no longer reaches them, while their repeats or reverb tail continue over the dry signal. Off by default; saved with the rig and recalled by scenes. Re-enabling a ringing module adds new playing to its tail. Turning Trails off fades a ringing tail over 5 ms, and replacing the module drops it with the usual switch fade. A tail ends once it stays below -100 dB: for 2 s with reverbs, and with delays for their longest possible gap between repeats (9 s for most, 11 s for Space Tape Echo through Granular Delay and 17 s for Dual Delay). It also ends within 30 s for delays and Shimmer, 45 s for Room, Dense Plate, Cloud, Hall and Spring, or 60 s for Pedal Plate, Guitar Hall, Space Reverb and Cosmic Echo. A tail still ringing fades during the final second of that limit, within the time reported to the host. A ringing module uses as much CPU as an active one, and it then drains silently as before. Freeze, Stutter and the modulation effects keep their normal bypass.

**Keep dry level** changes the Mix law of delays and reverbs:

| Mix | Off: dry/wet crossfade | On: dry stays at unity |
| --- | --- | --- |
| 50% | 50% dry + 50% wet | 100% dry + 50% wet |
| 100% | Wet only | 100% dry + 100% wet |

Use it to add ambience while keeping the dry attack at its original level. Leave
it off for a wet-only parallel return or the usual dry/wet crossfade. Turning it
on can raise the combined level; module Output still trims the result. Changes
ramp over 20 ms. Freeze and Stutter keep their usual Mix behaviour.

## Mouse and keyboard

| Where | Action | Result |
| --- | --- | --- |
| Knob | Drag, or click the value and type | Change the setting |
| Knob | Double-click | Restore the starting value |
| Knob | Right-click | Assign or remove [modulation](performance.md#quick-assignment) |
| Modulated knob | Alt/Option-drag (add Shift for finer steps) | Change the modulation depth |
| Grid card | Click the header | Select the module |
| Grid card | Click the name or **+ Add module** | Open the browser for that slot |
| Grid card | Right-click | Clear, Copy, Move or Swap |
| Grid card | Drag onto another card | Move or swap |
| Grid card | Shift-drag | Replace the target and empty the source |
| Grid card | Alt/Option-drag or Ctrl/Cmd-drag | Copy |
| Browser | Ctrl/Cmd+F | Search |
| Browser | Up/Down, Page Up/Down, Home/End | Move through results |
| Browser | Enter or double-click | Apply or load (from search, press Enter twice) |
| Browser | Escape | Leave search, then cancel |
| **Save** | Shift-click or Alt-click | Overwrite the loaded preset |
| Scene **1 2 3** | Click / right-click | Recall / store or clear |
| Interactive plots | Drag handle / mouse wheel / double-click | Adjust EQ, Comp, Gate, or Drive directly; wheel adjusts Q; double-click resets |
| Main IN / OUT meter | Click top red clip cap | Clear held clip indicator |
| Editor / grid card | Drag external `.nam`, `.wav`, or `.ngrid` file | Load capture, single/dual IR, or rig preset |
| Editor | Ctrl/Cmd+Z / Ctrl/Cmd+Shift+Z (or Ctrl/Cmd+Y) | Undo / Redo |
| Tuner, Routing | Escape | Return to the module editor |
