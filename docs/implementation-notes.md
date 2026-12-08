# Implementation notes — custom editor, presets, VST3

**Status:** implemented and built. Release VST3 installed at:

```text
%CommonProgramFiles%\VST3\ImprovOid\echomatrix.vst3
```

The current build adds an equal-power `Effect Mix` dry/wet crossfade, a master
Output Gain after it, and a basic stereo Init patch that the processor applies
without opening the editor. Validated with **pluginval 1.0.4 at strictness 10:
SUCCESS** on both the Release build and the installed copy. The Windows
installer was rebuilt on 2026-12-07 from the current Release VST3.

## 1. What was added

### Custom JUCE editor

New header:

```text
EchoMatrix/EchoMatrixCustomEditor.h
```

Included by the generated `FaustPluginProcessor.cpp` after
`FaustPlugInAudioProcessor` is declared. `createEditor()` now returns
`EchoMatrixCustomEditor` instead of the generic Faust editor:

```cpp
juce::AudioProcessorEditor* FaustPlugInAudioProcessor::createEditor()
{
    return new EchoMatrixCustomEditor (*this);
}
```

The generated generic editor class is still present but unused. The DSP, host
parameters, and host state code are untouched.

### 3D cloud view

Implemented as a 2.5D projection in `juce::Component::paint()`:

- 8 nodes: `U0..U5` delays; `U6`/`U7` are rendered and labelled `L`/`R`
  (fixed-size port nodes).
- 64 directed edges, including self-loops.
- Node radius = delay time (log-scale, minimum radius).
- Edge thickness + opacity = matrix gain.
- Zero gains: dashed 1 px lines.
- All 64 links are shown by default; **Show all** is checked at startup and
  can be turned off to hide zero-gain links (except the selected node's).
- Path-based reachability colours:
  - active (cyan), input-only (blue), output-only (amber), isolated (grey).
- Self-loops are clickable dashed/solid rings around the node. They carry no
  arrowhead: the ring itself reads as the feedback path.
- One larger arrowhead at the destination end of every non-self link shows the
  signal-flow direction. Zero-gain links are dashed but still show their
  destination arrow; selected/incident links get a larger arrow.
- Opposite-direction gains (`Ui→Uj` and `Uj→Ui`) are drawn as two separate
  curves, one on each side of the straight line. Each curve has exactly one
  arrowhead at its own destination.
- Selecting a delay can highlight its **Inputs** (links feeding the delay,
  mint green) and **Outputs** (links leaving the delay, orange) independently
  via two inspector checkboxes. Both are enabled by default.
- The selected link highlights yellow, with its endpoint nodes outlined.
- Click-hold a connection and drag vertically to change its gain directly:
  up increases, down decreases, clamped to 0..1. A click without movement
  only selects the connection. The inspector gain knob remains available for
  fine editing.
- `U6`/`U7` are displayed as `L`/`R` in the cloud, tooltips, inspector, and
  matrix grid headers; the underlying host parameter paths remain unchanged.
- Modulation is shown as a subtle pulsing halo.
- Hover shows node/edge details.
- Camera: drag to orbit, wheel to zoom, double-click a node to fly to it,
  **Reset View** to return. Orbiting preserves the current selection; a click
  without drag on empty space deselects.
- All links are visible by default. Selecting a node highlights its links and
  dims unrelated links; turning **Show all** off hides zero-gain links instead
  of dimming them.

### Inspector

Docked on the right:

- Delay node: Delay Time, Mod Freq, Mod Depth, Mod Wave knobs, base delay,
  effective modulation range, reachability status, and Reset.
- Connection: source/destination and a gain knob, plus Reset.
- Port nodes: left/right stereo port information.
- Effect Mix and Output Gain are always available.

### Matrix grid fallback

A **Matrix** tab contains an 8 × 8 grid of rotary controls:

- columns = source units, rows = destination units,
- `L`/`R` headers for U6/U7,
- exact numeric editing,
- synchronized with the cloud and host parameters,
- dark, readable styling.

### Preset manager

Top bar:

- category filter (`All`, `Delay`, `Chorus`, `Rhythmic`, `SpecialFX`,
  `Uncategorised`),
- preset combo, grouped by category with section headings; in the top bar the
  factory and user presets are interleaved in name order with user presets
  flagged by a trailing ` *` (display only). The Morph combos list the plain
  catalog without the marker,
- preset combo (wide, shows the current preset/user `*` marker),
- **Save**, **Delete**, **Init**,
- **Show all**, **Reset View**,
- status message.

The **Init** entry loads a basic stereo delay: two delay lines (250/300 ms),
feedback on each, input and output routing, and dry paths through the matrix.
The processor applies the same patch at construction when no host state is
restored, so it is effective without opening the editor.

Factory presets:

- 125 built-in presets, 25 each in **Delay**, **Chorus**, **Rhythmic**,
  **SpecialFX**, and **All Six**,
- all strict true-stereo: both input channels used, both output channels fed,
  at least two non-identical delay settings, and non-identical left/right output
  routing,
- stored as readable XML under `presets/<Category>/` and embedded into
  `EchoMatrix/EchoMatrixFactoryPresets.h`,
- parsed through the same XML path as user presets; Rhythmic presets carry
  host-tempo sync states.

User presets are XML files in category folders:

```text
%APPDATA%\EchoMatrix\Presets\<Category>\*.echomatrix.xml
```

The whole preset tree is scanned recursively. Legacy root-level presets still
load and appear under `Uncategorised`. **Save** opens a dialog where the name
and category can be chosen (Enter saves, Escape or Cancel aborts) before the
file is written to `%APPDATA%\EchoMatrix\Presets\<Category>\`.

The XML contains the preset name, version 2, category, every active parameter
path/value pair, and optional `SYNC` elements. Loading resets to defaults and
applies the stored values, then notifies the host parameters. Randomly generated
presets also store a `seed` attribute so a happy accident can be reproduced.

Host session state still uses the original `JuceStateUI` path/value format, so
existing host sessions continue to work.

### Preset morph

The inspector's **Morph** toggle replaces the per-node controls with a preset
blend panel:

```text
Preset A [ catalog combo ]
Preset B [ catalog combo ]   (enabled once A is chosen)
A ●──────────────────────○ B  (0-100 %, enabled once A and B are set)
A 58% / B 42%                 [ Swap A/B ]
```

- Choosing **Preset A** loads that preset through the normal load path (reset,
  stored values, sync, undo entry) and captures all 90 parameter values plus the
  six sync states from the live zones.
- Choosing **Preset B** resolves the preset offline: the Faust defaults read
  from the host parameters (`getDefaultValue` denormalised through the
  parameter's range) overlaid with the preset's stored `PARAM` values, plus its
  `SYNC` states (or `basicStereoDelay()` for `Init`). B is never loaded, so the
  sound stays at A until the slider moves.
- Moving the slider writes `a + (b - a) * t` for every parameter, applies the
  nearer endpoint's sync states, and recomputes tempo-locked delay times. The
  blend is coalesced to the 30 Hz editor timer; one undo snapshot is pushed per
  drag.
- All gains are non-negative, so a linear blend of two column-sum-bounded
  matrices stays bounded; morphing cannot make feedback unstable.
- Turning **Morph** off hides the panel, clears the endpoints and leaves the
  blended values active. **Save** then writes them as an ordinary user preset;
  the stored preset name becomes `<A> x <B>` on the first blend so A is not
  overwritten. Loading a preset from the main bar, Init, templates, the
  randomizer, or undo exits morph mode first.
- If an endpoint preset is deleted or renamed, the list refresh clears or
  remaps it and disables the slider.

The morph control is intentionally not a host parameter: it cannot be
automated, and the endpoint selection is not stored in the session (the blended
values are). Sync states switch at the 50 % point rather than interpolating.

### Patch tools toolbar

A second toolbar sits under the preset bar:

- **Templates** — structural patches (see below).
- **Random** — constrained random patch generation.
- **Copy** / **Paste** — copy a delay's four settings and its routing.
- **Add Tap** — duplicate the selected delay into the next free unit, multiply
  its time by 1.5, scale the copied routing by 0.8, and normalise.
- **Undo** — one-level-at-a-time history, up to 32 patches.
- **Times** / **Route** / **Mod** locks — preserve a section when generating a
  new random patch.

### Templates

Templates are partial structural patches, separate from presets. The built-ins
are:

- Simple Stereo Delay
- Ping Pong Delay
- Chorus Into Delay
- 4-Tap Rhythmic
- Series 3 Delays
- Parallel 4 Taps
- Cross Feedback
- Sparse Network

The **Templates** menu offers four apply modes:

- **Replace Patch** — reset to defaults and apply the template.
- **Keep Times** — apply the template but restore the current `DT` values.
- **Keep Modulation** — apply the template but restore `MF`/`MD`/`MW`.
- **Merge Routing** — add only the template's non-zero matrix gains to the
  current patch, then normalise.

**Save Current as Template...** writes the current 90 parameters to:

```text
%APPDATA%\EchoMatrix\Templates\*.echomatrix-template.xml
```

### Copy/paste and matrix tools

Right-click a delay node in the cloud for:

- copy settings, or settings plus incoming/outgoing routing,
- paste settings into the selected unit,
- duplicate the delay into the next free unit,
- add a tap with a longer time,
- reset the delay.

Right-click a matrix cell for:

- copy/paste row or column,
- clear row, column, or the whole matrix,
- normalise the matrix.

`Ctrl+C`, `Ctrl+V`, and `Ctrl+Z` work for the selected delay.

### Random patch generator

The randomizer picks a topology first, then fills in values. It never
randomises 64 independent gains. Topologies are parallel, ping-pong, series,
chorus-into-delay, and cross-network. Delay times come from tempo divisions at
the current host BPM (fallback 120 BPM), with longer ratios for series and
short times for chorus.

Generated patches are constrained:

- at least one input -> delay -> output path,
- no more than six active delays,
- delay times 20..2000 ms (5..25 ms for chorus),
- modulation depth 0..0.30 for short delays and 0..0.10 for long delays,
- feedback row sums at or below 0.85, which bounds the loop's spectral radius,
- each delay-input and output column normalised to 1.0.

Modes:

- **New Random Patch** — new topology, times, modulation, and routing.
- **Variation of Current** — jitter the current times and gains, flip one or
  two edges, and re-normalise.
- **Randomize Routing / Times / Modulation** — change only that section.
- **Repeat Last Random** — reproduce the last seed.
- **New Random Preset (save)** — generate and save with a seed-based name.

When a section is locked, **New Random Patch** copies that section from the
current patch instead of randomising it. Requesting a locked section directly
shows a status message instead.

### Host tempo sync

Each delay has an independent **Sync** toggle and note-division selector in the
inspector:

- divisions: 1/32, 1/16T, 1/16, 1/8T, 1/16D, 1/8, 1/4T, 1/8D, 1/4, 1/2T,
  1/4D, 1/2, 1/2D, 1 bar (4/4),
- the `DT` knob is disabled while sync is on and displays the computed time,
- the inspector shows the host BPM (or `120.0 (default)` when the host has no
  playhead) and the computed milliseconds,
- results are clamped to 0.1..2000 ms and marked `(clamped)` when a division
  exceeds the delay range.

Sync is not a DSP change. `DT_Ux` remains the real millisecond parameter:

- `FaustPlugInAudioProcessor::process()` caches the host BPM from
  `getPlayHead()->getCurrentPosition()`.
- The processor's existing 25 Hz timer writes the computed time into `DT_Ux`.
  This means sync follows tempo changes even when the editor is closed.
- The DSP's existing delay-time smoothing handles the transition.

Persistence:

- Host sessions append six pseudo parameter paths to the existing state stream,
  e.g. `/EchoMatrix/Sync/State_U0`. `JuceStateUI` ignores unknown paths, so old
  sessions load unchanged.
- The current preset name is appended after an empty-path terminator as
  `EchoMatrixPreset` + name. Older readers stop at the terminator; the custom
  editor restores the name when the GUI or host session is reopened.
- Presets and templates store `<SYNC unit="0" enabled="1" division="8"/>`.
  Files without these entries load with sync off.
- Undo snapshots include the sync state as well as the 90 parameter values.
- Copy/paste and Add Tap carry sync state. Add Tap advances a synced delay to
  the next longer division instead of multiplying its time by 1.5.
- The randomizer's new-patch and randomize-times modes turn sync off so the new
  times take effect; variation, routing, and modulation keep existing sync
  states.

### Parameter binding

All edits use the existing Faust zones and host parameters:

- direct zone write for immediate DSP update,
- `fParameterUI.updateAllZones()` to notify host parameters,
- 30 Hz UI timer to reflect host automation back into the cloud, inspector,
  and matrix grid.

### Output stage and Init patch

- `Effect Mix` is a global, post-matrix equal-power dry/wet control. It is the
  90th host parameter and defaults to `1.0` (fully wet).
- `Output Gain` is applied after the crossfade, so it is a true master gain.
  Its range is 0..2.0.
- The Init patch is a basic stereo delay: `U0`/`U1` at 250/300 ms, per-delay
  feedback, input/output routing, and dry paths through the matrix.
- `FaustPlugInAudioProcessor` applies the Init patch during construction when no
  host state has been restored and sets the preset name to `Init`. It therefore
  works with the editor closed.
- The editor restores the stored preset name and selects the matching list entry
  without re-applying the patch.

## 2. Build setup

The project builds without a machine-specific JUCE path:

- `<repo>/JUCE` is a local link/copy of the JUCE SDK (ignored by git).
- `scripts/setup-juce.ps1` finds JUCE through `JUCE_DIR` or common locations
  and creates the link.
- `scripts/build.ps1` resolves MSBuild and Projucer at runtime, optionally
  regenerates the project, and builds the VS2019 solution with the `v143`
  toolset.
- ASIO is disabled (`JUCE_ASIO=0`), so an ASIO SDK is not required. Re-enable
  it by installing the SDK and pointing the Projucer `headerPath` at it.
- `JUCE_VST3_CAN_REPLACE_VST2=0` remains set because the bundled VST3 SDK does
  not include the VST2 compatibility header.

Build command:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Clean
```

Outputs:

```text
EchoMatrix/Builds/VisualStudio2019/x64/Release/VST3/echomatrix.vst3
EchoMatrix/Builds/VisualStudio2019/x64/Release/Standalone Plugin/echomatrix.exe
```

The VST3 can be copied to:

```text
%CommonProgramFiles%\VST3\ImprovOid\echomatrix.vst3
```

## 3. Testing performed

### One-command test environment

`Start-EchoMatrix-Test.cmd` (or `scripts/start-test.ps1`) launches a JUCE
AudioPluginHost with a generated `.filtergraph`:

```text
Audio Input -> EchoMatrix VST3 -> Audio Output
```

The EchoMatrix editor is opened automatically. The graph is written to
`%TEMP%\EchoMatrix-test.filtergraph`.

The script:

- finds the newest EchoMatrix VST3 (installed or Release/Debug build),
- finds a VST3-capable AudioPluginHost in the resolved JUCE SDK, the repo
  `Install` folder, or `JUCE_AUDIOPLUGINHOST`,
- computes the JUCE 8 VST3 class UID from the bundle's `moduleinfo.json`
  (JUCE 6 hosts need `-VstUid e94b6a03`),
- launches the host.

Options: `-Standalone`, `-NoEditor`, `-HostPath`, `-VstPath`, `-VstUid`.

### pluginval

pluginval 1.0.4 is installed at:

```text
%LOCALAPPDATA%\Programs\pluginval\pluginval.exe
```

It is also on the user PATH. The current Release build and the installed system copy were validated with:

```powershell
pluginval.exe --strictness-level 10 --validate `
  "$env:CommonProgramFiles\VST3\ImprovOid\echomatrix.vst3"
```

Result: **SUCCESS**. Tests included:

- scan / cold open / warm open,
- plugin info, programs, editor, editor-while-processing,
- audio processing at 44.1 / 48 / 96 kHz and block sizes 64..1024,
- non-releasing audio processing,
- plugin state and state restoration,
- automation, editor automation, parameters, parameter thread safety,
- background thread state,
- bus layout and bus enable/disable,
- fuzz parameters.

### Standalone editor checks

The standalone build was launched and visually checked:

- Cloud renders 8 nodes and all 64 dashed zero edges by default.
- Clicking a delay selects it and shows the four delay knobs.
- With Delay U0 selected, **Inputs** highlights incoming links mint and
  **Outputs** highlights outgoing links orange; either can be toggled off.
- `U6`/`U7` appear as `L`/`R` in the cloud, inspector, tooltips, and matrix
  headers.
- Click-hold drag on a connection changes its gain: up increases, down
  decreases, and the edge thickness updates live.
- Factory presets load: Simple Stereo Delay and Ping Pong Delay produce the
  expected active nodes, edges, self-loop rings, and status colours.
- Saving creates an XML preset in `%APPDATA%\EchoMatrix\Presets`.
- Loading the saved user preset restores the values.
- Matrix tab shows the 8 × 8 grid with the expected values.
- Effect Mix reflects the default 1.0 and Output Gain the default 0.9.
- **Templates** opens with Replace Patch, Keep Times, Keep Modulation, and
  Merge Routing submenus; All Six built-ins are listed.
- **4-Tap Rhythmic** (Replace Patch) activates U0..U3 with the expected taps,
  self-loop rings, and output routing.
- **Random > New Random Patch** produces a sparse, active cloud with a
  generated name and an enabled Undo button.
- A 10,000-seed Python model of the topology generator found no inaudible or
  unstable results: every patch had an input -> delay -> output path, feedback
  rows stayed at or below 0.85, and every delay/output column stayed at or
  below 1.0.
- With U0 selected, **Add Tap** creates U4 at 562.5 ms from U0's 375 ms and
  copies its input/output routing. The inspector follows the new tap.
- **Copy**, **Paste**, and **Add Tap** enable only when a delay is selected;
  **Paste** additionally requires a copied delay.
- Selecting U0 shows the **Sync** panel. Enabling sync at 120 BPM with the
  `1/4` division sets `DT U0` to 500.0 ms and disables the DT knob.
- Choosing `1/2T` updates `DT U0` to 666.7 ms, matching the division table.
- Saving a synced patch writes the six `<SYNC>` elements; loading it restores
  the toggle, division, and computed time.
- pluginval's plugin-state, state-restoration, and background-thread state
  tests still pass with the appended sync metadata.

### Factory preset catalog

- `scripts/generate-presets.py --check` validates 125 presets: 25 per category,
  string IDs/ranges, audibility, feedback/headroom limits, strict stereo
  asymmetry, active-delay uniqueness, and sync indices.
- The standalone editor opens with `All` selected and the preset menu grouped by
  `Delay`, `Chorus`, `Rhythmic`, `SpecialFX`, and `Uncategorised`.
- Selecting the `Chorus` category shows exactly the 25 Chorus presets plus Init.
- Selecting `All Six` shows exactly the 25 All Six presets plus Init; loading
  `Six Tap Stereo` reports “Loaded factory preset”.
- The validator rejects All Six presets that do not use every delay in an
  audible path.
- Loading `1/8 Ping-Pong` reports “Loaded factory preset”, selects the synced
  delay, and shows `1/8 = 250.0 ms` at 120 BPM.
- Saving with `Chorus` selected writes
  `%APPDATA%\EchoMatrix\Presets\Chorus\<name>.echomatrix.xml` with
  `version="2"` and `category="Chorus"`.
- The existing root-level `Random_Ping-Pong_4-Tap.echomatrix.xml` still appears
  under `Uncategorised`.
- The Release VST3 and standalone rebuild cleanly with the embedded catalog.

## 4. Known limitations / follow-ups

- Preset **Delete** is immediate; there is no confirmation dialog.
- The 125 factory presets are embedded in the plugin; there is no host program
  list (`getNumPrograms()` is still 1).
- A pre-category user preset in the root preset folder remains
  `Uncategorised` until moved into a category folder or given a `category`
  attribute.
- Preset `version` 2 is written but there is no enforced migration path yet.
- Camera, selection, and "Show all" are not stored in preset files or host
  state. Camera resets on preset load.
- Edge dragging is vertical only; use the inspector or Matrix grid for precise
  numeric entry.
- The cloud is 2.5D; there is no true depth buffer or 3D lighting.
- Dense zero-edge views are busy by design; selected-node dimming is the
  primary readability tool.
- Tail length is still reported as 0; long feedback tails can be cut by hosts.
- The delay clipboard is internal to one editor instance; it is not on the
  system clipboard and does not cross plugin instances.
- Sync requires host BPM from the playhead. When the host does not provide it,
  the plugin falls back to 120 BPM and the editor labels it `(default)`.
- Synced delays override host automation of `DT_Ux`; automate the division or
  turn sync off if the host lane must control the delay time directly.
- `1 bar` assumes 4/4; the host time signature is not queried.
- Tempo-sync updates run on the processor's 25 Hz timer, not per sample. The
  resulting delay-time changes are smoothed by the DSP.
- **Keep Times** can leave a newly activated delay at 0 ms. The matrix is still
  correct; raise that delay's time if a template needs a longer tap.
- Matrix row/column paste copies gains exactly. If the result feeds back too
  strongly, use **Normalise Matrix** or Undo.
- Undo covers templates, random generation, paste/add-tap, matrix tools, reset,
  and preset loads, but not each individual knob movement.
- The custom editor is included from the generated C++ file. Regenerating
  `FaustPluginProcessor.cpp` requires re-adding the include and the
  `createEditor()` change.
- The project targets the VS2022 `v143` toolset. On a machine with only
  VS2019, install the v142 toolset and set `toolset="v142"` in the `.jucer`, or
  pass `-PlatformToolset v142` to `scripts/build.ps1`.
- The Windows installer was rebuilt on 2026-12-07 from the current Release
  VST3 with Inno Setup 6.7.3 (`EchoMatrixSetupDeps.iss`), and the
  `Install/Win10` copies were refreshed. See `docs/build-and-vst3.md` section 7.

## 5. Files changed

| File | Change |
| --- | --- |
| `EchoMatrix/EchoMatrixCustomEditor.h` | New custom editor, cloud, inspector, matrix grid, preset manager; category filter, XML parser, strict-stereo catalog loading. |
| `EchoMatrix/EchoMatrixFactoryPresets.h` | Generated embedded XML for the 125 factory presets. |
| `presets/` | 125 source preset XML files, 25 per category. |
| `scripts/generate-presets.py` | Catalog authoring, validation, and embedded-header generation. |
| `docs/presets.md` | Catalog, schema, storage, stereo contract, and generation workflow. |
| `EchoMatrix/FaustPluginProcessor.cpp` | Include the custom header; `createEditor()` returns the custom editor. |
| `EchoMatrix/EchoMatrix.jucer` | Relative `../JUCE/modules` paths, v143 toolset, ASIO disabled, `JUCE_VST3_CAN_REPLACE_VST2=0`. |
| `EchoMatrix/Builds/**` | Regenerated with Projucer 8; no absolute drive paths. |
| `EchoMatrix/Builds/InnoSetup/*.iss` | Relative source/output paths instead of absolute paths. |
| `scripts/common.ps1` | Discovers JUCE, MSBuild, and Projucer without hard-coded drives. |
| `scripts/setup-juce.ps1` | Creates the local `JUCE` link from `JUCE_DIR` or a discovered SDK. |
| `scripts/build.ps1` | Portable Release/Debug build wrapper. |
| `scripts/start-test.ps1` | Generates a test filtergraph, computes the JUCE 8 UID, and launches a suitable host. |
| `Start-EchoMatrix-Test.cmd` | Double-clickable wrapper for the test script. |
| `README.md` | Link to the implementation notes, build status, and test launcher. |
| `docs/README.md` | Updated status and document index. |
| `docs/3d-gui-concept.md` | Status changed from concept to implemented v1. |
| `docs/future-custom-gui-presets.md` | Marked as design rationale; implementation status noted. |
| `docs/generated-juce-plugin.md` | Custom editor hook and preset manager notes. |
| `docs/build-and-vst3.md` | Current build status and fixes. |
| `docs/implementation-notes.md` | This file. |
