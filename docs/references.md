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

The project uses JUCE 6.0.8. JUCE 6 introduced the splash screen and a
GPL/commercial dual license; check the license before distributing a modified
build.

## VST3

- VST 3 developer portal: <https://steinbergmedia.github.io/vst3_dev_portal/>
- VST3 SDK: <https://github.com/steinbergmedia/vst3sdk>
- VST3 preset/state concepts:
  <https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Parameters+Automation/Index.html>
- VST3 plugin locations:
  - Windows: `C:\Program Files\Common Files\VST3`
  - macOS: `/Library/Audio/Plug-Ins/VST3`
  - Linux: `~/.vst3` or `/usr/lib/vst3`

JUCE 6.0.8 bundles a VST3 SDK under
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

- JUCE 6.0.8 SDK: `C:\Projects_Audio\JUCE_6`
- Projucer 6.0.8: `C:\Projects_Audio\JUCE_6\Projucer.exe`
- JUCE 7.0.10 Projucer: `C:\Apps\JUCE\Projucer.exe`
- ASIO SDK: `C:\SDKs\ASIOSDK2.3.2\common`
- Visual Studio 2022 Community, MSBuild 17.9.5, MSVC v143 (14.37/14.39)
- Windows SDK: 10.0.22621 (among others)
- VST3 SDK: bundled inside `C:\Projects_Audio\JUCE_6\modules\juce_audio_processors\format_types\VST3_SDK`
- The `.jucer`/`.vcxproj` reference `C:\JUCE\modules`, which is absent; see
  [`build-and-vst3.md`](build-and-vst3.md) for fixes.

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
| Plugin version | 1.0.0 | `JUCE_APP_VERSION=1.0.0`, plugin code `5894`. |
| Faust libraries | 0.1 / 0.0 / 2.3 | As declared in `mydsp::metadata()`; these are the versions bundled with Faust 2.32.16. |

Current Faust (as of the time of writing) is 2.8x. Current JUCE is 8.x. Do not
assume the current docs match the generated code line-for-line.
