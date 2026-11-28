# Building and generating the VST3

This document covers the build path for the checked-in project, what is
installed on this machine, and the gaps that must be fixed before a fresh VST3
can be built. It is a snapshot of the environment at the time these notes were
written; adjust paths if the machine changes.

## 1. What the project builds

`EchoMatrix/EchoMatrix.jucer` declares:

```xml
projectType="audioplug"
buildVST="0" buildVST3="1" buildAU="1" buildStandalone="1"
pluginName="EchoMatrix"
pluginManufacturer="ImprovOid"
pluginManufacturerCode="Manu"
pluginCode="5894"
pluginChannelConfigs="{2,2}"
pluginIsSynth="0"
pluginWantsMidiIn="0"
pluginVST3Category="Delay,Fx,Reverb"
```

So the intended outputs are:

- **VST3** (Windows and macOS)
- **AU** (macOS)
- **Standalone** application
- no VST2, no AAX in the current jucer configuration

The Windows solution is `EchoMatrix/Builds/VisualStudio2019/echomatrix.sln`
with three projects:

- `echomatrix - Shared Code`
- `echomatrix - VST3`
- `echomatrix - Standalone Plugin`

The VST3 target writes:

```text
EchoMatrix/Builds/VisualStudio2019/x64/<Debug|Release>/VST3/echomatrix.vst3
```

The repository also contains pre-built installers and binaries:

- `EchoMatrix/Install/Win10/echomatrix.vst3`
- `EchoMatrix/Install/EchoMatrixSetup.exe`
- `EchoMatrix/Install/MacOS/EchoMatrixMacOS.pkg` / `.zip` / `.dmg`
- `EchoMatrix/Install/AudioPluginHost.exe` (JUCE host for testing)

## 2. How the VST3 is produced

There are two stages:

1. **Faust → JUCE project.** `faust2juce` (or the Faust IDE export) compiles
   `EchoMatrix.dsp` with the `juce-plugin.cpp` architecture and writes:
   - `EchoMatrix.jucer`
   - `FaustPluginProcessor.cpp`
   - (in newer Faust versions) `CMakeLists.txt` and `JuceLibraryCode/`
2. **JUCE project → VST3.** Projucer reads the `.jucer`, generates the
   platform projects, and the C++ compiler builds the VST3 bundle.

The checked-in `FaustPluginProcessor.cpp` is stage 1's output with manual
edits. The checked-in `.jucer` and `Builds/` are stage 2's output.

### Faust side

The generated file records:

```text
-a /usr/local/share/faust/juce/juce-plugin.cpp
-lang cpp
-es 1
-single
-ftz 0
```

Equivalent local command, if `faust2juce` is installed:

```bash
faust2juce -jucemodulesdir /path/to/JUCE/modules EchoMatrix.dsp
```

On Windows, `faust2juce` is a shell script; the practical options are:

- use the [Faust IDE](https://faustide.grame.fr/) export, or
- install Faust in MSYS2 and run `faust2juce` from there, or
- run the Faust compiler directly and manage the JUCE project yourself.

The Faust IDE export flow (from the original project README):

1. Open <https://faustide.grame.fr/>.
2. Upload `EchoMatrix.dsp`.
3. Export → Platform `juce`, Architecture `plug-in`.
4. Compile.
5. Download `binary.zip` (rename it if desired).
6. Unzip into a project folder.

The resulting folder contains the `.jucer` and `FaustPluginProcessor.cpp`.
Do **not** overwrite the checked-in file blindly: it has the manual edits
listed in [`generated-juce-plugin.md`](generated-juce-plugin.md#7-manual-edits-in-the-checked-in-file),
and a newer Faust version may change parameter IDs and the generic UI.

### JUCE side

With the Projucer:

1. Open `EchoMatrix/EchoMatrix.jucer`.
2. Select the Visual Studio exporter (or Xcode on macOS).
3. Save/generate the project.
4. Open the solution.
5. Build `echomatrix - VST3` in Debug or Release.
6. The bundle is in `Builds/VisualStudio2019/x64/<config>/VST3/echomatrix.vst3`.

To test:

- Add the build output folder as a VST3 search path in a host, or copy the
  `.vst3` bundle to `C:\Program Files\Common Files\VST3`.
- Use the included `AudioPluginHost.exe` or any VST3 host.
- Rescan plugins after each build.

On macOS, the built products go to the Xcode output; copy the `.vst3` to
`/Library/Audio/Plug-Ins/VST3` and the `.component` to
`/Library/Audio/Plug-Ins/Components`.

## 3. Current machine state (important)

These are the relevant facts found on this machine:

| Item | State |
| --- | --- |
| JUCE 6.0.8 SDK | Present at `C:\Projects_Audio\JUCE_6` (matches the project's version). |
| Projucer 6.0.8 | `C:\Projects_Audio\JUCE_6\Projucer.exe`. |
| JUCE 7.0.10 Projucer | `C:\Apps\JUCE\Projucer.exe`; do not use it casually on a 6.0.8 project. |
| `C:\JUCE\modules` | **Present now** as a directory junction to `C:\Projects_Audio\JUCE_6`. |
| Visual Studio | VS2019 Professional (v142) and VS2022 Community (v143). |
| MSVC toolsets | v142 (VS2019) and v143 14.37/14.39 (VS2022). |
| Windows SDK | 10.0.17763 / 18362 / 19041 / 22621 available. |
| ASIO SDK | Present at `C:\SDKs\ASIOSDK2.3.2\common`. |
| VST3 SDK | Bundled with JUCE 6.0.8 under `modules/juce_audio_processors/format_types/VST3_SDK`. No separate VST3 SDK is required. |
| Faust CLI | No working installation found. `C:\Projects_Audio\faust_old\build\bin\faust.exe` exits with `0xC0000135` (missing DLL). |

### Resolved for the current build

The `.jucer` and generated `.vcxproj` files reference `C:\JUCE\modules`, and
the projects request `PlatformToolset v142`. For this build:

- `C:\JUCE` was created as a junction to `C:\Projects_Audio\JUCE_6`.
- The VS2019 Professional installation provides the v142 toolset, so no
  retargeting was needed.
- `JUCE_VST3_CAN_REPLACE_VST2=0` was added to the VS2019 definitions. Without
  it, JUCE 6.0.8's VST3 wrapper tries to include the VST2 compatibility header
  `pluginterfaces/vst2.x/vstfxstore.h`, which is not in the bundled VST3 SDK.

Successful Release build:

```powershell
& 'C:\Program Files (x86)\Microsoft Visual Studio\2019\Professional\MSBuild\Current\Bin\MSBuild.exe' `
  .\EchoMatrix\Builds\VisualStudio2019\echomatrix.sln `
  /m /p:Configuration=Release /p:Platform=x64 /v:minimal
```

Results:

```text
EchoMatrix/Builds/VisualStudio2019/x64/Release/VST3/echomatrix.vst3
EchoMatrix/Builds/VisualStudio2019/x64/Release/Standalone Plugin/echomatrix.exe
```

The VST3 was copied to
`C:\Program Files\Common Files\VST3\ImprovOid\echomatrix.vst3` and validated
with pluginval at strictness 10 (SUCCESS).

On another machine without the junction or v142, use one of the options below.

## 4. Fixing the build (Windows, minimal path)

There are three practical approaches.

### Option A — Re-point the project and retarget the toolset (smallest change)

1. Make a copy of the repo or a branch.
2. Edit `EchoMatrix/EchoMatrix.jucer` so the VS2019 module paths point to the
   JUCE 6.0.8 SDK:
   ```text
   C:\JUCE\modules  →  C:\Projects_Audio\JUCE_6\modules
   ```
   There is one `<MODULEPATH>` per JUCE module.
3. Open the `.jucer` with Projucer 6.0.8 and save it, so it regenerates
   `JuceLibraryCode/` and `Builds/VisualStudio2019/`.
4. Retarget the generated projects from v142 to v143. Either:
   - install the "MSVC v142 - VS 2019 C++ build tools" component in the VS
     installer, or
   - replace `<PlatformToolset>v142</PlatformToolset>` with `v143` in the
     `.vcxproj` files (or pass `/p:PlatformToolset=v143` to MSBuild).
5. Build the `echomatrix - VST3` project.

Caveat: JUCE 6.0.8 predates VS2022/v143. It may compile, but expect warnings
or small compatibility fixes. If it fails, use Option B or C.

### Option B — Use a newer JUCE with CMake (recommended for new work)

Create a small CMake project that compiles the generated source with a
supported JUCE version:

```cmake
cmake_minimum_required(VERSION 3.22)
project(EchoMatrix VERSION 1.0.0 LANGUAGES CXX)

add_subdirectory(/path/to/JUCE juce)

juce_add_plugin(EchoMatrix
    COMPANY_NAME "ImprovOid"
    BUNDLE_ID "com.improvoid.echomatrix"
    PLUGIN_MANUFACTURER_CODE Manu
    PLUGIN_CODE 5894
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
)

target_sources(EchoMatrix PRIVATE
    EchoMatrix/FaustPluginProcessor.cpp
)

target_include_directories(EchoMatrix PRIVATE
    EchoMatrix
    EchoMatrix/JuceLibraryCode
)

target_compile_definitions(EchoMatrix PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    FAUSTFLOAT=float
)

target_link_libraries(EchoMatrix PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_extra
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
```

This is a sketch, not a tested build file. It needs care because
`FaustPluginProcessor.cpp` includes `"JuceLibraryCode/JuceHeader.h"` and the
generated `JucePluginDefines.h` contains plugin characteristics. With CMake,
the `juce_add_plugin` target also defines many `JucePlugin_*` macros; the two
sets can conflict. The checked-in `JuceHeader.h` also contains
`JUCE_PROJUCER_VERSION 0x60008`, and current JUCE modules reject an older
Projucer header with an `#error`; using JUCE 8 therefore requires either
removing/adapting that header or, better, regenerating the Faust project with
a modern `faust2juce` that emits its own `CMakeLists.txt`, then porting the
manual edits.

Advantages of CMake:

- no Projucer,
- easy VS2022/v143 builds,
- easy CI,
- can use a current JUCE (8.x) and current VST3 SDK,
- `COPY_PLUGIN_AFTER_BUILD` installs the VST3 automatically.

Disadvantages:

- must resolve the generated `JuceHeader.h` / `JucePluginDefines.h`
  duplication,
- a JUCE major-version migration may require changes in the generated code,
- a Faust regeneration may change parameter IDs.

### Option C — Regenerate with a current Faust and rebuild

Use a current Faust release + `faust2juce` to produce a fresh project, then:

1. Port the DSP (`.dsp` is unchanged) and the manual edits.
2. Decide whether to keep the old parameter IDs. Newer `faust2juce` uses
   short parameter IDs by default and provides `FAUST_JUCE_FULLPATH_IDS` to
   restore the old full-path behavior. For this project, full-path IDs are
   what existing sessions/presets contain.
3. Use the generated CMake build (`cmake -B build -DJUCE_DIR=...`) or the
   `.jucer` + Projucer.

This is the best long-term path if you also want the modern `faust2juce`
features (custom editor hook, preset JSON, CMake, tail/latency metadata), but
it is a migration.

## 5. Reproducing the current binary without touching the source

If the goal is only to rebuild the existing code (not regenerate Faust):

1. Install JUCE 6.0.8 (or point to it) and make `C:\JUCE` available (junction
   or edit paths).
2. Install the v142 toolset or retarget to v143.
3. Open `echomatrix.sln` and build `echomatrix - VST3`.

This preserves the checked-in generated code and the manual edits exactly.

A directory junction can avoid editing the project:

```powershell
# Run in an elevated shell if needed
New-Item -ItemType Junction -Path C:\JUCE -Target C:\Projects_Audio\JUCE_6
```

Then the hard-coded `C:\JUCE\modules` paths resolve. The v142/v143 mismatch
remains; retarget or install v142.

## 6. Build settings that matter

From the VS2019 exporter in the `.jucer`:

```xml
extraDefs="MIDICTRL"
extraCompilerFlags="-DNVOICES=NUM_VOICES -DFAUSTFLOAT=float"
```

- `MIDICTRL` compiles the Faust MIDI UI support. The plugin does not accept
  MIDI (`pluginWantsMidiIn=0`), so this is mostly dormant.
- `FAUSTFLOAT=float` matches the `-single` Faust compile option.
- `NVOICES=NUM_VOICES` is vestigial for this non-polyphonic effect; `NUM_VOICES`
  is not defined. It is harmless because `NVOICES` is not used by the
  non-polyphonic path.
- `pluginFormats="buildAU,buildStandalone,buildVST3"`.

The VST3 target has:

```xml
<TargetExt>.vst3</TargetExt>
<TargetName>echomatrix</TargetName>
<OutDir>$(SolutionDir)$(Platform)\$(Configuration)\VST3\</OutDir>
```

## 7. Testing and installing

### Windows

- Build output:
  `EchoMatrix/Builds/VisualStudio2019/x64/Release/VST3/echomatrix.vst3`
- Either add that folder as a VST3 search path in the host, or copy the whole
  `echomatrix.vst3` bundle to:
  ```text
  C:\Program Files\Common Files\VST3\
  ```
- Rescan plugins in the host.
- For debugging, set the VST3 project's debug command to
  `EchoMatrix/Install/AudioPluginHost.exe` (or your host), set the VST3
  project as startup, and build Debug.
- The installer is built with Inno Setup; sources are under
  `EchoMatrix/Builds/InnoSetup/`.

#### One-command test environment

Use:

```bat
Start-EchoMatrix-Test.cmd
```

or:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\start-test.ps1
```

The script generates a temporary `.filtergraph` with:

```text
Audio Input -> EchoMatrix VST3 -> Audio Output
```

and launches a VST3-capable JUCE AudioPluginHost with the plugin editor open.
It selects the newest EchoMatrix binary and can fall back to the build output
when a DAW has the installed copy loaded.

The JUCE 6 AudioPluginHost used by the script is built at:

```text
C:\Projects_Audio\JUCE_6\extras\AudioPluginHost\Builds\VisualStudio2019\x64\Release\App\AudioPluginHost.exe
```

The older prebuilt hosts may not instantiate VST3 plugins from a filtergraph on
this machine, so the script prefers the JUCE 6 build.

### macOS

- Build the Xcode project in `EchoMatrix/Builds/MacOSX/`.
- Copy the `.vst3` to `/Library/Audio/Plug-Ins/VST3/`.
- Copy the `.component` (AU) to `/Library/Audio/Plug-Ins/Components/`.
- The repo's `Install/MacOS/` contains packaging examples.

### First-load checklist

1. Plugin appears in the host after rescan.
2. Stereo in/out is accepted.
3. The custom editor opens with `Cloud` and `Matrix` tabs, the preset bar, and
   the inspector.
4. Moving `Output Gain` changes the value; host automation records it.
5. Save the host session, reload, and confirm all 89 values restore.
6. Load a simple matrix patch (e.g. `U6→U0=1`, `U0→U6=1`, `U6→U6=1`,
   `DT U0=250 ms`) and confirm audio.
7. Check that feedback does not run away with the intended patch.

## 8. Build-related caveats

- The build is 64-bit only in the checked-in solution.
- No code signing/notarization is configured. macOS Gatekeeper and Windows
  SmartScreen will warn on unsigned builds.
- The JUCE splash screen is enabled (`displaySplashScreen="1"`). Disabling it
  requires a JUCE license and the appropriate Projucer setting/define.
- The VST3 SDK bundled with JUCE 6.0.8 is old (3.6.x). A current JUCE brings a
  newer SDK.
- No CI configuration is present.
- The repo contains large binaries (installers, `AudioPluginHost.exe`), so
  clones are heavy.
