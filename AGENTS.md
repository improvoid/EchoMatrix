# AGENTS.md — EchoMatrix startup guide

> Read this first when starting a new session on this repository. It is the
> short, operational briefing; the `docs/` folder contains the deep reference.
>
> Last reviewed: 2026-12-07 · branch `main` · plugin version `2.00`.

---

## 0. Startup checklist

1. Run `git status --short` and skim `git diff` before editing. The tree was clean
   at the last review; never assume that a clean checkout means a task is done,
   and never discard user changes.
2. Read this file, then `docs/README.md`. Open the one or two topic documents
   that match the task (DSP, generated wrapper, GUI, build).
3. Decide which layer the change belongs to:
   - `EchoMatrix.dsp` — the DSP algorithm and UI parameter declarations;
   - `EchoMatrix/FaustPluginProcessor.cpp` — generated Faust + JUCE wrapper,
     plus a few hand-written hooks;
   - `EchoMatrix/EchoMatrixCustomEditor.h` — the entire custom editor, presets,
     templates, randomizer, and cloud/matrix UI;
   - `EchoMatrix/EchoMatrixSync.h` — tempo-sync state and division math.
4. Do **not** regenerate `FaustPluginProcessor.cpp` or resave the `.jucer`
   unless the task truly requires it. Both contain generated output and manual
   edits.
5. Build and test with the scripts in section 7 before claiming success.

---

## 1. Project snapshot

EchoMatrix is a stereo delay/feedback-network audio effect:

- written in **Faust** (`EchoMatrix.dsp`, 108 lines),
- exported through the **Faust 2.32.16 `juce-plugin.cpp` architecture**,
- built as **VST3, AU, and Standalone** with **JUCE 8** and **Projucer**,
- inspired by the Yamaha UD Stomp used by Allan Holdsworth.

Current feature set:

- six modulated fractional delay lines (`U0..U5`),
- one 8 × 8 source → destination routing/feedback matrix (`U0..U7`, where
  `U6` = left input/output and `U7` = right),
- an equal-power dry/wet `Effect Mix` crossfade followed by a master output gain,
- **90 host parameters**: 1 effect mix, 1 output gain, 24 delay controls, 64 matrix gains,
- custom JUCE editor with a 2.5D rotatable delay cloud, inspector, and 8 × 8
  matrix grid,
- 125 built-in factory presets in Delay, Chorus, Rhythmic, SpecialFX, and
  All Six categories, plus category-aware XML user presets,
- structural templates with four apply modes,
- delay copy/paste, duplicate, add-tap, matrix row/column tools, undo history
  with up to 32 snapshots,
- constrained random patch generator with section locks and reproducible seeds,
- single-control preset morph: Preset A -> Preset B blend of all 90 parameters
  from the inspector's Morph panel,
- per-delay host-tempo sync with 14 note divisions,
- host session state compatible with the original `JuceStateUI` format.

Status: the custom editor and Release VST3 are implemented and built. The
current build adds an equal-power `Effect Mix` dry/wet crossfade, a master
Output Gain after it, and a basic stereo Init patch that the processor applies
without needing the editor. pluginval 1.0.4 at strictness 10 reports SUCCESS on
the current JUCE 8 Release build and on the installed system copy. The Windows
installer (`EchoMatrix/Install/EchoMatrixSetup.exe`, 2.0) was rebuilt on
2026-12-07 from the current Release VST3.

---

## 2. Repository map

| Path | Role |
| --- | --- |
| `EchoMatrix.dsp` | **Source of truth for the DSP.** Small because delays and matrix are generated with `par(...)` recursion. |
| `EchoMatrix/FaustPluginProcessor.cpp` | 16.5K-line generated C++ (Faust + JUCE wrapper) with manual patches and the custom-editor/sync hooks. One translation unit. |
| `EchoMatrix/EchoMatrixCustomEditor.h` | 4.5K-line header included by the generated file. All custom UI, presets, templates, randomizer, sync UI. |
| `EchoMatrix/EchoMatrixFactoryPresets.h` | Generated embedded XML catalog of the 125 factory presets. Do not hand-edit. |
| `presets/` | Readable source XML for the factory catalog, one folder per category. |
| `scripts/generate-presets.py` | Validates the catalog and regenerates the XML and embedded header. |
| `EchoMatrix/EchoMatrixSync.h` | JUCE-free tempo-sync state, division table, and host-state encoding. |
| `EchoMatrix/EchoMatrix.jucer` | Projucer project. VST3 + AU + Standalone, VS2022 `v143`, ASIO off. |
| `EchoMatrix/Builds/` | Generated platform projects and build output. Do not hand-edit. |
| `EchoMatrix/JuceLibraryCode/` | Projucer-generated JUCE configuration. Do not hand-edit. |
| `EchoMatrix/Old/` | Historical generated processor; not compiled. |
| `EchoMatrix/Install/` | Pre-built installers and helper binaries. |
| `scripts/common.ps1` | Runtime discovery of JUCE, MSBuild, Projucer. |
| `scripts/setup-juce.ps1` | Creates the repository-local `JUCE` junction/copy. |
| `scripts/build.ps1` | Portable Release/Debug build wrapper. |
| `scripts/start-test.ps1` | Generates an AudioPluginHost graph and launches the plugin. |
| `scripts/setup-basic-memory.ps1` | Registers `memory/` as the `echomatrix` Basic Memory project on Windows. |
| `scripts/setup-basic-memory.sh` | Same registration on macOS/Linux, plus the macOS uv/realpath fixes. |
| `.github/workflows/build-macos.yml` | CI: builds and ad-hoc signs the macOS VST3 + AU on a `macos-15` runner. |
| `memory/` | Basic Memory notes (plain Markdown, committed). Agent memory for this repo. |
| `opencode.json` | Project-scoped OpenCode config; scopes the `basic-memory` MCP server to `echomatrix`. |
| `Start-EchoMatrix-Test.cmd` | Double-clickable test launcher. |
| `docs/` | Deep engineering notes, parameter CSV, design rationale. |
| `Images/` | Screenshots and signal-flow diagrams. |

Related repository and publishing target:

| Location | Role |
| --- | --- |
| `https://github.com/improvoid/improvoid.GitHub.io` | Public project website. The EchoMatrix page is generated from `index.md`. Live at <https://improvoid.github.io/>. |

Deep references, in reading order:

1. `docs/README.md` — overview and index.
2. `docs/faust-language-notes.md` — Faust constructs used by this DSP.
3. `docs/echomatrix-dsp.md` — full DSP reverse-engineering and stability.
4. `docs/generated-juce-plugin.md` — generated wrapper, parameters, state.
5. `docs/build-and-vst3.md` — build environment and outputs.
6. `docs/3d-gui-concept.md` — cloud design rationale and decisions.
7. `docs/implementation-notes.md` — what shipped, tests, limitations.
8. `docs/presets.md` — catalog, category schema, storage, stereo contract, validator.
9. `docs/future-custom-gui-presets.md` — open architecture decisions.
10. `docs/references.md` — official links and version notes.
11. `docs/parameters.csv` — machine-readable map of all 90 parameters.
12. `docs/tutorial.md` — user tutorial: install, interface tour, matrix basics,
    first patch, modulation, sync, presets, morphing, templates, randomizer,
    recipes, troubleshooting, and reference (screenshot in `Images/`).

---

## 3. Architecture at a glance

### 3.1 DSP signal flow

```text
L,R in ──► matrix rows 6,7 ─┐
                            ├─► 8×8 matrix G ─► columns 0..5 ─► 6 × fdelay2 ─┐
rows 0..5 = delay outputs ──┘        │                                        │
                                     └─ columns 6,7 ─► × output gain ─► L,R out
        ▲                                                                     │
        └──────────────── feedback, one sample of delay ◄────────────────────┘
```

Per sample:

```text
x[0..5] = previous delay outputs
x[6]    = L_in
x[7]    = R_in

y[j] = Σ(i=0..7) G[i][j] * x[i]        // source i → destination j
out_L = outputGain * y[6]
out_R = outputGain * y[7]
```

Important details:

- **Source → destination.** `U6 to U0` means the left input feeds delay 0.
- **Feedback has one extra sample of delay** from Faust's `~` operator.
- **DSP defaults are silent; the Init patch is a basic stereo delay.** All 64
  matrix gains default to 0, but the Init patch adds two 250/300 ms delay
  lines with feedback and dry paths. The processor applies it during
  construction when no host state is restored, so it works with the editor
  closed.
- `G` is smoothed per gain at roughly 7 Hz (`si.smoo`).
- The output stage has a global dry/wet (`Effect Mix`); matrix direct paths
  (`U6→U6`, etc.) remain available for parallel dry routing.

### 3.2 DSP facts to remember

| Item | Value |
| --- | --- |
| Delay units | 6 (`U0..U5`) |
| Matrix | 8 × 8, including L/R ports (`U6`, `U7`) |
| Host parameters | 90 |
| Max delay | 2000 ms / `2 * SR` samples |
| Min delay | 0.1 ms / `SR / 10000` samples |
| Interpolator | `de.fdelay2`, second-order Lagrange |
| Delay buffers | six × 524288 floats ≈ 12 MiB |
| LFO table | 65536-entry sine table |
| LFO | saw ↔ sine ↔ reverse-saw morph, 0..10 Hz |
| Mod depth | 0..0.8; delay time scales by `1 + mod` |
| Matrix gain | 0..1, smoothed |
| Output gain | 0..1.5, post-matrix |
| Latency reported | 0 |
| Tail reported | 0 (known issue) |

### 3.3 Generated JUCE wrapper

The generated file contains the entire Faust JUCE architecture plus the DSP:

- `UI`, `UIReal`, `PathBuilder`, `MapUI`;
- `dsp`, `dsp_adapter`, `dsp_sample_adapter`;
- `MetaDataUI`, `GUI`/`uiItem`, `JuceGUI`, JUCE widget wrappers;
- `JuceParameterUI` — creates one host parameter per Faust control;
- `JuceStateUI` — saves/restores path → value pairs;
- `mydsp` — the actual DSP;
- `FaustPlugInAudioProcessor` — processor lifecycle, buses, state, timer;
- `FaustPlugInAudioProcessorEditor` — legacy generic editor, compiled but
  unused.

Parameter creation path:

1. Processor constructor creates `mydsp`.
2. `fDSP->buildUserInterface(&fStateUI)` fills the authoritative path → zone map.
3. `fDSP->buildUserInterface(&fParameterUI)` adds the 90 `AudioParameterFloat`s.
4. Defaults are applied only if no host state was restored.
5. A 25 Hz processor timer runs sync and `GUI::updateAllGuis()`.

`JuceStateUI` state is a flat binary stream of repeated
`string path` + `float value` pairs with **no terminator**. The custom
`getStateInformation()` appends six `/EchoMatrix/Sync/State_U0..U5` pseudo-paths;
unknown paths are ignored by `MapUI`, so old sessions still load.

The bus layout is manually fixed to stereo in `getBusesProperties()` for VST3.

### 3.4 Custom editor

`EchoMatrix/EchoMatrixCustomEditor.h` is included near the end of the generated
file and replaces `createEditor()`:

```cpp
#include "EchoMatrixCustomEditor.h"

juce::AudioProcessorEditor* FaustPlugInAudioProcessor::createEditor()
{
    return new EchoMatrixCustomEditor (*this);
}
```

Header layout (current line regions):

| Region | Contents |
| --- | --- |
| `EchoMatrixIds` (~24) | Builds host parameter paths; `displayUnit()` maps U6/U7 to L/R. |
| `EchoMatrixPatch` (~72) | `ParamMap`, matrix type, normalisation, audibility, random helpers. |
| `EchoMatrixParamKnob` (~237) | Reusable labelled rotary control bound to a path. |
| `EchoMatrixMatrixGrid` (~345) | Precision 8 × 8 grid; columns = sources, rows = destinations. |
| `EchoMatrixCloudView` (~474) | 2.5D projection, nodes, edges, picking, camera, reachability. |
| `EchoMatrixCustomEditor` (~1492) | Top bar, tabs, inspector, preset bar, toolbars, all actions. |

Editor behavior:

- Writes Faust zones directly, then calls
  `processor.fParameterUI.updateAllZones()` so host parameters update.
- Reads values from `processor.fStateUI.getParamValue(path)`.
- Runs a 30 Hz UI timer to refresh the cloud, grid, inspector, and sync panel.
- Default size 1180 × 760, resizable 1000 × 680 to 1600 × 1100.
- Matrix paths use `/EchoMatrix/MatrixMixer/Unit_i_Out/Ui_to_Uj`.
- U6/U7 are displayed as **L/R** everywhere in the custom UI, but their
  underlying parameter paths remain `U6`/`U7`.
- The preset bar has a category filter. The preset list is filtered and grouped
  with section headings; 125 factory presets plus user presets are available.
  In the top-bar list and the Morph Preset A/B combos, user presets are merged
  into the same per-category order as factory presets and marked with a
  trailing ` *` (never in the name). The preset combo is the only name display
  on the top bar; there is no separate name text box, and renaming happens in
  the Save dialog.
- **Save** opens a small dialog for the preset name and category with Save and
  Cancel (Enter saves, Escape cancels); Cancel leaves the library untouched.
- The inspector's `Morph` toggle swaps the per-node controls for a Preset A /
  Preset B / A->B slider. A is loaded for real, B is resolved offline from the
  Faust defaults plus its stored values, and the slider blends all 90 parameters
  linearly (sync settings switch at 50 %). Turning the panel off leaves the
  blended values live; Save stores them as a normal user preset.
- Categories: Delay, Chorus, Rhythmic, SpecialFX, and All Six. Every All Six
  preset must use all six delays in an audible path.
- The factory catalog is parsed from embedded XML; user presets are saved under
  a category subfolder and scanned recursively.

### 3.5 Tempo sync

Sync is a wrapper feature, not a DSP change:

- `EchoMatrixSync::State { bool enabled; int division; }`.
- 14 divisions, index 8 = 1/4 note. Keep the division list append-only because
  presets and templates store the index.
- Processor caches host BPM in `process()` via the playhead.
- Processor's 25 Hz timer writes computed milliseconds into `DT_Ux` zones, so
  sync continues with the editor closed.
- State encoding: `0` = off, otherwise `division + 1`.
- Host state appends six pseudo-paths; presets/templates store `<SYNC>` elements.
- Fallback BPM is 120 when the host provides none; `1 bar` assumes 4/4.
- Synced delays override host automation of the raw `DT_Ux` value.

### 3.6 Persistence

| Data | Location / format |
| --- | --- |
| Host session | `JuceStateUI` binary path/value stream + appended sync pseudo-paths + preset-name metadata. |
| Factory presets | Embedded XML in `EchoMatrixFactoryPresets.h`, parsed at editor construction. |
| User presets | `%APPDATA%\EchoMatrix\Presets\<Category>\*.echomatrix.xml`; the whole tree is scanned recursively. |
| Legacy user presets | Root-level `%APPDATA%\EchoMatrix\Presets\*.echomatrix.xml`, shown as `Uncategorised`. |
| User templates | `%APPDATA%\EchoMatrix\Templates\*.echomatrix-template.xml` |
| Undo | In-memory `std::vector<PatchState>`, up to 32 snapshots. |
| Random seed | Optional `seed` attribute on generated presets. |

Preset XML shape:

```xml
<EchoMatrixPreset name="My Patch" version="2" category="Delay" seed="12345">
  <PARAM id="/EchoMatrix/Delays/Delay_Time/DT_U0" value="250.0"/>
  <!-- ... active parameters ... -->
  <SYNC unit="0" enabled="1" division="8"/>
  <!-- ... -->
</EchoMatrixPreset>
```

Template XML uses root `<EchoMatrixTemplate name="..." description="...">` with
the same `PARAM` and `SYNC` children. Loading a preset resets the DSP UI first,
then applies stored values; missing sync entries mean “sync off”. Legacy
presets without `category` infer it from the parent folder, then fall back to
`Uncategorised`.

---

## 4. Invariants — do not break these casually

1. **Parameter paths are the host ABI and the state keys.** Renaming a Faust
   group or label changes the ID and breaks sessions, automation, and presets.
   Never rename existing paths without a migration table.
2. **The matrix is source → destination.** `Ui to Uj` feeds unit `i` into unit
   `j`. Columns in the DSP/UI grid are sources; rows are destinations.
3. **U0..U5 are delays; U6/U7 are L/R.** Do not renumber them.
4. **DSP defaults are silent; the Init patch is a basic stereo delay.** Do not
   add default matrix routing to the Faust source. The Init preset applies its
   routing in the editor so the DSP remains silence-safe.
5. **The checked-in C++ is generated code with manual edits.** Prefer adding
   code in headers included by it. Regeneration loses edits.
6. **Do not use `FAUST_UIMACROS` / `FAUST_LIST_ACTIVES` paths as parameter keys.**
   They contain `[n]` markers and spaces. Use the `PathBuilder` IDs.
7. **Host parameters are linear.** `[scale:exp]` in the `.dsp` is overridden by
   a linear value converter; only knob skew remains visual.
8. **Keep sync division indices append-only.** Files store the integer index.
9. **Preserve the one-sample feedback delay** if you touch `matrixDelays`.
10. **Message thread only** for file I/O, XML parsing, and preset work. Never
    allocate, lock, or read files in `processBlock` or `paint`.
11. **Keep feedback bounded.** No limiter or DC blocker exists. Randomizer
    patches cap the gain sum feeding each delay input at 0.85 and every
    destination column at 1.0; preserve those constraints or the effect can
    self-oscillate/overload.
12. **Do not hand-edit generated `Builds/` or `JuceLibraryCode/` files.**
    Change the `.jucer` and regenerate.

---

## 5. Source review notes

### 5.1 Faust language points used here

- Faust is a block-diagram language. The key operators are `,` (parallel),
  `:` (sequential), `<:` (split), `:>` (merge), and `~` (recursive feedback).
- `par(i, N, expr)` generates the repeated delay/matrix structures.
- `~` inserts an implicit one-sample delay in the feedback path; this is why
  the matrix reads previous delay outputs.
- `hslider("t:.../v:.../h:.../Label", init, min, max, step)` defines both the
  control and the UI path. Spaces become underscores and a leading `/` is added
  by `PathBuilder` to form host IDs.
- `[style:knob]` affects the legacy generic editor only. `[unit:ms]` and
  `[scale:exp]` do not reach host parameters in this architecture.
- `si.smoo` is a ~7 Hz one-pole smoother used on matrix gains, delay time, LFO
  frequency/depth, LFO output, and output gain. Parameter changes therefore
  glide; do not expect sample-accurate jumps.
- `de.fdelay2` is a three-point Lagrange fractional delay; the requested delay
  must stay above ~0.5 samples, which the 0.1 ms clamp guarantees.
- The file declares Faust 2.32.16 output. Current Faust is much newer and its
  `faust2juce` architecture differs (custom-editor hook, JSON presets, CMake).
  Treat a compiler upgrade as a migration, not a refresh.

### 5.2 JUCE wrapper points

- There is **no APVTS**. Parameters are `FaustPlugInAudioParameterFloat`
  (`AudioParameterFloat` subclasses) created by `JuceParameterUI`.
- A parameter's `setValue()` writes the Faust zone; its `reflectZone()` notifies
  the host on the 25 Hz timer.
- Custom UI edits write the zone immediately and call
  `fParameterUI.updateAllZones()` to notify the host.
- `JuceStateUI` writes parameter values in map iteration order; it is not
  versioned. The custom sync metadata is appended as ignorable paths.
- The generic `JuceGUI` editor is still compiled; the custom editor replaces it.
- The plugin is fixed stereo in and out. `JUCE_VST3_CAN_REPLACE_VST2=0` is
  required because the bundled VST3 SDK lacks the VST2 compatibility header.
- JUCE 8.0.0 is in use. The tempo-sync code uses the older
  `AudioPlayHead::CurrentPositionInfo` / `getCurrentPosition(info)` API; it
  compiles but is deprecated. Migrate to `getPosition()` / `PositionInfo` only
  as a deliberate change, and retest sync.
- `MIDICTRL` is defined in the VS project but the plugin does not accept MIDI;
  the handler is effectively dormant.

### 5.3 DSP points

- The matrix is a general feedback matrix, not a normalized FDN. Stability is
  the user's responsibility. With non-negative gains, the maximum destination
  column sum bounds the spectral radius:
  - keep the sum of gains feeding each delay input (the 6 × 6 feedback
    submatrix) ≤ 0.85 for margin,
  - keep every destination column (including L/R inputs) ≤ 1.0.
- Six delay buffers dominate memory and are sized for 2 s at 192 kHz.
- The effect is scalar (`-single`, no vectorization). CPU is modest.
- There is no saturation, limiter, DC blocker, damping, per-delay bypass, or
  per-delay level. The global `Effect Mix` crossfade is the only dry/wet
  control; use matrix paths/gains for per-delay roles.
- Full saw/reverse-saw modulation can click at the waveform wrap.
- `getTailLengthSeconds()` returns 0, so hosts may truncate long feedback tails.

---

## 6. Change playbooks

### 6.1 GUI-only change (most common)

Files: `EchoMatrix/EchoMatrixCustomEditor.h` (and docs if behavior changes).

1. Keep using `EchoMatrixIds` for parameter paths; do not hard-code display
   labels as keys.
2. Route edits through `setParam()` or the existing knob/grid callbacks.
3. Do not add file I/O or heavy allocation to `paint()` or the 30 Hz timer.
4. Build and visually verify both Cloud and Matrix tabs, plus preset load.

No Faust regeneration is needed.

### 6.2 Preset/template change

Files: `presets/**`, `scripts/generate-presets.py`,
`EchoMatrix/EchoMatrixCustomEditor.h`, `docs/presets.md`.

1. Keep `PARAM id="..."` keys as host parameter paths.
2. Factory preset XML lives under `presets/<Category>/` and is embedded into
   `EchoMatrixFactoryPresets.h`; do not hand-edit the generated header.
3. Add new fields as optional attributes/elements with sensible defaults.
4. Bump the preset `version` attribute for incompatible changes and parse old
   versions explicitly.
5. Preserve `SYNC` handling; a missing block means sync off.
6. Run `python scripts/generate-presets.py --check` and then
   `python scripts/generate-presets.py --embed-only` after XML edits.
7. Verify: save → load → host session save/reload → old preset still loads.
8. Keep every catalog preset strict true-stereo; the validator rejects dual-mono
   patches.
9. For All Six presets, keep all six delays active, reachable from an input,
   able to reach an output, and carrying incoming and outgoing routing.

### 6.3 Tempo-sync change

Files: `EchoMatrix/EchoMatrixSync.h`, processor sync hooks in
`FaustPluginProcessor.cpp`, sync UI in the editor.

1. Append new divisions to the end; never reorder existing entries.
2. Keep `encodeState`/`decodeState` backward compatible, or add a new encoding
   with versioning.
3. Remember the 25 Hz timer means sync is not sample-accurate; the DSP smoother
   handles the transition.
4. Verify editor-closed tempo changes and host state restore.

### 6.4 DSP change

Files: `EchoMatrix.dsp`, then either the generated `mydsp` section or a full
regeneration, plus docs and `parameters.csv`.

1. Change the `.dsp` and test it in the Faust IDE or with a local Faust compiler.
2. Prefer porting the minimal generated-code delta into `mydsp` if the change is
   small; this avoids losing manual wrapper edits.
3. If regenerating, re-apply the full patch list (section 6.5).
4. Confirm the parameter count and every path are unchanged unless a migration
   is planned. Run `faust -json EchoMatrix.dsp` if Faust is available.
5. Update `docs/echomatrix-dsp.md` and `docs/parameters.csv` for range/default/
   behavior changes.
6. Test audio at 44.1/48/96 kHz, default silence, feedback stability, and state
   restore.

### 6.5 Regeneration checklist

If `FaustPluginProcessor.cpp` is regenerated from `EchoMatrix.dsp`, re-apply:

1. `#include "EchoMatrixSync.h"` near the top.
2. `LinearValueConverter` forced in `uiConverter` (stock `[scale:*]` disabled).
3. Knob skew: `kLog → 1.5`, `kExp → 0.5`.
4. Tab colour: `deepskyblue`.
5. Fixed stereo `getBusesProperties()`.
6. `#include "EchoMatrixCustomEditor.h"` after the processor class.
7. `createEditor()` returning `new EchoMatrixCustomEditor (*this)`.
8. Sync members: `hostBpm`, `hostBpmValid`, `syncLock`, `delaySync`, and the
   getter/setter/apply methods.
9. Host BPM caching in `process()`.
10. `timerCallback()` calling `applyDelaySyncIfNeeded()` then
    `GUI::updateAllGuis()`.
11. Sync pseudo-path append/parse in `get/setStateInformation()`.
12. Preset-name state: `presetName` / `presetNameStatePresent` members, the
    getter/setter/`hasPresetNameState()` helpers, and the empty-path terminator
    plus `EchoMatrixPreset` tail in `get/setStateInformation()`.
13. Init patch: `applyInitPatch()` (declaration and definition) and the
    construction-time call when `!fStateUI.fRestored`, plus
    `setPresetName("Init")`. It uses `EchoMatrixPatch::basicStereoDelay()` from
    `EchoMatrixCustomEditor.h`.

After regeneration, diff against the previous file and verify all 90 parameter
paths, the 25 Hz timer, and pluginval.

### 6.6 Build/release change

1. Edit `EchoMatrix/EchoMatrix.jucer` for project settings, never the generated
   `.vcxproj`/`.sln`.
2. Regenerate with `scripts/build.ps1 -Regenerate` (or Projucer `--resave`).
3. Build Release, run pluginval, then copy the VST3.
4. Rebuild the Inno Setup installer if the release includes it.

---

## 7. Build, test, and release

Prerequisites: JUCE 8 (`modules/`), Visual Studio 2022 with MSVC v143. JUCE is
discovered through `JUCE_DIR` or common locations and linked as `<repo>/JUCE`.
ASIO is disabled.

```powershell
# One-time / when JUCE moves
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\setup-juce.ps1

# Release build
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1

# Clean build, or regenerate the Projucer projects first
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Clean
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Clean -Regenerate

# Debug build
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Configuration Debug
```

Outputs:

```text
EchoMatrix\Builds\VisualStudio2019\x64\Release\VST3\echomatrix.vst3
EchoMatrix\Builds\VisualStudio2019\x64\Release\Standalone Plugin\echomatrix.exe
```

The folder keeps the historical `VisualStudio2019` name but uses the `v143`
toolset.

Test environment:

```bat
Start-EchoMatrix-Test.cmd
```

or:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\start-test.ps1
```

Options: `-Standalone`, `-NoEditor`, `-HostPath`, `-VstPath`, `-VstUid`.

Install the built VST3 by copying the bundle to:

```text
%CommonProgramFiles%\VST3\ImprovOid\echomatrix.vst3
```

Validator command (pluginval 1.0.4 is installed at
`%LOCALAPPDATA%\Programs\pluginval\pluginval.exe` and on the user PATH):

```powershell
pluginval.exe --strictness-level 10 --validate `
  "EchoMatrix\Builds\VisualStudio2019\x64\Release\VST3\echomatrix.vst3"
```

Manual smoke test after UI/DSP changes:

1. Plugin opens with the custom editor and both tabs.
2. Init patch loads as an audible basic stereo delay.
3. Load “Simple Stereo Delay”; audio is audible and nodes/edges update.
4. Select **All Six**, load “Six Tap Stereo”, and confirm all six delays are
   active and both output channels are present.
5. Matrix grid edits and cloud edits stay in sync.
6. Enable sync on U0; `DT U0` follows host BPM and the knob is disabled.
7. Save a preset, change the patch, reload the preset; values and sync restore.
8. Save/reload the host session; all values restore.
9. Feedback does not run away at normal settings.
10. Resize the editor to its minimum and maximum; controls remain usable.
11. Run pluginval at strictness 10.

### Publishing the website

The public page is a separate repository:

```powershell
gh repo clone improvoid/improvoid.GitHub.io <temp-dir>
```

Edit `index.md`, commit, and push. GitHub Pages deploys automatically; allow a
minute and verify the live page at <https://improvoid.github.io/>. The current
page starts with the EchoMatrix 2.0 overview and keeps the original 2021
material below an “Original EchoMatrix information (2021)” heading.

GitHub CLI has both accounts on this machine. `improvoid` is active; if needed:

```powershell
gh auth switch --user improvoid
```

To push the website with the active `gh` account:

```powershell
git -C <temp-dir> -c credential.helper= `
  -c credential.helper='!gh auth git-credential' push origin main
```

CI covers macOS only: `.github/workflows/build-macos.yml` builds a universal
VST3 + AU on a `macos-15` runner and uploads `echomatrix-macos`; Windows builds
stay local. The preset validator is script-based and covers schema/ranges/
stereo/stability, but it is not a substitute for auditioning. "Build succeeds"
is not sufficient for DSP changes; do the listening/behavior checks.

---

## 8. Known limitations and backlog

High-value follow-ups:

- `getTailLengthSeconds()` still returns 0; override it or declare
  `tail_sec` with a newer Faust. Long feedback tails can be cut by hosts.
- No host program list (`getNumPrograms()` is 1); the 125 factory presets are
  available only through the custom preset bar.
- No limiter, DC blocker, feedback damping, or saturation. Highly resonant
  patches can overload.
- The dry/wet crossfade is global (`Effect Mix`); there is no per-delay bypass
  or level — use matrix gains for those roles.
- Tempo sync runs at 25 Hz, assumes 4/4 for “1 bar”, and requires a host BPM;
  fallback is 120.
- Synced delays override host automation of `DT_Ux`.
- Preset Delete has no confirmation dialog.
- Morph is editor-only: the A->B control is not a host parameter, so it cannot be
  automated and the endpoint selection is not stored in the host session (the
  blended values themselves are saved normally). Sync settings cannot
  interpolate and switch at the 50 % point, and the dial is coalesced to the
  30 Hz UI timer.
- Preset `version` is written but not enforced by a migration path.
- Camera, selection, and “Show all” are not persisted in presets or host state.
- “Keep Times” can leave a newly activated delay at 0 ms.
- Edge gain dragging is vertical-only; use the inspector/grid for precision.
- The randomizer’s stability constraints are heuristic, not a formal proof.
- `EchoMatrixCustomEditor.h` calls `updateAllZones()` for all parameters after
  each edit; fine at this scale but a possible optimization.
- JUCE playhead access uses a deprecated API.
- macOS packaging/signing/notarization remain open; the Windows installer is
  current as of 2026-12-07.
- The generated file is old Faust architecture; migration to current
  `faust2juce` is a project, not a drop-in.

---

## 9. Repository state at last review (2026-12-07)

- Branch: `main`; working tree clean after the packaging/docs/website update.
- Latest feature commit: `1a2daf6 Add Effect Mix crossfade and basic stereo Init
  patch`.
- Version in `EchoMatrix.dsp` and the generated file: `2.00`.
- Host parameters: **90** (Effect Mix, Output Gain, 24 delay controls, 64 matrix
  gains).
- Factory catalog: **125 presets**, 25 each in Delay, Chorus, Rhythmic,
  SpecialFX, and All Six (`presets/`, `EchoMatrix/EchoMatrixFactoryPresets.h`,
  `scripts/generate-presets.py`).
- The Init patch is a basic 250/300 ms stereo delay. The processor applies it at
  construction when no host state is restored, so it works with the editor
  closed.
- The Release VST3 was rebuilt and installed locally on 2026-12-08 with the
  preset morph panel, the Save Preset dialog, merged/starred preset lists in
  both the top bar and the Morph combos, and no separate name text box (the
  preset combo is wider and is the only name display), copied to
  `%CommonProgramFiles%\VST3\ImprovOid\echomatrix.vst3` with an elevated
  robocopy `/MIR`, and validated with pluginval 1.0.4 at strictness 10: SUCCESS.
  The installed DLL hash
  `2FA24F8E923E1148F6E28553C860CF1A779184A7527094C22FCD69CD0A64C4AA`
  matches the Release build.
- The Windows installer was rebuilt on 2026-12-08 from the current Release VST3
  into `EchoMatrix/Install/EchoMatrixSetup.exe` with Inno Setup 6.7.3
  (`EchoMatrixSetupDeps.iss`, which bundles the VC++ dependency); its hash is
  `5DB8BC4B72948AE04C270731351DFC2F425E309F7D2124A37AA2A9EE6ED7DB40`.
  `EchoMatrix/Install/Win10/` was refreshed with the same installer and the
  current `echomatrix.vst3` binary. The package is still unsigned.
- The macOS 2.0 packages were rebuilt on 2026-12-11 from a local Xcode 14.2
  Release build (JUCE 8.0.0, universal x86_64 + arm64, ad-hoc signed).
  `EchoMatrix/Install/MacOS/` now contains `EchoMatrixMacOS2.pkg` (system-wide
  VST3 + AU), `EchoMatrixMacOS2.zip` (manual user install), and
  `EchoMatrixMacOS2.dmg`; the 2021 archives remain beside them. pluginval 1.0.4
  at strictness 10 reports SUCCESS on the macOS VST3, and
  `auval -v aufx 5894 Manu` reports AU VALIDATION SUCCEEDED. Package SHA-256:
  pkg `1E05C29988792F914C10E80BF3391F8E37D000296AFD11BF9BAA88DA575738A2`,
  zip `959FD2E031284CD74F1D52DEA23D71864033CC38DF815E08E2DECB40ACFC780C`,
  dmg `97787FED5ED76BFC34513BBE0FEF325E12978CA4A424342DB4BC7BBBB9ED90F9`.
- The public website was updated on 2026-12-08 for EchoMatrix 2.0 with the
  preset morph, Save dialog, merged/starred preset list, wider preset combo, 125
  presets, install links, and a link to the user tutorial. Website repo:
  `improvoid/improvoid.GitHub.io`, latest commit
  `6e0d4d5 Link the EchoMatrix user tutorial from the product page`;
  live at <https://improvoid.github.io/>.
- GitHub CLI is authenticated as `improvoid` (active) with `skraninger` available
  as a secondary account. This repository's local Git config uses
  `gh auth git-credential`.
- `JUCE` is present locally as a valid SDK link/copy (`JUCE/modules`).
- Build artifacts under `EchoMatrix/Builds/` are generated; treat them as
  output, not source.

Check `git status` again before editing; this section is a snapshot, not a
promise.

---

## 10. Conventions

- **Units:** milliseconds for delay time, Hz for modulation frequency, linear
  gain for matrix/output/depth.
- **Unit numbers:** zero-based. `U0..U5` delays, `U6` left, `U7` right.
  Display L/R only at the UI boundary.
- **Parameter IDs:** leading `/`, group names with spaces replaced by `_`.
  Examples:
  - `/EchoMatrix/Delays/Output_Gain`
  - `/EchoMatrix/Delays/Delay_Time/DT_U0`
  - `/EchoMatrix/Delays/ModFreq/MF_U0`
  - `/EchoMatrix/Delays/ModDepth/MD_U0`
  - `/EchoMatrix/Delays/ModWave/MW_U0`
  - `/EchoMatrix/MatrixMixer/Unit_6_Out/U6_to_U0`
- **Code style:** JUCE conventions in the custom editor (4-space indent,
  `juce::` qualification, space before `(` in function calls, braces on the
  next line for functions/classes). Follow the surrounding file rather than
  reformatting.
- **Docs:** update the relevant `docs/` page whenever behavior, parameters,
  build steps, or limitations change. Keep this file’s snapshot section honest.
- **Generated code:** keep custom logic in separate headers; edit the generated
  file only for the documented hooks, and record any new hook here.
- **Agent memory:** notes live in `memory/` (Basic Memory project `echomatrix`)
  and are committed. The SQLite index is per-machine and rebuilt on startup;
  run `scripts/setup-basic-memory.ps1` (Windows) or
  `scripts/setup-basic-memory.sh` (macOS/Linux) after cloning or moving the
  checkout.

---

## 11. Quick decision guide

| Task | Start here |
| --- | --- |
| “The cloud looks wrong / add a UI control” | `EchoMatrixCustomEditor.h`, `docs/3d-gui-concept.md` |
| "A preset doesn't load / add a preset field" | `presets/**`, `scripts/generate-presets.py`, preset section of `EchoMatrixCustomEditor.h`, `docs/presets.md` |
| “Tempo sync is off / add a division” | `EchoMatrixSync.h` + processor sync hooks |
| “Change delay/modulation/matrix math” | `EchoMatrix.dsp` + `mydsp` in generated file, `docs/echomatrix-dsp.md` |
| “Add another delay unit / change matrix size” | Major migration: `.dsp`, generated file, all paths, `parameters.csv`, presets, UI |
| “Parameter automation is wrong” | `JuceParameterUI` / linear-converter notes in `docs/generated-juce-plugin.md` |
| "Build or VST3 packaging fails" | `docs/build-and-vst3.md`, `scripts/` |
| "Update the public website" | `improvoid/improvoid.GitHub.io` `index.md`, section 7 |
| "Tail is cut off / pluginval fails" | `getTailLengthSeconds()`, state, buses, `docs/implementation-notes.md` |
