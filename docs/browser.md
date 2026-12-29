# Library browser

Find effects, NAM captures, cabinet IRs, and rig presets in one place. You can listen before deciding: slot choices are auditions until you apply them.

![Library browser showing modules](screenshots/browser-modules.png)

## Open the right browser

- Click **+ Add module** or a module name to choose something for that slot.
- Click the browser icon in a module editor to jump to its current category or folder.
- Click the preset name in the header to browse complete rigs.
- Open **Settings > Browse library** to search all sound content.

The slot browser offers **Modules**, **NAM captures**, and **IR files**. The preset browser handles complete `.ngrid` rigs; it does not change individual slots.

## Browse and audition

Choose a folder or category, then select a result. The details pane describes the selection and shows capture metadata or a module's controls.

Hover a result to read its complete filename, including the extension. The details
title wraps in full; its table follows below it. Long titles and their details
scroll together so the remaining fields stay accessible.

Folders starting with `_` appear first among siblings. The NAM and IR sidebars
show only library folders. Use search tags such as `vendor:brand`, `creator:maker`
or `eq:balanced`, or click a value in Details to search for it. **All folders**
clears the folder selection; search and stars still apply.

Details expand known filename and subfolder abbreviations into device vendors, capture creators,
models, gain, EQ, channels, captured pedals, microphones, speakers and knob settings.
Details use an aligned label/value table with capitalized category labels. Matching
filename and folder hints are combined into one row per category; repeated values
are shown only once.
Unknown tokens stay unknown, and a source platform is distinct from a capture creator.
The **Folders** row lists every indexed folder containing the same NAM or IR
content, including renamed copies. Multiple copies in one folder list it once;
files without a content hash show only their own folder. Clicking a folder opens it,
clears search and filters, and selects that folder's copy, including a renamed copy.
The current copy stays selected when it is already in that folder. **Type** appears
as a single value in the same table as Vendor and Model.
Scroll over the details pane to read longer descriptions and folder paths.
Click an underlined attribute value to search **All folders** in the current NAM
or IR tab. Each vendor and each model in a dual rig has its own link. This replaces
the search and clears folder and Starred restrictions.
The shipped vocabulary includes NAM Catalog aliases and compact device exports such as
`M CR Imperial TON - Tone King Imperial Mk II Lead BAL.nam`. The gain-first prefix supplies
gain, model, make and any captured pedal tags. The optional description adds settings.
`DI` marks a cabinet-free export. When the file supplies a Type in its metadata,
the browser uses it. Older make-first exports such as `A FEN DLX CL.nam` also
produce tags. The alias vocabulary ships with the plugin.

The details sidebar shows a NAM file's embedded make, model and **Modeled by** when
available. You can search an embedded credit using `creator:`. The sidebar falls
back to inferred tags when the file has no useful value.

Put optional artwork in the same folder as the NAM or WAV file:

| Library file | Optional artwork |
| --- | --- |
| `Clean Plexi.nam` | `Clean Plexi.png` |
| `Studio Cab.wav` | `Studio Cab.png` |

Images load when selected and can be up to 2048 × 2048 pixels and 4 MiB. A renamed or relocated copy can display artwork beside another indexed file of the same type with identical contents; the browser checks the selected file's folder first.

## Automatic tone analysis, row previews & sidebar graphs

NAM Grid measures captures and impulse responses automatically in the background and caches the results on disk by content hash (`tone-map-cache.json`) so you never need external profiling scripts or sidecar files.

![NAM capture browser with inline EQ sparklines, side-by-side gain numbers, filter chips and sidebar graphs](screenshots/browser-nam.png)

- **Inline row previews:** Analyzed NAM rows show a compact EQ-curve sparkline alongside three color-coded THD% gain readouts (`-42 / -30 / -12 dBFS` — soft, medium, and hard picking). Analyzed IR rows show a response sparkline and 95% energy decay time (`ms` / `s`). Hover any row for its full filename and exact measurements.
- **Sidebar graphs:** Selecting any NAM capture or IR automatically measures it in the background if it is not yet cached and displays its frequency response and THD/gain dynamics plot (NAM) or stereo frequency response and Schroeder energy-decay curve (IR) in the Details pane. Hover the Details heading for exact distortion, compression, and tone summaries.
- **Folder item counts:** Each folder or category in the left sidebar shows its recursive item count.

## 2D Tone Map & Find Similar

For **NAM captures** and **IR files**, switch the **List | Map** segmented control in the results header to explore your library visually in 2D.

![2D Tone Map in the library browser](screenshots/browser-tone-map.png)

- **Axes & views:** NAM captures default to **Dark–Bright** vs **Clean–High Gain** (plus **Midrange**, **Compression**, and **Tone Space (PCA)**). IR files default to **Dark–Bright** vs **Short–Long** (plus **Midrange**, **Low End**, and **Tone Space (PCA)**). Click the view pill at the top right of the map to cycle views.
- **Explore & audition:** Click or drag across dots to audition captures or IRs in real time, double-click (or press Enter) to apply, scroll to zoom around the pointer, and right-drag or Alt-drag to pan.
- **Filter pills:** Filter by gear category (`Amp+Cab`, `Head`, `Cab`, `Pedal` for NAM; `Cab`, `Space`, `Other` for IR) in addition to your active search query, filter chips, folder, and **Starred** toggle.
- **Find Similar:** Select any point and click **Find Similar** to highlight its closest tonal neighbors across the full multi-band profile (skipping identical-hash duplicates), then step through matches with **Prev / Next**.
- **Background analysis:** Opening the map (or clicking **Analyze**) profiles any uncached files in parallel background threads and updates the cache for instant reloads. Click **Stop** to pause analysis at any time.

Folder inference stays within the configured library root. The nearest matching
folder wins for each category, and filename hints take precedence over folders.
For example, `Pedals/Brand/Take.nam` supplies a pedal category and device vendor;
`Maker/Brand/Clean/Take.nam` supplies creator, vendor and gain hints.
IR provider folders such as `Provider` supply creator hints.

IR names follow each vendor's own habits rather than the NAM grammar, so they have their
own vocabulary. It recognises cabinet sizes and back types (`412`, `1x12`, `112 C`, `Closed`),
speakers, microphones and mic positions, combined mic codes (`421+121`, `57-05`), acoustic
guitars and pickup matches (`Pz1`, `SB1`), reverb units such as `BM7`, and sample rate
(`48k`). **Category** gives the broad type: `Cabinet`, `Bass cabinet`,
`Acoustic`, `Hall`, `Room`, `Plate`, `Spring`, `Chamber`, `Ambience` and so on, from the
filename first and then the nearest folder.

Evidence decides what ambiguous words mean. A name counts as a cabinet once it has a size or
speaker, or a vendor and a mic. Only then can a vendor sit anywhere in the name, and only then
do `412`, `Gold` or `Edge` mean a cabinet, a speaker or a mic position. A pack's name
(`Packs/Room`) and the configured library folder (`AUDIO IR Space`) do not set a type, though
a folder named after a cabinet IR maker does. Short vendor codes must be upper case, so
`Art Museum` is not `ART`, and an amp brand on a place (`Orange County Arena`) is dropped.
Knob settings are never read from IR names.

NAM names outside the structured grammar get the same care. A brand can sit anywhere, such
as `Vintage Brand Plexi`. A name that matches no known unit falls back to its model family
(`Brand JCM800`). Setting labels tied to one source's gear, such as a channel called
`Vintage` on a Mesa Rectifier, require the matching device.

Explicit role folders also support names outside the dictionary:
`Creators/My Studio`, `Vendors/My Brand`, `Brands/My Brand`, `Models/My Amp`,
`Packs/My Pack` and `Collections/My Collection`. Packs and collections keep their
own provenance tag rather than claiming to identify a capture creator.

The portable alias tables live in
[`FilenameHintVocabulary.h`](../NeuralAmpModeler/FilenameHintVocabulary.h).
Each rule maps an alias to a category and readable value; model aliases additionally
identify their device vendor. IR rules live in
[`scripts/ir-vocabulary.json`](../scripts/ir-vocabulary.json) because IR libraries have no
naming registry; its `gear` speakers and mics and `modelFamilies` also apply to NAM names.
A trailing `#` in a token covers its numbered variants. Add regression examples when
extending this vocabulary, including a name from outside your own library.
Hints are rebuilt from current rules when scanning or restoring the index.
Changes to inferred file types trigger a one-time rebuild of the index.

Update the shipped table from a canonical NAM Catalog registry with
`python scripts/generate-filename-vocabulary.py /path/to/name-registry.json`.
The generator includes current and legacy vendor/creator aliases, model names,
compact export codes and typed cabinet/mic tokens, merges the IR vocabulary, and skips
ambiguous model aliases and function words such as `Distortion`.
Search accepts the aliases as well as their expanded labels, including field searches
such as `creator:AMG`, `model:TB30` and `eq:BAL3`.
In structured filenames, Gain/Function comes from its own field: `Top Boost` in a
model name or `Boost` in the settings does not add another gain category.

For modules, captures, and IRs:

1. Select a result to hear it in the current slot.
2. Adjust the module below the browser while comparing.
3. Choose **Apply**, press Enter twice from search, or double-click to keep it.
4. Choose **Cancel** or press Escape to restore the original module and settings.

Each effect you audition keeps its temporary adjustments during that visit. Capture and IR changes retain comparable gain settings. Closing the plugin window also cancels an unapplied audition.

Use **Open file...** for a capture, IR, or preset outside your library. This does not add its folder as a permanent source.

## Stars & custom `#tags`

Click the star left of a result—or the star button in the module editor header—to mark it: empty outline, yellow, orange, red, then empty again. Modules, NAM captures, IR files and rig presets all have stars.

Turn on **Starred** above the results to list only starred items. Search and the folder column still apply. The browser opens with the filter off, so the current module or file stays selected. A star you clear while the filter is on keeps its row until the list next changes, so you can cycle it back.

Add your own **`#tags`** in the Details pane via **+ Tag** (up to 16 tags per item). Click any `#tag` pill to filter by it, click its `x` to remove it, or search directly with `#tag`, `-#tag`, or `tag:name`. Your most-used `#tags` also appear as quick filter chips beside the search box.

Stars and custom `#tags` are your own notes, not part of a rig or DAW project. They never change what you hear, and other people opening your rigs see their own stars and tags. What a star or tag follows depends on what it marks:

- **NAM captures and IR files** are recognised by their content. Moving or renaming a file keeps its star, and identical copies in different folders share one star. Editing or re-exporting the file makes it a different capture, without a star.
- **Rig presets** are recognised by file name and folder, because saving a preset changes its content. Renaming or moving a preset loses its star.
- **Modules** keep their star across releases.

Stars are saved in `favorites.json` in your first preset folder, the one **Save as** opens in. If you sync or back up your preset folder, your stars come along, and they work on another computer. Without a preset folder, NAM Grid keeps the file in its settings folder instead. Changing the first preset folder starts from that folder's own `favorites.json`; move the file along to keep your stars.

## Search

Search is focused whenever the browser opens, including **+ Add module**, so you can start typing immediately. Search matches filenames, paths, preset names, available NAM metadata and inferred filename/folder tags. All ordinary words must match; common Latin accents are ignored, so `grun` finds `Grün`.

| Example | Finds |
| --- | --- |
| `clean combo` | Items containing both words |
| `"silver clean" -bright` | That phrase, excluding `bright` |
| `maker:brand model:combo-30` | Matching capture maker and model |
| `creator:maker eq:balanced` | Expanded capture creator and EQ hints |
| `speaker:12-inch` | Detected speaker labels in NAM or IR filenames |
| `category:hall` | IRs detected as halls; also `cabinet`, `acoustic`, `plate`, `spring` |
| `mic/cab:"4x12 cabinet" mic/cab:md421` | Cabinet size and microphone in IR filenames |
| `path:"amp heads" -name:test` | A folder phrase, excluding test filenames |

Use `name:` for filenames, `gear:` for capture type, and `#tag` / `-#tag` / `tag:` for your custom tags. One-click **filter chips** beside the search field toggle common gain, gear, EQ, IR category, and top `#tag` filters without typing.

The **Sort** dropdown orders results by **Relevance** (exact and leading filename matches first), **Name** (alphabetical), **Gain: clean to high / high to clean** (NAM captures, ranked by measured `-30 dBFS` THD%), or **Length: short to long / long to short** (IR files, ranked by 95% energy decay). Choosing a Gain or Length sort automatically analyzes any uncached files in the background and places unanalyzed items at the bottom until ready.

`maker:` also matches inferred device vendors. Other tag fields include `vendor:`,
`gain:`, `channel:`, `chain:`, `mic/cab:`, `settings:`, `format:`, `platform:`,
`category:` and `collection:`.

**Ctrl/Cmd+F** focuses search. Use Up/Down, Page Up/Down, Home/End to move through results. Enter accepts a choice; while editing search, the first Enter finishes the edit and the second accepts. Escape first leaves search editing, then cancels the browser.

## Presets

The preset browser works the same way, except that selecting a rig does not audition it: your sound changes only when you choose **Load**, press Enter, or double-click. **Delete...** permanently removes the selected preset after confirmation. Saving is covered in [Rig presets](presets.md).

## Library folders

NAM captures, cabinet IRs and rig presets each have their own list of folders. Add or remove them in **Settings**; **Manage folders** in the browser opens the same page.

- Each folder is scanned only for its own file type: `.nam`, `.wav` or `.ngrid`, including subfolders. Add a mixed folder to more than one list if needed.
- **Open** shows a folder in Explorer or Finder. **Remove** stops scanning it without deleting anything.
- Use **Rescan all** (or **Rescan** in the browser) after adding, moving or renaming files. **Startup rescan** does this whenever NAM Grid starts. With it off, NAM Grid restores the saved index. A missing, invalid, empty or factory-only index still triggers a background rescan of all configured folders. Opening an empty or factory-only browser retries the scan, so files added later can be found. Missing folders and read failures leave the last good saved index intact.
- Missing or invalid files are reported; NAM Grid never silently substitutes another sound.

Until you choose your own folders, NAM Grid uses these in your Documents folder:

| Folder | Contains |
| --- | --- |
| `NAM Grid/NAM Captures` | A place for your own `.nam` files |
| `NAM Grid/IRs` | A place for your cabinet `.wav` files |
| `NAM Grid/Presets` | Your saved rig presets |

Your folder choices belong to you, not to a rig or DAW project, so loading a preset never replaces them. If you remove every folder from a list, NAM Grid remembers that and does not recreate the defaults.

## Excluding files with `.ignore`

Put a `.ignore` text file in a library folder or subfolder to hide files from scans, browsing, and previous/next navigation. Its patterns work like `.gitignore`. On Windows, `.ignore.txt` is accepted too. Rescan after editing it.

```gitignore
# Hide work folders and exports
Catalog/
_Export/

# Hide direct-input captures, except one
*DI.nam
!Keep DI.nam

# Hide only this top-level file
/notes.nam
```

- One pattern per line; blank lines and `#` comments are ignored.
- `*` matches within a name, `?` one character, and `**` any number of folders.
- A trailing `/` matches folders only. A leading or middle `/` anchors the rule to the `.ignore` folder.
- `!` re-includes a match from an earlier rule. Deeper `.ignore` files and later rules take priority.
- Matching ignores letter case. Escape a leading `#` or `!` with `\`.

Rules apply only inside the configured library folder containing the `.ignore` file. A file above that folder is not read.
