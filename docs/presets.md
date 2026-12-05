# Rig presets

A rig preset saves the complete 16-slot setup: modules, capture/IR references, controls, routing, modulation, macro values and names, and performance scenes.

## Load and save

Click the preset name in the header to open the [preset browser](browser.md). Search your preset folders, then choose **Load**, press Enter, or double-click. The arrows beside the preset name step through the current folder.

- **New** (page with a plus) starts an empty rig after confirmation.
- **Save** (disk icon) opens **Save as...**, so an ordinary click never overwrites a file.
- **Shift-click** or **Alt-click Save** overwrites the loaded preset. Right-clicking also offers **Save over** and **Save as...**.
- Edits after loading or saving are not written automatically.

NAM Grid creates `Documents/NAM Grid/Presets` for your saved rigs. Use
**+ Preset folder** in **Settings** to add folders that already contain presets.

Presets use `.ngrid` files. They reference NAM and IR files by path rather than embedding them, so keep those files in place when moving or sharing a rig. If a referenced file is missing, relink it through the module browser; NAM Grid will not silently substitute another file.

## Switching while you play

Choose **Settings > Preset switch**:

- **Short fade** (default): a brief fade out and in, about 25 ms total. Best when CPU headroom is limited.
- **Crossfade:** a 40 ms blend without the gap. Both rigs run briefly, so allow extra CPU headroom.

Old delay and reverb tails end with the transition. Large rigs can take a moment to prepare. A rig with different latency may also cause your DAW to restart audio processing briefly.

## Presets, projects, and scenes

- A **module preset** (the **Presets** menu in each module editor) changes one module's controls. Factory module presets are built in; your own are saved in `Module Presets` inside your preset folder. See [Shape a module](ui.md#shape-a-module).
- A **rig preset** can replace modules and captures as well as controls.
- A **DAW project** recalls the current rig and host automation as part of the project.
- A **performance scene** changes controls within the current modules; it cannot load a different capture or module.

Your library folders are personal settings and are not replaced by a rig or project. **IN**, **A/B** and **OUT** are part of the rig. Tuner activation, reference, and mute are also left unchanged by rigs and scenes. Frozen or held audio is not saved.

## Module presets

Every built-in module except NAM and Cabinet IR has a **Presets** menu. It works
with user presets even when the module has no factory presets. NAM captures and
IR files are chosen in the browser and saved with the complete rig instead.

Choose a factory starting point, adjust it, then use **Save current as...** to keep
your own copy. User presets are JSON files inside `Module Presets/<module>` in
your first preset folder. Presets from all configured preset folders appear in
the menu; **Show presets folder** opens the saving location.

Choosing a preset changes that module's controls, including its mode, tempo
options and any shared EQ knobs it uses. Controls omitted by a recipe return to
that module's insertion defaults. Pedal Comp keeps Pickup unless the recipe
specifies an instrument. Bypass, unrelated controls, other slots, routing,
modulation assignments and scenes stay as set. Presets do not create modulation
assignments: for example, the Wah recipes are parked tones until you assign a
pedal or modulation source to Position.

### Saving a sound for later

Factory recipes can be revised, renamed, reordered or removed in updates.
Selecting one copies its settings into ordinary parameters. A project or `.ngrid`
rig stores the resulting values; it never looks up the factory recipe again.
Changing the factory catalog therefore cannot change a saved rig or project.
The button's matching name is only a description of current values, so it can
change or disappear when the catalog changes without affecting the sound.

**Save current as...** also saves the current module's control values rather than
a factory name or index. Use it to retain a factory starting point independently
of future catalog changes. Smart Gate user presets also save and restore the
learned noise profile. Saving an untrained gate remembers that state; recalling it
clears any current profile. Older user presets without a profile change controls
only, leaving the current profile in place. Factory presets contain controls only.
Recalling a module preset always leaves Learn off, including older presets saved while learning.
Live held audio is not saved. Complete rigs/projects also retain noise profiles. DSP improvements follow the separate [compatibility contract](development.md#parameter-and-project-compatibility).

### Choosing useful starting points

For everyday guitar sounds, start with **Small amp room**, **Warm rhythm plate**,
**Small recital hall**, **Light moving halo** or **Small amp spring**. For a
clearer lead, try **Singing lead plate** or **Clear lead plate**. **Gentle octave
halo** introduces shimmer without a large pitched wash; **Gentle stereo orbit**
is the restrained Galactic Space option. Cosmic Echo's **Compact Gemini room**
and **Photon lead plate** are its most immediate starting points. **Solstice
afterglow** lets picked chords open into a longer tail.

For delays, **Quiet ducked support**, **Rock lead echo** and **Gentle pad echoes**
keep the guitar in front. **Bright dotted echoes**, **Clean dotted tape** and
**Sparse stereo heads** add synchronized rhythms. See the
[delay starting points](modules/delay.md#factory-starting-points) for timing and
texture differences.

The longer swells and washes are deliberate ambient choices. Leave space between
phrases and set Mix against your dry guitar. Use the module's Reset action to
return to its insertion sound.

See the [complete factory preset catalog](factory-presets.md) for all module
banks, instrument starting points and effects that need input calibration.
Synced recipes set both Tempo sync and Division. Time, feedback, mode and
output settings return to the recipe's values when you change presets.
Mix assumes ordinary insert routing. Revisit it on a send or with **Keep dry level**.
