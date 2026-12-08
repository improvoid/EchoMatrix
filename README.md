# EchoMatrix
EchoMatrix Faust DSP and VST
Click on the EchoMatrix.dsp file to see the Faust Code

## Documentation

Engineering notes for the DSP and the generated JUCE/VST3 wrapper are in
[`docs/`](docs/):

- [Agent startup guide](AGENTS.md)
- [User tutorial: install, interface, matrix, presets, morph, recipes](docs/tutorial.md)
- [Overview and repository map](docs/README.md)
- [Faust language notes](docs/faust-language-notes.md)
- [DSP analysis: matrix, delays, modulation, stability](docs/echomatrix-dsp.md)
- [Generated JUCE plugin: parameters, state, manual edits](docs/generated-juce-plugin.md)
- [Building and generating the VST3](docs/build-and-vst3.md)
- [Future custom GUI and preset design notes](docs/future-custom-gui-presets.md)
- [3D delay-cloud GUI concept](docs/3d-gui-concept.md)
- [Presets and the factory catalog](docs/presets.md)
- [Implementation notes and test results](docs/implementation-notes.md)
- [References and versions](docs/references.md)
- [All 90 parameters (CSV)](docs/parameters.csv)

## Current build

The custom editor is implemented in
[`EchoMatrix/EchoMatrixCustomEditor.h`](EchoMatrix/EchoMatrixCustomEditor.h)
and provides:

- a rotatable 3D delay cloud and an 8 × 8 matrix grid,
- a docked inspector for delay, modulation, connection, and output-gain editing,
- an XML preset manager with 125 factory presets across Delay, Chorus, Rhythmic,
  SpecialFX, and All Six categories, plus category-filtered user presets,
- structural templates with replace, keep-times, keep-modulation, and
  merge-routing modes,
- delay copy/paste, duplicate, and add-tap tools,
- a constrained random patch generator with undo and section locks,
- a single-control preset morph that blends any two presets from 0 % A to
  100 % B,
- per-delay host-tempo sync with note divisions from 1/32 to 1 bar.

Tempo sync keeps following the host tempo while the editor is closed: the
processor caches the playhead BPM and applies synced delay times on its 25 Hz
timer. If the host exposes no tempo, the UI falls back to 120 BPM. Synced
delays override host automation of the raw delay-time parameter; turn sync off
to automate the time in milliseconds.

## Building

The build is drive-independent: the project references JUCE through the
repository-local `JUCE` link, never through a hard-coded drive letter. The
scripts locate JUCE, MSBuild, and Projucer at runtime.

Prerequisites:

- JUCE 8 with its `modules` folder (set `JUCE_DIR` if it is not in a common
  location, or pass `-JuceDir`).
- Visual Studio 2022 with the C++ desktop workload / MSVC v143.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\setup-juce.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1
```

`setup-juce.ps1` creates a local `JUCE` junction/copy pointing at the SDK found
through `JUCE_DIR` or the usual locations. `build.ps1` regenerates the project
with `-Regenerate`, does a clean build with `-Clean`, and supports
`-Configuration Debug|Release`.

Release outputs (the folder keeps its historical `VisualStudio2019` name; the
projects use the `v143` toolset and build in Visual Studio 2022):

```text
EchoMatrix\Builds\VisualStudio2019\x64\Release\VST3\echomatrix.vst3
EchoMatrix\Builds\VisualStudio2019\x64\Release\Standalone Plugin\echomatrix.exe
```

The built VST3 is not copied into the system folder automatically. To replace
an installed build, copy it to:

```text
%CommonProgramFiles%\VST3\ImprovOid\echomatrix.vst3
```

ASIO is disabled by default because the project no longer depends on a
machine-specific ASIO SDK path. To enable it, install the ASIO SDK, point the
Projucer `headerPath` at it, and set `JUCE_ASIO` back to `1`.

Validated with pluginval 1.0.4 at strictness 10: **SUCCESS**. See
[`docs/implementation-notes.md`](docs/implementation-notes.md) for history,
test details, and known limitations.

## Test environment

Launch the JUCE AudioPluginHost with EchoMatrix already inserted between the
audio input and output, and its editor opened:

```bat
Start-EchoMatrix-Test.cmd
```

or:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\start-test.ps1
```

Options:

- `-Standalone` launches the standalone app instead of the VST3 host.
- `-NoEditor` loads the graph without opening the plugin editor.
- `-HostPath <exe>` uses a specific AudioPluginHost build.
- `-VstPath <vst3>` uses a specific EchoMatrix VST3 binary.
- `-VstUid <hex>` overrides the VST3 class UID used in the graph.

The script automatically selects the newest available EchoMatrix binary, so it
works while a DAW has the installed copy loaded, and builds a temporary
`.filtergraph` for the host. It prefers an AudioPluginHost built from the same
JUCE SDK as the plugin because JUCE 8 changed the VST3 class-UID hash.
