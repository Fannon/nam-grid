# Rig presets

A rig preset saves the complete 16-slot setup: modules, capture/IR references, controls, routing, modulation, macro values and names, and performance scenes.

## Load and save

Click the preset name in the header to open the [preset browser](browser.md). Search your preset folders, then choose **Load**, press Enter, or double-click. The arrows beside the preset name step through the current folder.

- **New** (page with a plus) starts an empty rig after confirmation.
- **Save** (disk icon) opens **Save as...**, so an ordinary click never overwrites a file.
- **Shift-click** or **Alt-click Save** overwrites the loaded preset. Right-clicking also offers **Save over** and **Save as...**.
- Edits after loading or saving are not written automatically.

The default `Documents/NAM Grid/Presets` folder contains **Empty** and a **Drive Examples**
subfolder with a starting rig for each Pedal Drive style, Flat/Tight/Warm clean boosts,
and two split-band bass rigs. Add other preset folders in **Settings**.
Choose **Settings > Install factory content...**, then select a library folder,
to add Empty and the drive examples.
NAM Grid creates **NAM Captures** and **Presets** subfolders, adds them to their
library lists and indexes them. Existing files, including edited presets, are
preserved; missing factory files are restored. The **+ NAM / IR / Preset folder**
buttons instead index content you already have. The drive examples contain effects only; add your amp and cabinet captures where
needed. Loading one replaces the current rig. See [Pedal Drive](modules/pedal-drive.md).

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
and **Photon lead plate** are its most immediate starting points; **Soft ambient
bed** adds moderate, gently moving sustain for picked chords.

For delays, **Quiet ducked support**, **Rock lead echo** and **Gentle pad echoes**
keep the guitar in front. **Bright dotted echoes**, **Clean dotted tape** and
**Sparse stereo heads** add synchronized rhythms. See the
[delay starting points](modules/delay.md#factory-starting-points) for timing and
texture differences.

The longer swells and washes are deliberate ambient choices. Leave space between
phrases and set Mix against your dry guitar. Use the module's Reset action to
return to its insertion sound.

Factory presets are established starting points. Delay banks deliberately offer
some of the same rhythmic roles across types: replacing the module should not
mean losing a favorite beat division. Each bank voices those roles for its own
character, from clear rhythmic repeats to dark echoes and smeared clouds.
Other modules keep a shorter selection where their insertion default already
covers the usual starting point. Recipes use the module's own ranges;
similarly named controls in other plugins do not imply identical processing or
knob values. Threshold, drive and output trims assume ordinary interface gain
staging, with normal playing peaking around -9 dBFS.

| Modules | Factory starting points |
| --- | --- |
| Butter Comp | Silk leveling, Cream sustain, Snap rhythm, Thick parallel |
| Pedal Comp | Light always-on, Snappy clean picking, Long lead notes, Acoustic strumming, Parallel keys |
| Smooth / Punch Compressor, Peak Limiter | Clean guitar leveling, Even bass notes; Tight picking, Parallel punch; Louder, controlled, Rounded clipper |
| Outboard Channel | Tight rhythm bus, Clean parallel glue, Pushed lead |
| Console EQ | Warm, Bright and open, Fat, Smooth top, Lean for the mix |
| Guitar EQ, Cut EQ, Parametric EQ | Scooped mids, Mid-forward lead, Dark jazz clean; Tight high gain, Bass cleanup, Telephone band; Low-mid mud cut, Harshness cut |
| Multiband Dynamics | Gentle glue, Over the top, Fast and tight, Clean sparkle, Pad detail; factory recipes restore Threshold and band splits |
| Transient Shaper | Defined picking, Soft acoustic, Tight palm mutes, Gentle note sustain, Shorten the room |
| Graphic EQ | Broad mid scoop, Lead mid boost, Tight into amp, Bass clarity, Acoustic air, Warm keys; each selects its voicing |
| Dynamic EQ | Broad low-mid control, Palm-mute control (after amp), Tight into amp, Harsh pick tamer (after amp), Bass boom control, Resonant synth tamer, Palm-mute low shelf, Cab fizz high shelf |
| Filter, Wah, Auto Swell | Touch wah, Bass envelope, Funk quack, Slow vowel, Down sweep, Ladder bass, Vocal formant, Moving notch; Cocked wah, throaty and lead bite; Slow chord bloom, Long ambient fade |
| Volume Pedal | Rhythm to lead boost, Slow swells, Linear pedal |
| Boost, Tube Boost, Distortion | Tight amp push, Warm push, Mid push; Warm tube edge, Hot preamp grit; Clean lows, warm grit, Hard rhythm, Octave-up fuzz, Sputtering gated fuzz, Parallel drum grit |
| Pedal Drive | Screamer boost, Blues breakup, Rodent distortion, Sustaining fuzz, Bass drive, clean lows, Pick edge |
| Pedal Distortion | Classic rock distortion, British crunch, Scooped metal rhythm, Raw garage grit, Singing lead, Parallel chainsaw |
| Digital Delay | Clear quarter-note lead, Slapback, Dotted eighth, Ducked lead, Quarter-note ping-pong, Quiet ducked support, Clear eighth-note rhythm, Half-note space, Modulated rack lead, Lo-fi echoes |
| Analog Echo | Warm lead repeats, Dark modulated wash, Dark slapback, Bright dotted echoes, Warm quarter notes, Soft eighth-note pulse, Dark dotted lead, Modulated half-note bed |
| Tape Echo | Tape slapback, Worn tape repeats, Rock lead echo, Clean dotted tape, Warm quarter-note tape, Eighth-note tape bounce, Dotted-quarter tape drift, Half-note tape haze |
| Multi-head Tape | Rolling three heads, Stereo cascade, All-head wash, Sparse stereo heads, Eighth and quarter heads, Dotted and quarter heads, Synced rolling heads, Half-note head cloud |
| Reverse Delay | Reverse half notes, Reversed solo, Short reverse texture, Eighth-note reverse flicker, Quarter-note reverse bloom, Dotted-quarter reverse wash |
| Dual Delay | Quarter and dotted eighth, Wide ping-pong, Tight stereo double, Eighth and dotted eighth, Quarter and eighth, Quarter and triplet, Synced dotted ping-pong, Half and dotted quarter |
| Diffused Delay | Echo into cloud, Oil can echo, Gentle pad echoes, Soft dotted-eighth rhythm, Quarter-note echo halo, Triplet echo clusters, Dotted-quarter dream, Half-note cloud |
| Space Tape Echo | Slap and spring, Three-head dub, Clean long head, Dark spring wash, Runaway dub, Short and long heads, Worn twin-head trail |
| Bucket Brigade | Compact slap, Chorused dotted eighth, Vibrato trails, Clear analog lead, Driven repeats, Short chorus double |
| Pitch Delay | Octave halo, Climbing fifths, Backwards octave, Wide octaves, Descending fourths, Detuned double |
| Feedback FX Delay | Swept dotted echoes, Slow phaser trail, Pulsing quarter notes, Metallic fragments, Tremolo slap, Low ring flutter |
| Pattern Delay | Even stereo heads, Accelerating taps, Spreading swell, Four-line halo, Drum echo, Dotted-eighth reply |
| Granular Delay | Scattered chords, Reverse shards, Broken repeats, Subtle grain double, Quarter-note reverse swells, Low-octave stutter, Shimmer trails, Quarter-note shimmer wash |
| Room | Live room, Small amp room, Bright ambience, Big live room |
| Dense Plate | Long silver plate, Short bright plate, Singing lead plate, Warm rhythm plate |
| Hall | Big dark hall, Ducked lead hall, Small recital hall |
| Cloud | Chord afterglow, Long ducked cloud, Light moving halo, Percussion mist, Wide synth bed |
| Spring Reverb | Warm tank slap, Small amp spring, Surf drip, Short bright splash |
| Shimmer Reverb | Slow octave bloom, Octave on the pick, Bright octave stack, Crystal staircase, Low fifth swell, Dark octave-down pad, Gentle octave halo, Rising fifth cloud |
| Airwindows Plate | Compact guitar plate, Long dark plate, Clear lead plate |
| Airwindows Guitar Hall | Close guitar hall, Distant dark hall |
| Digital Black Gate | Hiss-softened tails, Gentle partial hush; calibrate Threshold for your input |
| Airwindows Tape | Light tape rounding, Thick parallel tape |
| Galactic Space | Slow dark space, Wide bright wash, Gentle stereo orbit |
| Cosmic Echo | Echoes, swells, dense spaces and plate ambience across its styles; see the [factory preset guide](modules/cosmic-echo.md#factory-presets) |
| Chorus, Juno Chorus, Flanger, Phaser | Subtle clean width, Lush 80s chorus, Deep watery chorus; Wide two voices, Mode II sweep, Fast vintage shimmer; Slow jet sweep, Light comb motion, Parked metallic comb; Slow vintage phase, Deep stereo phase, Resonant vintage phase |
| Harmonic Tremolo | Brown-panel amp, Slow swirl, Synced throb, Subtle shimmer, Slow stereo pad |
| Auto Tremolo, Vibrato, Uni-Vibe, Rotary | Amp tremolo, Hard eighth-note chop, Stereo auto-pan; Seasick warble, Delayed lead vibrato, Vintage amp vibrato, Slow tape drift; Vibrato mode swirl, Fast chorus churn; Slow chorale, Fast tremolo, Overdriven cabinet, Drum rotor only |
| Mono Octaver, Stereo Doubler, Stutter, Bitcrusher | Octave-down blend, Synth bass, Two-octave blend; Wide loose double, Tight rhythm double, Thick lead double; Sixteenth-note chops, Eighth-note gate, Triplet chop; Broken small sampler, 12-bit sampler, Low-bit guitar, Vintage DAC |
| Pitch Shift | Fifth underneath, Shifted fifth only, Octave above, Octave below, Subtle detuned blend |
| Ring Modulator | Square chopper, Robot growl, Metallic bells, Sci-fi sweep, Synced warble |
| Frequency Shifter | Barberpole sweep, Spiraling echoes |
| Granulator | Grain cloud, Ambient haze, Octave shimmer, Low drone tunnel, Phrase mosaic, Reverse swells, Rhythmic blocks, Glitch interrupt, Fifths arpeggio, Dark frozen bed, Pick triplet, Frozen chord keys, Close double, Reverse pickup, Half-time staircase, Broken sixteenths |
| LoFi Tape Machine | Subtle drift, Worn cassette, Damaged tape (the [guide's starting points](modules/lofi-tape.md#starting-points); the last two include tape hiss) |

User presets only:

- **Noise Gate, Noise Gate (Smart):** set the threshold to your noise floor and quiet notes; learn the Smart Gate's profile from your own input.
- **Noise Gate (AI):** adapts to the input by itself; Reduction and Sensitivity are a matter of taste.
- **Utility:** balance, polarity, channel choice and alignment depend on the rig.

The on-demand [Signal Monitor](modules/utility-volume.md#signal-monitor) has no sound settings or presets.
- **Console Colour, Freeze / Hold:** choosing the desk is the whole setting, or the sound depends on a live trigger.

Synced recipes select both Tempo sync and Division. Unsynced recipes restore
free time/rate; switching recipes cannot accidentally inherit sync, feedback,
mode, hold or output edits from the previous sound. Mix assumes ordinary insert
use. Set Mix for your routing, especially with **Keep dry level** or on a send.
Recipes play at about the loudness of the module's insertion default, so
switching between them compares tone rather than volume. Boost recipes, Peak
Limiter's **Louder, controlled** and Volume Pedal's **Rhythm to lead boost**
deliberately add level. Drives and compressors get quieter on hard strumming
than on light picking, so their recipes are matched between the two.
Mono Octaver expects single notes. The Uni-Vibe vibrato recipe explicitly sets
its hidden Mix to 100% so only the phase-shifted signal is heard.
