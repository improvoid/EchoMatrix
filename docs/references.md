# References and versions

Official documentation used to understand EchoMatrix. Links are grouped by
topic. The repository was written against Faust 2.32.16 and JUCE 6.0.8; current
online docs may describe newer behavior.

## Project

- ImprovOid project page: <https://improvoid.github.io/>
- EchoMatrix repository: <https://github.com/improvoid/EchoMatrix>
- EchoMatrix DSP source: <https://github.com/improvoid/EchoMatrix/blob/main/EchoMatrix.dsp>
- KVR Developer Challenge 2021 submission (linked from the project page).

## Faust language and compiler

- Faust manual home: <https://faustdoc.grame.fr/manual/>
- Faust syntax (full language reference):
  <https://faustdoc.grame.fr/manual/syntax/>
  - Diagram composition (`:`, `,`, `<:`, `:>`, `~`):
    <https://faustdoc.grame.fr/manual/syntax/#diagram-composition-operations>
  - `par` iteration:
    <https://faustdoc.grame.fr/manual/syntax/#par-iteration>
  - Primitives:
    <https://faustdoc.grame.fr/manual/syntax/#primitives>
  - UI primitives:
    <https://faustdoc.grame.fr/manual/syntax/#user-interface-primitives-and-configuration>
  - UI label paths and variable parts:
    <https://faustdoc.grame.fr/manual/syntax/#labels-as-pathnames>
    and
    <https://faustdoc.grame.fr/manual/syntax/#variable-parts-of-a-label>
  - UI metadata (`style`, `scale`, `unit`, `tooltip`, `hidden`):
    <https://faustdoc.grame.fr/manual/syntax/#ui-label-metadata>
  - Smoothing note (`si.smoo`):
    <https://faustdoc.grame.fr/manual/syntax/#smoothing>
- Faust compiler options:
  <https://faustdoc.grame.fr/manual/options/>
- `faust2[...]` tools (including `faust2juce`):
  <https://faustdoc.grame.fr/manual/tools/>
- Architecture files:
  <https://faustdoc.grame.fr/manual/architectures/>
- Faust IDE: <https://faustide.grame.fr/>
- Faust online editor: <https://fausteditor.grame.fr/>
- Faust libraries home: <https://faustlibraries.grame.fr/>

## Faust libraries used by EchoMatrix

- `delays.lib`:
  <https://faustlibraries.grame.fr/libs/delays/>
  - `de.fdelay2`:
    <https://faustlibraries.grame.fr/libs/delays/#defdelayn>
  - Lagrange interpolation:
    <https://faustlibraries.grame.fr/libs/delays/#lagrange-interpolation>
- `oscillators.lib`:
  <https://faustlibraries.grame.fr/libs/oscillators/>
  - `os.lf_saw`:
    <https://faustlibraries.grame.fr/libs/oscillators/#oslf_saw-ossaw1>
  - `os.oscsin`:
    <https://faustlibraries.grame.fr/libs/oscillators/#ososcsin>
- `signals.lib`:
  <https://faustlibraries.grame.fr/libs/signals/>
  - `si.smoo`:
    <https://faustlibraries.grame.fr/libs/signals/#sismoo>
  - `si.smooth`:
    <https://faustlibraries.grame.fr/libs/signals/#sismooth>
- `maths.lib`:
  <https://faustlibraries.grame.fr/libs/maths/>
  - `ma.SR`:
    <https://faustlibraries.grame.fr/libs/maths/#masr>

## Faust JUCE architecture

- `faust2juce` README (current):
  <https://github.com/grame-cncm/faust/tree/master-dev/architecture/juce>
- Raw README:
  <https://raw.githubusercontent.com/grame-cncm/faust/master-dev/architecture/juce/README.md>
- Current README sections relevant to this project:
  - Custom editor (`FAUST_CUSTOM_EDITOR`)
  - Presets as host programs (`-presets <file.json>`)
  - Host parameters and `FAUST_JUCE_FULLPATH_IDS`
  - Tail/latency metadata (`declare tail_sec`, `declare latency_*`)
  - CMake build
- Faust repository:
  <https://github.com/grame-cncm/faust>
- `faust2juce` source (shell script):
  <https://github.com/grame-cncm/faust/blob/master-dev/tools/faust2appls/faust2juce>

Version note: the checked-in generated file uses the 2.32.16 architecture.
Current `faust2juce` has a different custom-editor hook and preset support, so
its README is a guide for a migration, not a description of this exact file.

## JUCE

- JUCE home: <https://juce.com/>
- JUCE documentation: <https://docs.juce.com/master/>
- `AudioProcessor`: <https://docs.juce.com/master/classjuce_1_1AudioProcessor.html>
- `AudioProcessorParameter`:
  <https://docs.juce.com/master/classjuce_1_1AudioProcessorParameter.html>
- `AudioProcessorValueTreeState`:
  <https://docs.juce.com/master/classjuce_1_1AudioProcessorValueTreeState.html>
- Parameter tutorial:
  <https://docs.juce.com/master/tutorial_audio_parameter.html>
- Projucer: <https://juce.com/projucer>
- `pluginval` (plugin validator): <https://github.com/Tracktion/pluginval>

The project currently builds with JUCE 8.0.0. JUCE is licensed under the
GPL/commercial dual license (and AGPLv3 in JUCE 8); check the license before
distributing a modified build. The historical JUCE 6.0.8 build notes are kept
in [`implementation-notes.md`](implementation-notes.md) and
[`build-and-vst3.md`](build-and-vst3.md).

## VST3

- VST 3 developer portal: <https://steinbergmedia.github.io/vst3_dev_portal/>
- VST3 SDK: <https://github.com/steinbergmedia/vst3sdk>
- VST3 preset/state concepts:
  <https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Parameters+Automation/Index.html>
- VST3 plugin locations:
  - Windows: `%CommonProgramFiles%\VST3`
  - macOS: `/Library/Audio/Plug-Ins/VST3`
  - Linux: `~/.vst3` or `/usr/lib/vst3`

JUCE bundles a VST3 SDK under
`modules/juce_audio_processors/format_types/VST3_SDK`, so a separate SDK
download is not required for this project.

## DSP references

- Yamaha UD Stomp (the inspiration mentioned by the author): the original
  product documentation is not linked from the project page; search for
  "Yamaha UD Stomp" if needed.
- Allan Holdsworth's use of multiple short modulated delays is described in
  the project page and in interviews; the EchoMatrix README summarizes the
  intent.
- Fractional delay / Lagrange interpolation:
  - Timo I. Laakso et al., "Splitting the Unit Delay — Tools for Fractional
    Delay Filter Design", IEEE Signal Processing Magazine, 1996.
  - Philippe Depalle and Stephan Tassart, "Fractional Delay Lines using
    Lagrange Interpolators", ICMC 1996.
- One-pole smoothing: Julius O. Smith, "Introduction to Digital Filters"
  (CCRMA), and the `si.smooth` docs above.
- Feedback delay networks / matrix mixers: the EchoMatrix matrix is a general
  feedback matrix; the stability discussion in
  [`echomatrix-dsp.md`](echomatrix-dsp.md) is a practical summary, not a formal
  FDN design.

## Local environment references

These are machine-specific and may change:

- JUCE SDK: discovered through `JUCE_DIR`, then linked locally as
  `<repo>/JUCE` by `scripts/setup-juce.ps1`. The current desktop has JUCE 8.0.0
  installed under the standard audio-projects folder.
- Projucer: `<JUCE>/Projucer.exe` (or set `PROJUCER_PATH`).
- Visual Studio 2022 Community, MSVC v143.
- Windows SDK: 10.0 (latest installed).
- ASIO SDK: not required; ASIO is disabled by default.
- pluginval 1.0.4: `%LOCALAPPDATA%\Programs\pluginval\pluginval.exe` (added to
  the user PATH).
- VST3 SDK: bundled inside
  `<JUCE>/modules/juce_audio_processors/format_types/VST3_SDK`.
- The `.jucer` and generated projects use relative `../JUCE/modules` paths, so
  the repository works from any drive. See
  [`build-and-vst3.md`](build-and-vst3.md) for the build scripts.

## Licensing note

The repository contains several license statements that should be reconciled
before distributing a modified binary:

- `EchoMatrix.dsp` declares `license "BSD"`.
- The repository `LICENSE` file is GNU GPL v3.
- The generated Faust JUCE architecture section is GPL v3 with a special
  exception for linking, and the JUCE 6 framework itself is dual-licensed
  (GPL or commercial).
- The website and README describe the project as open source.

This is a documentation note, not legal advice. Decide which license applies to
the DSP, the generated architecture, and the JUCE build before publishing a new
VST3.

## Version history relevant to this repo

| Component | Version in repo | Notes |
| --- | --- | --- |
| Faust | 2.32.16 | Generated with `-a .../juce-plugin.cpp -lang cpp -es 1 -single -ftz 0`. |
| JUCE | 6.0.8 | `.jucer` generated by Projucer 6.0.8; `JUCE_PROJUCER_VERSION 0x60008`. |
| VST3 SDK | 3.6.x | Bundled with JUCE 6.0.8. |
| Plugin version | 2.0.0 | `JUCE_APP_VERSION=2.0.0`, plugin code `5894`. |
| Faust libraries | 0.1 / 0.0 / 2.3 | As declared in `mydsp::metadata()`; these are the versions bundled with Faust 2.32.16. |

Current Faust (as of the time of writing) is 2.8x. Current JUCE is 8.x. Do not
assume the current docs match the generated code line-for-line.
