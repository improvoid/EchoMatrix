# The generated JUCE plugin

File: [`EchoMatrix/FaustPluginProcessor.cpp`](../EchoMatrix/FaustPluginProcessor.cpp)
(≈ 638 KB, one translation unit).

This document describes the generated wrapper: the classes, how the DSP is
driven, how parameters and state work, and which parts are manual edits. The
current build replaces the generic editor with
[`EchoMatrixCustomEditor.h`](../EchoMatrix/EchoMatrixCustomEditor.h); see
[`implementation-notes.md`](implementation-notes.md) for what shipped.

## 1. Provenance

The file header says:

```text
Code generated with Faust 2.32.16 (https://faust.grame.fr)
Compilation options:
  -a /usr/local/share/faust/juce/juce-plugin.cpp
  -lang cpp
  -es 1
  -single
  -ftz 0
```

The architecture is the Faust `juce-plugin.cpp` wrapper. It inlines many
Faust architecture headers into the same file, so the generated file contains
both the DSP and the whole JUCE plugin framework. That is why it is so large.

The checked-in file is **not** pristine generated output. The original README
documents four manual changes:

1. Force `LinearValueConverter` in `uiConverter` (so `[scale:exp]` does not
   change values).
2. Change the knob skew factors (`kLog → 1.5`, `kExp → 0.5`).
3. Change the generic UI tab colour from white to `deepskyblue`.
4. Replace the conditional bus layout with a fixed stereo layout for VST3.

Those edits are still present. Regenerating from `.dsp` will lose them unless
they are re-applied or moved into a custom architecture file.

## 2. Major sections in the file

The file is a concatenation of architecture headers and generated code. The
important pieces, in order, are:

| Section / class | Approx. line | Role |
| --- | --- | --- |
| `UI`, `UIReal` | 120 | Abstract Faust UI interface. |
| `PathBuilder` | 201 | Builds `/group/group/label` paths; replaces spaces with `_`. |
| `MapUI` | 244 | Stores path → `FAUSTFLOAT*` and label → zone maps; `get/setParamValue`. |
| `dsp` | 493 | Faust DSP base class. |
| `dsp_adapter`, `dsp_sample_adapter` | 663, 737 | Adapt channel counts / sample type if needed. |
| `MetaDataUI` | 2793 | Parses `declare()` metadata: style, unit, scale, tooltip, hidden, menu, etc. |
| `GUI`, `uiItem`, `uiItemBase` | 3492+ | Generic GUI synchronization: zones, caches, `updateAllGuis()`. |
| `JuceGUI` | ~10848 | Builds a generic JUCE editor from `buildUserInterface`. |
| `uiSlider`, `uiButton`, `uiCheckButton`, `uiVUMeter`, `uiTabBox`, `uiBox` | ~9000–10700 | JUCE widget wrappers. |
| `JuceParameterUI` | ~11280 | Creates one `juce::AudioProcessorParameter` per Faust control. |
| `JuceStateUI` | ~11315 | Saves/restores all path/value pairs in the plugin state. |
| `mydsp` | 14258 | The actual EchoMatrix DSP (six delays, matrix, smoothers). |
| `FaustPlugInAudioProcessor` | 15966 | JUCE processor: lifecycle, parameters, state, buses. |
| `FaustPlugInAudioProcessorEditor` | 16046 | JUCE editor: generic `JuceGUI`, size, paint. |

The `mydsp` section also contains a static 65536-entry sine table
(`ftbl0mydspSIG0`) used by the LFO, and the six 524288-sample delay buffers.

## 3. Lifecycle

### Construction

`FaustPlugInAudioProcessor::FaustPlugInAudioProcessor()`:

1. Creates a temporary `mydsp` for `MidiMeta::analyse` and deletes it.
2. Creates the real DSP (`fDSP = std::make_unique<mydsp>()`).
3. Optionally creates MIDI/OSC/soundfile UIs depending on defines.
4. Calls `fDSP->buildUserInterface(&fStateUI)`.
   - This populates `fStateUI`'s path → zone and label → zone maps.
5. Calls `fDSP->buildUserInterface(&fParameterUI)`.
   - This adds 90 `AudioParameterFloat` objects to the processor.
6. If no state has been restored (`!fStateUI.fRestored`), calls
   `fDSP->instanceResetUserInterface()` to apply the default values.
7. Starts a 25 Hz timer.

`fStateUI` is a `MapUI` (no widgets). `fParameterUI` is a `GUI` whose items are
`FaustPlugInAudioParameterFloat` objects. The editor's `JuceGUI` is created
later, when the host opens the editor.

### `prepareToPlay`

```cpp
mydsp::classInit(int(sampleRate));     // fills the sine table
fDSP->instanceConstants(int(sampleRate));
fDSP->instanceClear();
```

If the DSP sample type or channel count does not match the JUCE buffer, the
processor wraps `fDSP` in `dsp_sample_adapter` and/or `dsp_adapter`. With
`-single` and the fixed stereo bus layout, this normally does not happen.

### `processBlock`

```cpp
fDSP->compute(-1, buffer.getNumSamples(),
              (FAUSTFLOAT**)buffer.getArrayOfReadPointers(),
              (FAUSTFLOAT**)buffer.getArrayOfWritePointers());
```

The DSP always has 2 inputs and 2 outputs. JUCE gives the processor stereo
buffers; the pointers are passed directly.

### UI timer

`FaustPlugInAudioProcessor::timerCallback()` calls `GUI::updateAllGuis()` every
40 ms (25 Hz). This walks every registered `GUI` (the editor's `JuceGUI` and
the `JuceParameterUI`) and calls `reflectZone()` on items whose zone changed.

Consequences:

- A user moving a generic-UI slider writes the Faust zone immediately and
  updates the same GUI immediately (`uiItem::modifyZone`).
- The host-facing `AudioProcessorParameter` is updated on the next timer tick,
  i.e. up to ~40 ms later, via `setValueNotifyingHost`.
- A future custom editor that writes zones directly should either use the
  `AudioProcessorParameter` API for immediate host notification, or call
  `GUI::updateAllGuis()` (or `processor.fParameterUI.updateAllZones()`)
  explicitly after writing.

## 4. Host parameters

### How they are created

`JuceParameterUI` is a `GUI` plus `PathBuilder`. Its `addHorizontalSlider`
does:

```cpp
fProcessor->addParameter(
    new FaustPlugInAudioParameterFloat(this, zone, buildPath(label), label,
                                       init, min, max, step));
```

Each parameter is an `AudioParameterFloat` with:

- **ID**: the full path from `PathBuilder::buildPath(label)`.
- **Name**: the short Faust label.
- **Range**: `min`..`max` (linear).
- **Default**: `init`.

`FaustPlugInAudioParameterFloat` overrides `setValue()` to write the Faust
zone, and `reflectZone()` to call `setValueNotifyingHost()` with the zone
value converted to 0..1. It does not use the Faust `[scale:*]` or `[unit:*]`
metadata.

### Parameter IDs

`PathBuilder::buildPath()`:

1. Starts with `/`.
2. Appends each enclosing group label, separated by `/`.
3. Appends the widget label.
4. Replaces every space with `_`.

Therefore the 90 IDs are:

```text
/EchoMatrix/Delays/Output_Gain
/EchoMatrix/Delays/Effect_Mix
/EchoMatrix/Delays/Delay_Time/DT_U0
...
/EchoMatrix/Delays/ModFreq/MF_U0
...
/EchoMatrix/Delays/ModDepth/MD_U0
...
/EchoMatrix/Delays/ModWave/MW_U0
...
/EchoMatrix/MatrixMixer/Unit_0_Out/U0_to_U0
...
/EchoMatrix/MatrixMixer/Unit_7_Out/U7_to_U7
```

The full list with ranges/defaults is in [`parameters.csv`](parameters.csv).

There is a second, unrelated path dialect in the generated file: the static
`FAUST_UIMACROS` / `FAUST_LIST_ACTIVES` block near the end of the file uses
paths such as:

```text
EchoMatrix/[1]Delays/[2]Delay Time/DT U0
```

Those include the `[n]` ordering markers and keep spaces. They are **not** the
host parameter IDs and must not be used as preset keys. Use the `PathBuilder`
IDs above (leading `/`, underscores, no ordering markers).

### Parameter ranges are linear

This is important for both host automation and a future custom GUI:

- `DT U0` is a host parameter from 0 to 2000 (linear), even though the generic
  UI shows an exponential-looking knob.
- `MF U0` is 0..10 linear.
- `MD U0` is 0..0.8 linear.
- `MW U0` is 0..1 linear.
- Matrix gains are 0..1 linear.

The `[unit:ms]` metadata is also not passed to the host parameter. Only the
generic editor uses it.

If a future design needs true exponential host automation, it must either:

- create parameters with a `NormalisableRange` that has a skew/exp transform,
  or
- keep linear host parameters and apply the exponential mapping in the UI
  (and document that automation is linear).

The current behavior is linear everywhere except the knob's visual skew.

### Parameter order

`fParameterUI` is built from `buildUserInterface`, which emits controls in the
order of the Faust code and the label ordering markers:

1. `Output Gain`
2. `Effect Mix`
3. `DT U0..U5`
4. `MF U0..U5`
5. `MD U0..U5`
6. `MW U0..U5`
7. matrix `U0 to U0..U7`, then `U1 ...`, through `U7 to U7`

The static `FAUST_LIST_ACTIVES` macro near the end of the file shows the same
order and is a convenient reference.

### MIDI

The VS2019 project defines `MIDICTRL`, which compiles the Faust MIDI UI
handler. However, the JUCE plugin characteristics have `pluginWantsMidiIn="0"`,
so `acceptsMidi()` returns false and hosts will not send MIDI. The handler is
effectively dormant. For a delay effect this is fine.

## 5. State and presets today

### Host session state

`FaustPlugInAudioProcessor::getStateInformation()` delegates to
`fStateUI.getStateInformation(destData)`. `JuceStateUI` writes a flat binary
stream:

```text
repeat:
    string path          (JUCE MemoryOutputStream::writeString)
    float  value         (or double if FAUSTFLOAT is double)
until an empty path is read
```

`setStateInformation()` reads the same format and calls
`MapUI::setParamValue(path, value)`.

What this gives you:

- **Host session save/load works.** The host stores the plugin chunk and
  restores all 90 values.
- **Host preset save/load works at the chunk level.** A VST3 host can save the
  plugin state as a preset and restore it.
- **No versioning, no count, no validation.** The stream is just path/value
  pairs. If the set of paths changes, old states silently ignore unknown paths
  and leave new paths at their current/default values.
- **The custom editor adds an in-plugin preset manager.** It embeds 125 factory
  presets in `EchoMatrixFactoryPresets.h`, saves/loads XML preset files under
  `%APPDATA%\EchoMatrix\Presets\<Category>`, and filters the preset list by
  category.
- **No host factory programs.** `getNumPrograms()` still returns 1;
  `getProgramName()` returns an empty string; `setCurrentProgram()` is a no-op.
  The in-plugin presets are independent of the host program list.

### `fStateUI.fRestored`

`JuceStateUI` sets `fRestored = true` in `setStateInformation()`. The processor
constructor uses this to decide whether to call
`instanceResetUserInterface()`:

- If the host restored a state, keep the restored values.
- If not, apply the Faust defaults.

This is also the flag passed to `JuceGUI` in the editor constructor
(`fJuceGUI(!p.fStateUI.fRestored)`), so the editor is built with the right
initial values.

### Important detail for a preset implementation

`fStateUI` is a `MapUI`, not a `GUI`. It has the authoritative path → zone map
and simple `getParamValue` / `setParamValue` methods. A preset manager can:

1. Read all values: iterate `fStateUI.getMap()`.
2. Write all values: call `fStateUI.setParamValue(path, value)` for each.
3. Notify the host: call `processor.fParameterUI.updateAllZones()` or
   `GUI::updateAllGuis()`, or write through the `AudioProcessorParameter`
   objects instead.

Using `fStateUI` directly is the smallest change. Using host parameters is
better for automation semantics.

## 6. The generic editor (unused in the current build)

The generated `FaustPlugInAudioProcessorEditor` is still compiled but no longer
returned by `createEditor()`. The current editor is
`EchoMatrixCustomEditor`.

`FaustPlugInAudioProcessorEditor`:

```cpp
FaustPlugInAudioProcessorEditor(FaustPlugInAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p), fJuceGUI(!p.fStateUI.fRestored)
{
    p.fDSP->buildUserInterface(&fJuceGUI);
    addAndMakeVisible(fJuceGUI);
    auto size = fJuceGUI.getSize();
    setSize(size.getWidth(), size.getHeight());
}
```

- The editor owns `JuceGUI fJuceGUI`.
- `JuceGUI` builds tabs, boxes, sliders, labels, and knobs from the Faust UI
  callbacks.
- The editor is sized to the recommended size computed by the layout.
- `paint()` fills the background white.
- `resized()` stretches the `JuceGUI` to the editor bounds.

The UI hierarchy is:

```text
EchoMatrix (tab box)
├── Delays (vertical box, shown as a tab)
│   ├── Output Gain
│   ├── Effect Mix
│   ├── Delay Time: DT U0..U5
│   ├── ModFreq: MF U0..U5
│   ├── ModDepth: MD U0..U5
│   └── ModWave: MW U0..U5
└── MatrixMixer (horizontal box, shown as a tab)
    ├── Unit 0 Out: U0 to U0..U7
    ├── ...
    └── Unit 7 Out: U7 to U0..U7
```

`JuceGUI` treats any direct child box of a tab box as a tab. This is why the
`v:`/`h:` pages appear as tabs even though they are not declared with `t:`.

### Visual details

- Tabs are `deepskyblue` (manual change).
- Sliders with `[style:knob]` are rotary.
- Delay time, mod frequency, and mod depth use `setSkewFactor(0.5)`; log
  controls use `1.5`.
- The value converter is linear, so the skew affects knob position, not the
  underlying value mapping.
- The editor is not resizable in the generated code (`setResizable` is not
  called); it opens at the recommended size.

## 7. Manual edits in the checked-in file

These are the deltas from stock Faust 2.32.16 `juce-plugin.cpp` output that
matter for future regeneration.

### 7.1 Linear value converter

Around line 3738, `uiConverter` has the stock scale selection commented out
and always uses `LinearValueConverter`:

```cpp
/* !NOTE! CHANGED: ... */
fConverter = new LinearValueConverter(umin, umax, fmin, fmax);
```

Effect: `[scale:exp]` and `[scale:log]` do not alter the value mapping; the
DSP and host see linear values.

### 7.2 Knob skew

Around line 9603:

```cpp
case MetaDataUI::kLog: fSlider.setSkewFactor(1.5); break;
case MetaDataUI::kExp: fSlider.setSkewFactor(0.5); break;
```

Effect: visual knob response only.

### 7.3 Tab colour

Around line 10702:

```cpp
juce::TabbedComponent::addTab(comp->getName(), juce::Colours::deepskyblue, comp, true);
```

Effect: readable tab labels; stock white was hard to read.

### 7.4 Stereo bus layout

Around line 16187, `getBusesProperties()` returns a fixed stereo input/output:

```cpp
return BusesProperties()
    .withInput("Input", juce::AudioChannelSet::stereo(), true)
    .withOutput("Output", juce::AudioChannelSet::stereo(), true);
```

The stock conditional block is commented out above it. Effect: VST3 sees a
stereo effect with matching input/output buses.

### 7.5 What is *not* edited

The DSP class, parameter creation, state format, and timer are stock Faust
2.32.16. The modal `JuceGUI` is stock except for the three UI edits above.

## 8. Custom editor hook (current build)

The checked-in generated file now contains:

```cpp
#include "EchoMatrixCustomEditor.h"

juce::AudioProcessorEditor* FaustPlugInAudioProcessor::createEditor()
{
    return new EchoMatrixCustomEditor (*this);
}
```

`EchoMatrixCustomEditor` uses the public `processor.fStateUI` map and
`processor.fParameterUI` to read/write zones and notify host parameters. It
does not change the DSP, parameter IDs, or the existing `JuceStateUI`
path/value state format. The custom preset manager writes all 90 path/value
pairs to XML and resets to the Faust defaults before applying a preset. Factory
catalog XML is embedded and parsed through the same path as user files.

Tempo sync adds a small manual wrapper layer:

- `EchoMatrixSync.h` defines the sync state and note-division math.
- `FaustPlugInAudioProcessor` caches host BPM from
  `getPlayHead()->getCurrentPosition()` in `process()`.
- Its existing 25 Hz `timerCallback()` writes synced delay times into the
  existing `DT_Ux` zones and then calls `GUI::updateAllGuis()`.
- `getStateInformation()` appends six `/EchoMatrix/Sync/State_U0..U5`
  pseudo-paths. `JuceStateUI` ignores unknown paths, so the extension is
  backward compatible with old sessions.
- After those paths it writes an empty path (the format's terminator) followed
  by private editor metadata: an `EchoMatrixPreset` marker and the current
  preset name. `JuceStateUI` stops at the empty path, so older builds and hosts
  ignore the trailing block while the custom editor restores the name.

When regenerating `FaustPluginProcessor.cpp`, re-add the include and the
`createEditor()` return statement, plus the tempo-sync members/state hooks
described above, or move these hooks into a custom Faust architecture file.

The processor also applies the Init patch at construction when no host state
has been restored, using `EchoMatrixPatch::basicStereoDelay()` from
`EchoMatrixCustomEditor.h`, and sets the preset name to `Init`. This makes the
initial sound independent of whether the editor is created.

## 9. Gotchas and risks

- **Parameter paths are the state format.** Renaming a group or label changes
  the host parameter ID and the state key. Old sessions/presets will not map to
  the new control. This is the single biggest compatibility risk for a custom
  GUI or a DSP revision.
- **`getTailLengthSeconds()` is 0.** A 2-second delay with feedback has a real
  tail; hosts may truncate it. Fix this before distributing a new build.
- **No factory programs.** `getNumPrograms()` = 1 and program names are empty.
  VST3 hosts will still save the chunk, but there is no program list.
- **State restore does not immediately sync host parameter caches.** The zones
  are set, and the 25 Hz timer eventually calls `reflectZone()` on the
  `JuceParameterUI` items. If the host queries a parameter immediately after
  restore, it may see the old cached value for up to ~40 ms.
- **Generic UI parameter changes are delayed to the host.** Same 25 Hz timer.
  This is acceptable for a delay but worth knowing for automation recording.
- **No output limiter.** Matrix feedback can overload; the output gain is
  post-matrix.
- **The editor is not resizable.** A custom GUI can change that.
- **The generated file is huge and regenerated.** Prefer putting custom code
  in a separate header/source and including it, rather than editing hundreds
  of lines in the generated file. If you regenerate, re-apply the four edits
  or move them into a custom architecture.
- **Faust 2.32.16 is old.** Newer Faust versions have a different
  `faust2juce` architecture (custom editor hook, preset JSON support, CMake,
  potentially different parameter IDs). Migrating is a project, not a
  drop-in replacement.
