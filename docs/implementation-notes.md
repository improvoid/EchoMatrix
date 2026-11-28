# Implementation notes — custom editor, presets, VST3

**Status:** implemented and built. Release VST3 installed at:

```text
C:\Program Files\Common Files\VST3\ImprovOid\echomatrix.vst3
```

Validated with **pluginval 1.0.4 at strictness 10: SUCCESS**.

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
- Output Gain is always available.

### Matrix grid fallback

A **Matrix** tab contains an 8 × 8 grid of rotary controls:

- columns = source units, rows = destination units,
- `L`/`R` headers for U6/U7,
- exact numeric editing,
- synchronized with the cloud and host parameters,
- dark, readable styling.

### Preset manager

Top bar:

- preset combo,
- name field,
- **Save**, **Delete**, **Init**,
- **Show all**, **Reset View**,
- status message.

Factory presets:

- Init
- Simple Stereo Delay
- Ping Pong Delay
- Chorus Into Delay

User presets are XML files in:

```text
%APPDATA%\EchoMatrix\Presets\*.echomatrix.xml
```

The XML contains the preset name, a version, and every parameter path/value
pair. Loading resets to defaults and applies the stored values, then notifies
the host parameters. Randomly generated presets also store a `seed` attribute
so a happy accident can be reproduced.

Host session state still uses the original `JuceStateUI` path/value format, so
existing host sessions continue to work.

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

**Save Current as Template...** writes the current 89 parameters to:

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
- Presets and templates store `<SYNC unit="0" enabled="1" division="8"/>`.
  Files without these entries load with sync off.
- Undo snapshots include the sync state as well as the 89 parameter values.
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

## 2. Build fixes

The repository still expects JUCE at `C:\JUCE\modules`. On this machine:

- `C:\JUCE` was created as a directory junction to
  `C:\Projects_Audio\JUCE_6`.
- VS2019 Professional is installed with the **v142** toolset, so the existing
  VS2019 projects build without retargeting.
- `JUCE_VST3_CAN_REPLACE_VST2=0` was added to the VS2019 build definitions in
  `EchoMatrix.jucer` and the generated `.vcxproj` files. JUCE 6.0.8's bundled
  VST3 SDK does not include the VST2 compatibility header
  `pluginterfaces/vst2.x/vstfxstore.h`, and the JUCE VST3 wrapper includes it
  when this flag is enabled.

Build command:

```powershell
& 'C:\Program Files (x86)\Microsoft Visual Studio\2019\Professional\MSBuild\Current\Bin\MSBuild.exe' `
  .\EchoMatrix\Builds\VisualStudio2019\echomatrix.sln `
  /m /p:Configuration=Release /p:Platform=x64 /v:minimal
```

Outputs:

```text
EchoMatrix/Builds/VisualStudio2019/x64/Release/VST3/echomatrix.vst3
EchoMatrix/Builds/VisualStudio2019/x64/Release/Standalone Plugin/echomatrix.exe
```

The VST3 was copied to:

```text
C:\Program Files\Common Files\VST3\ImprovOid\echomatrix.vst3
```

The existing 2021 binary was renamed to `echomatrix.vst3.old` and the new
build copied to `echomatrix.vst3`. The old file is a backup and can be deleted
after closing any host that still has it loaded.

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
- finds a VST3-capable AudioPluginHost (the JUCE 6 build at
  `C:\Projects_Audio\JUCE_6\extras\AudioPluginHost\...` or a fallback),
- writes a filtergraph with the correct JUCE 6 VST3 UID (`e94b6a03`),
- launches the host.

Options: `-Standalone`, `-NoEditor`, `-HostPath`, `-VstPath`.

### pluginval

Downloaded pluginval 1.0.4 to a temp folder and ran:

```powershell
pluginval.exe --strictness-level 10 --validate `
  "C:\Program Files\Common Files\VST3\ImprovOid\echomatrix.vst3"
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
- Output gain knob reflects the default 0.9.
- **Templates** opens with Replace Patch, Keep Times, Keep Modulation, and
  Merge Routing submenus; all eight built-ins are listed.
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

## 4. Known limitations / follow-ups

- Preset **Delete** is immediate; there is no confirmation dialog.
- Factory presets are hard-coded; no host program list (`getNumPrograms()` is
  still 1).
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
- The build relies on the `C:\JUCE` junction on this machine and the VS2019
  v142 toolset. A portable build should use a modern JUCE/CMake project.
- The installer has not been rebuilt; only the VST3/standalone binaries were
  built and the VST3 was copied into the system folder.

## 5. Files changed

| File | Change |
| --- | --- |
| `EchoMatrix/EchoMatrixCustomEditor.h` | New custom editor, cloud, inspector, matrix grid, preset manager. |
| `EchoMatrix/FaustPluginProcessor.cpp` | Include the custom header; `createEditor()` returns the custom editor. |
| `EchoMatrix/EchoMatrix.jucer` | Added `JUCE_VST3_CAN_REPLACE_VST2=0` to VS2019 definitions. |
| `EchoMatrix/Builds/VisualStudio2019/*.vcxproj` | Added `JUCE_VST3_CAN_REPLACE_VST2=0`. |
| `scripts/start-test.ps1` | Generates a test filtergraph and launches AudioPluginHost with EchoMatrix active. |
| `Start-EchoMatrix-Test.cmd` | Double-clickable wrapper for the test script. |
| `README.md` | Link to the implementation notes, build status, and test launcher. |
| `docs/README.md` | Updated status and document index. |
| `docs/3d-gui-concept.md` | Status changed from concept to implemented v1. |
| `docs/future-custom-gui-presets.md` | Marked as design rationale; implementation status noted. |
| `docs/generated-juce-plugin.md` | Custom editor hook and preset manager notes. |
| `docs/build-and-vst3.md` | Current build status and fixes. |
| `docs/implementation-notes.md` | This file. |
