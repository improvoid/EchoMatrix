# EchoMatrix — engineering notes

These notes document the EchoMatrix repository and the Faust DSP it contains.
They are written so that the DSP, the generated JUCE plugin, and the eventual
custom-GUI/preset work can be understood without re-reading the 638 KB
generated C++ file.

Start a new working session with [`../AGENTS.md`](../AGENTS.md); it summarises
the architecture, invariants, change playbooks, and build/test commands, then
points back into these documents.

**Status:** the custom editor, preset manager, patch templates, delay
copy/paste and add-tap tools, constrained random patch generator, per-delay
host-tempo sync, and Release VST3 are implemented and built. The factory
catalog now contains 125 strict-stereo presets across Delay, Chorus, Rhythmic,
SpecialFX, and All Six. See [`presets.md`](presets.md) for the catalog and
[`implementation-notes.md`](implementation-notes.md) for what shipped, the
build fixes, and the pluginval results.

## What this repository is

EchoMatrix is a stereo audio effect written in Faust and exported to a JUCE
VST3/AU/Standalone plugin. It was submitted to the KVR Developer Challenge
2021 by [ImprovOid](https://improvoid.github.io/).

The effect is inspired by the Yamaha UD Stomp used by Allan Holdsworth:

- six delay lines,
- each delay can be modulated by a morphing LFO,
- an 8 × 8 feedback/routing matrix connects the six delay outputs, the stereo
  input, and the stereo output,
- the matrix is the routing mechanism; a global Effect Mix crossfade and Output
  Gain follow the matrix.

The `.dsp` source is small (108 lines) because the delay lines and the matrix
are generated algorithmically with `par(...)` and recursion.

## Repository layout

| Path | Purpose |
| --- | --- |
| `EchoMatrix.dsp` | The complete DSP source. This is the source of truth for the algorithm. |
| `EchoMatrix/FaustPluginProcessor.cpp` | Generated C++ (Faust 2.32.16) plus the JUCE plugin wrapper. Contains the DSP, generic JUCE UI, host parameters, state save/restore, and the include/hook for the custom editor. |
| `EchoMatrix/EchoMatrixCustomEditor.h` | Custom editor: 3D cloud, inspector, 8 × 8 matrix grid, preset manager, templates, copy/paste, add-tap, random patch generator, tempo sync UI. |
| `EchoMatrix/EchoMatrixFactoryPresets.h` | Generated embedded catalog of 125 factory preset XML documents. |
| `presets/` | Readable source XML for the factory catalog, one folder per category. |
| `scripts/generate-presets.py` | Validates the catalog and regenerates the XML/embedded header. |
| `EchoMatrix/EchoMatrixSync.h` | Shared tempo-sync state and note-division math used by the processor and editor. |
| `EchoMatrix/EchoMatrix.jucer` | Projucer project. Builds VST3, AU, and Standalone (not VST2). |
| `EchoMatrix/Builds/VisualStudio2019/` | The Windows solution/projects (`echomatrix.sln`). |
| `EchoMatrix/JuceLibraryCode/` | Projucer-generated JUCE headers for this project. |
| `EchoMatrix/Install/` | Pre-built Windows/macOS installers and plugin binaries. |
| `<repo>/JUCE` | Local JUCE SDK link/copy, discovered by the scripts and ignored by git. |
| `scripts/common.ps1` | Shared JUCE/MSBuild/Projucer discovery. |
| `scripts/setup-juce.ps1` | Creates the local `JUCE` link from `JUCE_DIR` or a discovered SDK. |
| `scripts/build.ps1` | Portable Release/Debug build wrapper (optional Projucer regeneration). |
| `scripts/start-test.ps1` | Generates an AudioPluginHost graph and launches EchoMatrix VST3 with its editor open. |
| `Start-EchoMatrix-Test.cmd` | Double-clickable wrapper for the test script. |
| `Images/` | Screenshots and signal-flow diagrams used by the README. |
| `docs/parameters.csv` | Machine-readable map of all 90 DSP controls (IDs, ranges, defaults, matrix source/destination). |

## The five most important things to know

1. **The matrix is source → destination.** A knob labelled `Ui to Uj` sends
   unit `i` into unit `j`. The UI groups are named `Unit i Out` (the source),
   and each group contains the eight destinations. `U0..U5` are delays,
   `U6` is the left channel, `U7` is the right channel.
2. **The raw DSP defaults are silent; Init loads a basic stereo delay.** All 64
   matrix gains default to 0. The Init preset applies two delay lines with
   feedback and dry paths, so the plugin is audible on first open.
3. **Feedback has an extra one-sample delay.** The Faust `~` recursion puts
   one sample of delay in the feedback path, in addition to each delay line.
   The matrix reads the previous sample's delay outputs.
4. **Host state and in-plugin presets both work.** The generated
   `JuceStateUI` writes every parameter path/value pair in
   `getStateInformation()`. The custom editor adds XML preset save/load in
   `%APPDATA%\EchoMatrix\Presets`. Host programs are still not exposed
   (`getNumPrograms()` returns 1).
5. **The checked-in C++ is generated code with manual edits.** It was produced
   with Faust 2.32.16 and then patched by hand (linear value converters, knob
   skew, tab colour, stereo bus layout). It now also includes
   `EchoMatrixCustomEditor.h` and returns the custom editor from
   `createEditor()`. Regenerating from `.dsp` will lose those edits unless they
   are re-applied.

## Documents

| Document | Contents |
| --- | --- |
| [`../AGENTS.md`](../AGENTS.md) | Startup briefing for a new session: architecture, invariants, change playbooks, build/test commands, and known issues. |
| [`tutorial.md`](tutorial.md) | User tutorial: installation, interface tour, matrix basics, first patch, modulation, sync, presets, morphing, templates, randomizer, recipes, troubleshooting, reference. |
| [`faust-language-notes.md`](faust-language-notes.md) | The Faust syntax and library functions used by EchoMatrix, with links to the official docs. |
| [`echomatrix-dsp.md`](echomatrix-dsp.md) | Full reverse-engineering of the DSP: signal flow, matrix mathematics, delay/modulation, parameters, memory, stability. |
| [`generated-juce-plugin.md`](generated-juce-plugin.md) | How the generated C++ is structured, how parameters and state work today, and what that means for presets. |
| [`build-and-vst3.md`](build-and-vst3.md) | How the VST3 is generated/built, the successful build setup, and alternative build paths. |
| [`future-custom-gui-presets.md`](future-custom-gui-presets.md) | Design notes for the stated future objective (custom GUI + preset save + VST3), without implementing it yet. |
| [`3d-gui-concept.md`](3d-gui-concept.md) | The rotatable 3D delay-cloud concept and the implemented v1 design. |
| [`presets.md`](presets.md) | Factory catalog, category schema, storage paths, stereo contract, and generation/validation workflow. |
| [`implementation-notes.md`](implementation-notes.md) | What shipped, build fixes, pluginval results, and known limitations. |
| [`references.md`](references.md) | Official Faust/JUCE/VST3 links and version notes. |
| [`parameters.csv`](parameters.csv) | All 90 controls in CSV form. |

## Quick DSP summary

```text
L,R in ──► rows 6,7 ─┐
                     ├─► 8×8 matrix G ─► columns 0..5 ─► 6 × fdelay2 ─┐
rows 0..5 = delay out┘                    │                             │
                                          └─ columns 6,7 ─► × gain ─► L,R out
        ▲                                                               │
        └──────────────────── feedback (one-sample delay) ◄─────────────┘
```

The matrix equation is:

```text
y[j] = Σ(i=0..7) G[i][j] * x[i]
x = [delay0_out .. delay5_out, L_in, R_in]
out_L = outputGain * y[6]
out_R = outputGain * y[7]
```

See [`echomatrix-dsp.md`](echomatrix-dsp.md) for the exact delay and
modulation formulas.

## Documentation conventions

- **Units** are the UI units: milliseconds for delay time, Hz for modulation
  frequency, linear gain for depths and matrix gains.
- **Unit numbers** are zero-based, matching the Faust labels and the UI:
  `U0..U5` delays, `U6` left, `U7` right.
- **Parameter ID** means the host-facing JUCE parameter ID produced by the
  generated `PathBuilder`: a leading `/`, group names with spaces replaced by
  underscores. Example: `/EchoMatrix/Delays/Delay_Time/DT_U0`.
- **Label** means the short Faust label, e.g. `DT U0`.
- The checked-in generated file is `EchoMatrix/FaustPluginProcessor.cpp`.
  Line numbers in these notes refer to that file at the time of writing but
  may move if the file is regenerated.
