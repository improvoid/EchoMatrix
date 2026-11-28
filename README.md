# EchoMatrix
EchoMatrix Faust DSP and VST
Click on the EchoMatrix.dsp file to see the Faust Code

## Documentation

Engineering notes for the DSP and the generated JUCE/VST3 wrapper are in
[`docs/`](docs/):

- [Overview and repository map](docs/README.md)
- [Faust language notes](docs/faust-language-notes.md)
- [DSP analysis: matrix, delays, modulation, stability](docs/echomatrix-dsp.md)
- [Generated JUCE plugin: parameters, state, manual edits](docs/generated-juce-plugin.md)
- [Building and generating the VST3](docs/build-and-vst3.md)
- [Future custom GUI and preset design notes](docs/future-custom-gui-presets.md)
- [3D delay-cloud GUI concept](docs/3d-gui-concept.md)
- [Implementation notes and test results](docs/implementation-notes.md)
- [References and versions](docs/references.md)
- [All 89 parameters (CSV)](docs/parameters.csv)

## Current build

The custom editor is implemented in
[`EchoMatrix/EchoMatrixCustomEditor.h`](EchoMatrix/EchoMatrixCustomEditor.h):
a rotatable 3D delay cloud, docked parameter inspector, 8 × 8 matrix grid, and
XML preset manager with factory presets.

Release VST3 built and installed for testing at:

```text
C:\Program Files\Common Files\VST3\ImprovOid\echomatrix.vst3
```

Validated with pluginval 1.0.4 at strictness 10: **SUCCESS**. See
[`docs/implementation-notes.md`](docs/implementation-notes.md) for the build
command, test details, and known limitations.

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

The script automatically selects the newest available EchoMatrix binary, so it
works while a DAW has the installed copy loaded, and builds a temporary
`.filtergraph` for the host.
