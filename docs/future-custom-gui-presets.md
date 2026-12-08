# Future work: custom GUI, presets, and VST3

**Status:** partially implemented. The custom editor, 3D cloud, matrix grid, and
category-aware in-plugin XML preset manager now exist (v1.1), including a
125-preset strict-stereo factory catalog. This document remains the
architecture rationale and the roadmap for host programs, APVTS migration, and
further polish. See [`implementation-notes.md`](implementation-notes.md) for
what shipped and what is still open.

This document records the options and constraints discovered while reading the
DSP and the generated wrapper, so the later implementation can start from a
known baseline.

## 1. Goal

Add, in roughly this order:

1. A custom JUCE editor for the EchoMatrix DSP (replacing the generic
   `JuceGUI` layout).
2. In-plugin preset save/load (named presets, probably a preset bar).
3. A reproducible VST3 build.

Keep the existing DSP and host automation behavior unless there is a strong
reason to change it.

## 2. Two architecture choices

### Option A — Keep the generated processor, replace only the editor

This is the lowest-risk path.

- Keep `FaustPlugInAudioProcessor` and `mydsp` exactly as they are.
- Replace `FaustPlugInAudioProcessorEditor` (or `createEditor()`) with a custom
  `juce::AudioProcessorEditor`.
- Read/write the Faust zones through:
  - `processor.fStateUI.getParamZone(path)` / `getParamValue(path)`, or
  - the `juce::AudioProcessorParameter` objects returned by
    `processor.getParameters()`, matched by parameter ID.
- Leave `getStateInformation` / `setStateInformation` and `JuceParameterUI`
  unchanged, so host automation and session state keep working.
- Add a preset manager on top of the same parameter map.

Pros:

- No DSP or state-format migration.
- Existing sessions and automation remain valid.
- Small, reviewable change.
- Can be done without regenerating Faust.

Cons:

- Tied to the old Faust 2.32.16 architecture and its linear host parameters.
- `getTailLengthSeconds()` is still 0 unless patched.
- The generated file remains large and must be edited/patched carefully.

### Option B — Rebuild the plugin around the DSP with modern JUCE/Faust

This is the long-term path if the effect will evolve significantly.

- Regenerate with a current Faust + `faust2juce`, or extract the DSP class and
  write a clean JUCE processor.
- Use `juce::AudioProcessorValueTreeState` (APVTS) for parameters and state.
- Build the custom editor against APVTS attachments.
- Use CMake + current JUCE/VST3 SDK.

Pros:

- Modern custom-editor hook (`FAUST_CUSTOM_EDITOR` in current `faust2juce`).
- APVTS preset/state management, parameter groups, undo, listeners.
- Current `faust2juce` supports preset JSON as host programs.
- Easier CMake/CI/VST3 packaging.
- Can add tail/latency metadata cleanly.

Cons:

- Parameter IDs and state format will change; old sessions/presets need a
  migration or a compatibility layer.
- More work; must re-verify the DSP.
- Current Faust may generate different code (though the `.dsp` is stable).
- The manual edits in the checked-in C++ must be re-expressed (or dropped).

### Recommendation

Start with **Option A** to get the custom editor and a preset manager working
against the existing parameter map. If the effect then needs structural
changes (tail reporting, tempo sync, more parameters, APVTS-based modulation),
plan a deliberate **Option B** migration with a preset/state converter.

## 3. Custom editor design notes

The rotatable 3D delay-cloud concept is specified separately in
[`3d-gui-concept.md`](3d-gui-concept.md). That document covers the node/edge
visual language, camera interaction, focus modes, rendering options, and the
64-edge clutter problem. The notes below cover the general editor/preset
architecture.

The DSP has 90 controls. A literal 90-knob grid is hard to use. Suggested
layout:

### Delays page

Six delay strips, one per unit:

```text
                 U0      U1      U2      U3      U4      U5
Delay Time       O       O       O       O       O       O
Mod Freq         O       O       O       O       O       O
Mod Depth        O       O       O       O       O       O
Mod Wave         O       O       O       O       O       O
```

Plus a master `Output Gain` knob. Show the actual delay time in ms and the
modulation in Hz/% near each knob.

### Matrix page

An 8 × 8 grid:

- rows = destinations (delay inputs 0..5, L/R outputs 6/7),
- columns = sources (delay outputs 0..5, L/R inputs 6/7),
- or the transpose; pick one and label it clearly.

The DSP/UI convention is **source → destination**:

- column group = source (`Unit N Out`),
- row within group = destination (`UN to UM`).

A grid with columns as sources and rows as destinations matches the generated
labels and the website README. Colour-code the source groups, add row/column
headers, and show the value on hover/drag. Provide:

- click-drag to set,
- double-click to type a value,
- right-click reset to 0,
- copy/paste a row/column,
- optional "clear matrix" and "init patch".

### Preset bar

A compact top bar:

```text
[ Preset ▼ ] [ ◀ ] [ ▶ ] [ Save ] [ Save As… ] [ Delete ] [ Init ] [ A/B ]
```

- `Preset` is a combo of factory + user presets.
- `◀`/`▶` step through the list.
- `Save` overwrites the current user preset after confirmation.
- `Save As…` asks for a name.
- `Delete` removes a user preset.
- `Init` loads the basic stereo delay patch.
- `A/B` stores two temporary states for comparison (optional).

### Other useful UI

- Output level meters (read the audio buffer in a timer or use
  `AudioVisualiserComponent`).
- A small "signal flow" legend: U0..U5 delays, U6/L, U7/R.
- Tooltips with the exact parameter path or a short description.
- A resizable editor with a sensible minimum size; the generic editor is
  fixed-size.
- Keyboard navigation and accessible names.
- True exponential delay-time/frequency controls if desired, but see the
  automation caveat below.

### Accessing values

At runtime, `FaustPlugInAudioProcessor` exposes:

```cpp
std::unique_ptr<dsp> fDSP;      // public
JuceStateUI fStateUI;           // public, MapUI
JuceParameterUI fParameterUI;   // public, GUI
```

`fStateUI` is the easiest dictionary:

```cpp
FAUSTFLOAT* zone = processor.fStateUI.getParamZone("/EchoMatrix/Delays/Delay_Time/DT_U0");
float value = processor.fStateUI.getParamValue("/EchoMatrix/Delays/Delay_Time/DT_U0");
```

It also accepts the short label (`"DT U0"`) as a fallback.

For host automation, prefer the `AudioProcessorParameter` objects:

```cpp
for (auto* p : processor.getParameters()) {
    if (p->getParameterID() == "/EchoMatrix/Delays/Delay_Time/DT_U0") {
        p->setValueNotifyingHost(p->convertTo0to1(newValue));
    }
}
```

`FaustPlugInAudioParameterFloat` overrides `setValue()` to write the zone, so
this both updates the DSP and notifies the host. It also avoids the up-to-40 ms
delay of the 25 Hz `GUI::updateAllGuis()` timer.

If writing zones directly, call `GUI::updateAllGuis()` or
`processor.fParameterUI.updateAllZones()` afterward so host parameters reflect
the change.

### Automation caveat

The current host parameters are linear:

- `DT` 0..2000 (no exponential curve),
- `MF` 0..10,
- `MD` 0..0.8,
- `MW` 0..1,
- matrix 0..1.

A custom knob can display an exponential scale and map its position to a
linear parameter value, but host automation lanes will still record linear
values. If true exponential automation is required, the parameter's
`NormalisableRange` must be changed, which changes the automation/state
semantics and requires migration.

## 4. Preset manager design

### Data model

A preset is:

```text
name: string
version: int
values: map<parameter_id, float>   // all 90, or only non-default values
```

Storing only non-default values makes presets smaller and easier to read, but
loading must reset all other parameters to their defaults first. For
robustness, storing all 90 is simpler and makes presets self-contained.

Parameter IDs are the strings from `JuceStateUI` / `JuceParameterUI`, e.g.:

```text
/EchoMatrix/Delays/Output_Gain
/EchoMatrix/Delays/Delay_Time/DT_U0
/EchoMatrix/MatrixMixer/Unit_0_Out/U0_to_U0
```

### File format

Two good choices:

1. **XML** via `juce::XmlElement` / `juce::ValueTree`.
   - Natural in JUCE.
   - Easy to embed and validate.
   - Slightly verbose.
2. **JSON** via `juce::var` / `juce::DynamicObject`.
   - Human-readable.
   - Matches the newer `faust2juce` `-presets` format.
   - Slightly more code to parse/validate.

Example JSON:

```json
{
  "format": "EchoMatrixPreset",
  "version": 1,
  "name": "Simple Stereo Delay",
  "values": {
    "/EchoMatrix/Delays/Output_Gain": 0.9,
    "/EchoMatrix/Delays/Delay_Time/DT_U0": 250.0,
    "/EchoMatrix/MatrixMixer/Unit_6_Out/U6_to_U0": 1.0,
    "/EchoMatrix/MatrixMixer/Unit_0_Out/U0_to_U0": 0.5
  }
}
```

### Storage

- User presets:
  `File::getSpecialLocation(File::userApplicationDataDirectory)
      .getChildFile("EchoMatrix")
      .getChildFile("Presets")`
- On Windows this is typically under `%APPDATA%`.
- Create the directory on first save.
- Use a safe file name derived from the preset name; keep the display name
  inside the file.
- Factory presets: embed as binary resources (`BinaryData`) or ship them in a
  `Presets` folder next to the plugin. Binary resources are more robust for a
  VST3 bundle.
- Optionally support a "preset folder" setting.

### Save

1. Iterate all 90 parameter IDs.
2. Read the current values (from `fStateUI` or the parameters).
3. Write the file atomically (temp file + rename).
4. Refresh the preset list.

Do this on the message thread, never on the audio thread.

### Load

1. Parse and validate `format`/`version`.
2. For each stored value:
   - find the parameter by ID,
   - if found, set it (parameter API preferred),
   - if not found, ignore and warn (or fail, depending on strictness).
3. Reset parameters not present in the preset to their defaults if the preset
   uses a sparse format.
4. For direct zone writes, call `GUI::updateAllGuis()` /
   `fParameterUI.updateAllZones()`.
5. Store the current preset name for the UI and, if desired, in the plugin
   state.

### Factory presets as host programs

Two levels:

- **Host chunk presets**: the host saves the whole plugin state. This already
  works and requires no code.
- **Program list**: implement `getNumPrograms()`, `getCurrentProgram()`,
  `setCurrentProgram()`, `getProgramName()`, `changeProgramName()`. JUCE maps
  these to VST3 programs. This lets the host's preset menu list factory
  presets, but behavior varies between hosts.
- Newer `faust2juce` supports `-presets file.json`, which exposes presets as
  host programs and embeds the JSON. That is a good reference if migrating to
  Option B.

Recommendation: implement in-plugin file presets first; add host programs only
if the target hosts need them. Keep the two mechanisms consistent.

### Migration and compatibility

- Add a `version` field from day one.
- Never rename a parameter path without a migration table.
- If parameter IDs change in a future Faust regeneration, write a converter
  from old paths to new paths and apply it when loading old presets.
- Keep a "defaults" snapshot generated from `parameters.csv` so a sparse
  preset can be expanded correctly.
- Consider storing both the DSP value and (optionally) the parameter's
  normalized value for debugging; the DSP value is the source of truth.

## 5. Threading and real-time safety

- All preset file I/O and XML/JSON parsing must happen on the message thread.
- Do not allocate, lock, or read files in `processBlock`.
- The DSP zones are plain `float`s. Writing them from the message thread while
  the audio thread reads them is the existing Faust architecture's model. On
  x86, aligned 32-bit writes are effectively atomic, but this is not a formal
  guarantee. Using `AudioProcessorParameter::setValueNotifyingHost()` keeps
  the existing JUCE/Faust handshake.
- Parameter changes are smoothed inside the DSP (`si.smoo`), so zipper noise is
  handled.
- Loading a preset changes many values at once; the smoothers will glide to
  the new values. That is usually desirable, but for an instant recall you may
  want to bypass smoothing or accept a short transition. The current DSP has
  no "snap" mechanism.
- The 25 Hz timer updates GUI/parameter caches. A custom editor can also use
  its own `Timer` for meters.

## 6. VST3 packaging notes

If staying on Option A:

- Keep the existing `.jucer` VST3 target.
- Build Release, copy `echomatrix.vst3` to the system VST3 folder.
- Optionally update the Inno Setup script to include the new binary.
- Test with the included `AudioPluginHost.exe` and at least one third-party
  host (Reaper, Cubase, Studio One, Bitwig, etc.).
- Run a plugin validator (e.g. `pluginval`) at strictness 10 before release.

If moving to Option B:

- Use `juce_add_plugin(... FORMATS VST3 Standalone ...)`.
- Set `COPY_PLUGIN_AFTER_BUILD TRUE` for local testing.
- Keep `PLUGIN_MANUFACTURER_CODE Manu`, `PLUGIN_CODE 5894`, bundle ID
  `com.improvoid.echomatrix` so hosts treat it as the same plugin.
- Bump the version and keep the VST3 category `Fx`/`Delay`/`Reverb` as
  appropriate.
- Code signing/notarization is a separate release task.

## 7. Implementation order

1. **Baseline** — done: the source builds; audio, host automation, and session
   restore work. See [`build-and-vst3.md`](build-and-vst3.md).
2. **Parameter access layer** — done in the custom editor: path → zone → host
   parameter mapping plus snapshot/apply.
3. **Preset file format + manager** - done: XML user presets, save/load/delete,
   Init, category folders, and a 125-preset embedded factory catalog. See
   [`presets.md`](presets.md) and
   [`implementation-notes.md`](implementation-notes.md).
4. **Custom editor** — done v1: 3D cloud, inspector, Matrix tab, preset bar.
5. **Host programs** — open: expose factory presets through the JUCE program
   API (`getNumPrograms()` is still 1).
6. **VST3 release** — partially done: Release VST3 built, installed, and
   pluginval-validated. Installer, macOS build, signing, and notarization are
   still open.

## 8. Risks to decide before starting

| Risk | Decision needed |
| --- | --- |
| Parameter ID stability | Keep the current full-path IDs and never rename groups, or build a migration layer. |
| State format | Keep `JuceStateUI` path/value binary, or move to APVTS/XML and migrate old sessions. |
| Faust version | Stay on 2.32.16 generated code, or migrate to current Faust. |
| Tail length | Patch `getTailLengthSeconds()` or add `declare tail_sec` and regenerate. |
| Exp controls | Keep linear host automation, or change parameter ranges and migrate automation. |
| Preset location | Per-user app data, plugin bundle, or a user-selectable folder. |
| Factory presets | Embed as BinaryData, ship as files, or expose as host programs. |
| UI scope | Minimal functional editor, or a fully skinned/resizable product UI. |

The safest first milestone is: **keep the DSP and state format, add a parameter
access layer and a preset manager, then replace only the editor.** That gives a
working custom GUI and preset save/load without invalidating existing sessions.
