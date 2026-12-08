# Presets and the factory catalog

**Status:** implemented. The plugin ships with **125 factory presets**, 25 in
each of five categories, all strict true-stereo. User presets are stored by
category under `%APPDATA%\EchoMatrix\Presets`.

## 1. Categories

| Category | Character |
| --- | --- |
| **Delay** | Clean echoes, slapback, stereo/ping-pong, long trails, series/parallel and crossfeed networks. No tempo sync. |
| **Chorus** | Short modulated delays: slow/wide, fast/rotary, deep/vibrato, multi-voice ensemble, flanged/comb textures. |
| **Rhythmic** | Host-tempo-synced patterns: straight, dotted, triplet, polyrhythm, multi-tap, staccato. |
| **SpecialFX** | Long feedback networks, metallic combs, doppler motion, chaotic-but-bounded textures, spatial movement. |
| **All Six** | Structural patches that use all six delays in an audible path, with both stereo inputs and outputs active. |

`Uncategorised` is an internal fallback for legacy user presets that have no
`category` attribute and are not inside a category folder. It is not one of the
five catalog categories.

## 2. Storage

### Factory presets

The factory catalog is embedded in the plugin as XML strings in:

```text
EchoMatrix/EchoMatrixFactoryPresets.h
```

The readable source files live in the repository:

```text
presets/Delay/*.echomatrix.xml
presets/Chorus/*.echomatrix.xml
presets/Rhythmic/*.echomatrix.xml
presets/SpecialFX/*.echomatrix.xml
presets/All Six/*.echomatrix.xml
```

Factory presets are read-only and always available; they do not depend on
installed files or VST3 bundle-resource paths. They are parsed by the same code
as user presets.

### User presets

New user presets are saved into a category folder:

```text
%APPDATA%\EchoMatrix\Presets\Delay\*.echomatrix.xml
%APPDATA%\EchoMatrix\Presets\Chorus\*.echomatrix.xml
%APPDATA%\EchoMatrix\Presets\Rhythmic\*.echomatrix.xml
%APPDATA%\EchoMatrix\Presets\SpecialFX\*.echomatrix.xml
%APPDATA%\EchoMatrix\Presets\All Six\*.echomatrix.xml
```

On Windows this is typically:

```text
C:\Users\<user>\AppData\Roaming\EchoMatrix\Presets
```

The whole `Presets` tree is scanned recursively. Legacy presets in the root
folder still load and appear under `Uncategorised`.

Templates remain separate:

```text
%APPDATA%\EchoMatrix\Templates\*.echomatrix-template.xml
```

The factory presets are **not** automatically added to the Templates menu; the
template menu keeps a small curated set so it does not grow to 125 entries.

## 3. XML schema

```xml
<EchoMatrixPreset name="Dotted Stereo" version="2" category="Delay">
  <PARAM id="/EchoMatrix/Delays/Delay_Time/DT_U0" value="375.0"/>
  <!-- sparse or complete parameter list -->
  <SYNC unit="0" enabled="1" division="7"/>
  <!-- one SYNC element per delay when sync is used -->
</EchoMatrixPreset>
```

- `category` is one of `Delay`, `Chorus`, `Rhythmic`, `SpecialFX`, `All Six`.
- `version` is written as `2`; version 1 files load unchanged.
- Factory XML may be sparse because loading resets the DSP UI first.
- User presets written by the plugin contain all 90 parameter values.
- A missing `SYNC` block means sync is off.
- `seed` is optional and is written for random patches.

The loader accepts legacy files without a category. It first tries the parent
folder name, then falls back to `Uncategorised`.

## 4. Category UI

The top bar has:

```text
Preset | Category [All/Delay/Chorus/Rhythmic/SpecialFX/All Six/Uncategorised] | Preset list | name | Save ...
```

- The preset list is filtered by category.
- With `All`, the list is grouped by category headings.
- Factory and user presets share one list per category, sorted by name
  (case-insensitive). In the top-bar list, user presets are marked with a
  trailing ` *`; the marker is display-only and is never part of the preset
  name. The Morph panel's Preset A/B combos are plain catalog lists (factory
  block, then user block) without the marker.
- `Init` is always available at the top and loads a basic stereo delay
  (250/300 ms lines with feedback and dry paths). The processor applies it at
  construction when no host state is restored, so it is effective without
  opening the editor.
- With no preset assigned on first open, the first list entry (`Init`) is loaded
  as the default.
- The preset name is stored in the plugin state, so it is restored when the
  editor is closed and reopened or when the host reloads the session.
- **Save** always opens a small dark dialog showing the name (editable) and a
  category selector (Delay, Chorus, Rhythmic, SpecialFX, All Six), with
  **Save** and **Cancel** buttons. Enter saves, Escape cancels. The name
  defaults to the current preset name (or `User Preset`); the category defaults
  to the active filter, else the loaded preset's category, else Delay. The top
  bar has no separate name text box: the preset combo is the only name display,
  and renaming happens in this dialog.
- **Cancel** (or the dialog close button) aborts the save and leaves the
  library untouched.
- Selecting a category and expanding the preset list shows only that category's
  factory and user presets.

### Morphing

The inspector's **Morph** panel picks two presets (A and B) from the full
catalog, regardless of the top-bar category filter, and blends them with one
0-100 % slider. This is an editor feature, not a preset format change:

- A morphed patch is saved as an ordinary v2 preset containing all 90
  parameters and the sync states of the blend; no `<MORPH>` element is written
  and no additional fields are added.
- Sync states cannot be interpolated, so they follow the nearer endpoint
  (A below 50 %, B above).
- A and B are not stored in the XML or the host session; only the resulting
  values are. Reopening the editor shows the blended patch with the morph panel
  closed.
- A catalogue preset remains a valid morph endpoint; user presets are resolved
  from their XML, so editing a preset file changes the next morph that uses it.

## 5. Strict stereo contract

Every catalog preset must pass all of these checks:

1. Both `U6` (left) and `U7` (right) output columns receive meaningful gain.
2. Both `U6` and `U7` input rows feed something.
3. At least two delay units are active.
4. The active delays are not parameter-identical; left and right use different
   times, modulation, waveform, or routing.
5. The left and right output gain vectors are not identical.
6. At least one input → delay → output path exists.
7. The 6 × 6 feedback submatrix has column sums at or below 0.85.
8. Every destination column has a gain sum at or below 1.0.
9. All parameter values are inside their documented ranges.
10. Rhythmic presets carry at least one tempo-sync state.
11. **All Six** presets use all six delays, each reachable from an input,
    able to reach an output, and carrying nonzero incoming and outgoing routing.

A single centered mono delay routed equally to both outputs is therefore not a
valid catalog preset. Names containing “Mono” are avoided.

Because the DSP has no filters, pitch shifting, saturation, or true reverb, the
catalog does not claim tape/plate/spring/shimmer emulation. Character comes from
delay time, modulation, feedback/routing, and stereo structure.

## 6. Catalog

### Delay (25)

Crossfeed Wash, Dotted Stereo, Echo Bounce, Four Tap Stereo, Half Note Echo
Wide, Long Cross, Long Feedback Echo, Long Trails Wide, Offset Eighths,
Parallel Echoes, Ping Pong Delay, Quarter Echo Wide, Series Echo, Short Room
Echo, Short Stereo Echo, Simple Stereo Delay, Slapback Stereo, Slow Drift Echo,
Soft Trails, Stereo Doubler, Tape-ish Drift, Three Tap Stereo, Velvet Trails,
Wandering Echo, Wide Repeat.

### Chorus (25)

Chorus Into Delay, Chorus Wide, Deep Swirl, Detune Drift, Fast Ensemble, Fast
Rotary, Fast Sparkle, Flanged Doubler, Gentle Widen, Quad Ensemble, Rotary
Gentle, Rotary Swirl, Slow Dimension, Slow Ensemble, Slow Sweep, Stereo
Ensemble, Stereo Flanger, Stereo Vibrato, Subtle Widen, Tape Chorus, Thick
Chorus, Triple Drift, Wide Chorus, Wide Ensemble, Wide Halo.

### Rhythmic (25)

1/16 Cascade, 1/32 Flutter, 1/4 Cascade, 16th Ping-Pong, 1/8 Cascade, 1/8
Ping-Pong, 1 Bar Trail, 5-Tap Rhythm, 6-Tap Pattern, Cross Rhythm 3:4, Dotted
3-Tap Wide, Dotted 4-Tap, Dotted Echo, Dotted Triplets, Half Note Wide, Offbeat
Eighths, Polyrhythm 2:3, Polyrhythm 3:5, Quarter Bounce, Staccato 16th,
Staggered 16ths, Swing Eighths, Triplet 4-Tap, Triplet Cascade, Triplet
Ping-Pong.

### SpecialFX (25)

Broken Machine, Broken Radio, Celestial, Deep Space, Doppler Drift, Drone
Machine, Elastic Space, Endless Cloud, Event Horizon, Falling Stars, Fast Chaos,
Ghost Taps, Infinite Cloud, Infinite Regression, Metal Comb, Orbit, Phase Web,
Pulse Field, Resonant Web, Rubber Room, Slow Motion, Stereo Mirage, Stereo
Tunnel, Stereo Wormhole, Warped Echo.

### All Six (25)

Six Stage Cascade, Six Stage Reverse, Six Tap 16ths, Six Tap Ambient, Six Tap
Comb, Six Tap Cross Web, Six Tap Doppler, Six Tap Dotted, Six Tap Drift, Six Tap
Event Horizon, Six Tap Feedback Web, Six Tap Infinite, Six Tap Long, Six Tap
Metal, Six Tap Ping-Pong, Six Tap Polyrhythm, Six Tap Ring, Six Tap Short, Six
Tap Stereo, Six Tap Triplets, Six Tap Warp, Six Tap Wide, Six Voice Chorus, Six
Voice Fast Chorus, Six Voice Slow Chorus.

## 7. Generating and validating

The authoring tool is:

```text
scripts/generate-presets.py
```

It is dependency-free Python 3. It builds the catalog from recipe definitions,
validates every preset, writes the XML files, and embeds them into
`EchoMatrixFactoryPresets.h`.

```powershell
# Validate recipes and the existing XML files (when present)
python scripts/generate-presets.py --check

# Regenerate XML + embedded header + validation
python scripts/generate-presets.py

# Validate and re-embed edited XML files without regenerating from recipes
python scripts/generate-presets.py --embed-only
```

The validator reads `docs/parameters.csv` for IDs, ranges, and defaults. It
checks the 125 presets with 25 per category, parameter ranges, audibility,
feedback stability, headroom, stereo asymmetry, active-delay uniqueness, sync
indices, and the All Six “all six delays in an audible path” rule. A failure
prints per-preset diagnostics and exits non-zero.

Do not hand-edit `EchoMatrixFactoryPresets.h`; it is generated. Edit the XML
files and run `--embed-only`, or edit the recipe definitions in the Python
script and regenerate.

## 8. Adding or changing a preset

1. Add or edit the XML under `presets/<Category>/`.
2. Keep the file name safe (`A-Za-z0-9_-` and spaces; spaces become `_` in the
   plugin's save path).
3. Keep the `category` attribute consistent with the folder.
4. Run `python scripts/generate-presets.py --check`.
5. Run `python scripts/generate-presets.py --embed-only` to refresh the header.
6. Rebuild and audition the preset.
7. Update this document and any counts in `README.md`/`AGENTS.md` if the catalog
   size changes.

If adding a new category, update:

- `EchoMatrixPresets::Category` and helpers in `EchoMatrixCustomEditor.h`,
- the category combo items and `selectedCategoryFilter()`,
- the validator category list and expected counts,
- this document and the README counts.

## 9. Testing checklist

- All 125 presets load from the category-filtered list.
- `Init` remains available.
- A legacy root-level user preset appears under `Uncategorised`.
- Saving with a selected category writes to the matching subfolder and sets
  `category` in the XML.
- Rhythmic presets show the expected sync division and BPM-derived delay time.
- All Six presets use all six delays and remain audible from both inputs.
- Both output channels are active and the image is audibly stereo.
- No preset is silent, runaway, or unexpectedly loud.
- Host session save/reload still restores values and sync.
