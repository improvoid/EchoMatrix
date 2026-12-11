# Building and generating the VST3

This document covers the build path for the checked-in project, what is
installed on this machine, and the known build caveats. It is a snapshot of the
environment at the time these notes were written; adjust paths if the machine
changes.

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
- `EchoMatrix/Install/MacOS/EchoMatrixMacOS.pkg` / `.zip` / `.dmg` (2021)
- `EchoMatrix/Install/MacOS/EchoMatrixMacOS2.pkg` / `.zip` / `.dmg` (2.0)
- `EchoMatrix/Install/AudioPluginHost.exe` (JUCE host for testing)

The current Windows installer was rebuilt on 2026-12-07 from the Release VST3
containing the `Effect Mix` crossfade and the processor-level Init patch. The
packaged 64-bit DLL hash is `CC530AB250E1025BE37268B7E1201BD9B25D84DA5400CD1375C8782FAAC0F073`.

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
  `.vst3` bundle to `%CommonProgramFiles%\VST3`.
- Use the included `AudioPluginHost.exe` or any VST3 host.
- Rescan plugins after each build.

On macOS, the built products go to the Xcode output; copy the `.vst3` to
`/Library/Audio/Plug-Ins/VST3` and the `.component` to
`/Library/Audio/Plug-Ins/Components`.

## 3. Portable build setup

The checked-in project is drive-independent. It references JUCE through a
repository-local `JUCE` link (`<repo>/JUCE`), so the generated `.jucer`,
`.vcxproj`, Xcode, Linux, and Android files contain only relative paths.

The scripts discover everything at runtime:

- `JUCE_DIR` — optional path to a JUCE SDK (must contain `modules/`).
- `scripts/setup-juce.ps1` — finds JUCE and creates `<repo>/JUCE` as a junction
  (or reports the path that already exists).
- `scripts/build.ps1` — resolves MSBuild, optionally regenerates with Projucer,
  and builds the solution.
- `PROJUCER_PATH` — optional path to the Projucer executable.

```powershell
# One-time on a new machine / new JUCE location
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\setup-juce.ps1

# Release build
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1

# Clean build after changing the .jucer
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Clean -Regenerate
```

The current desktop uses:

| Item | State |
| --- | --- |
| JUCE SDK | JUCE 8.0.0, discovered through `JUCE_DIR` / common locations and linked as `<repo>/JUCE`. |
| Projucer | Bundled with the JUCE SDK (`<JUCE>/Projucer.exe`). |
| Visual Studio | Visual Studio 2022 Community, MSVC v143. The project toolset is `v143`. |
| Windows SDK | 10.0 (latest installed). |
| ASIO SDK | Not required. ASIO is disabled (`JUCE_ASIO=0`) so the build does not depend on a machine-specific SDK path. |
| VST3 SDK | Bundled with JUCE under `modules/juce_audio_processors/format_types/VST3_SDK`. |

The project also defines `JUCE_VST3_CAN_REPLACE_VST2=0`. Without it, the VST3
wrapper tries to include the VST2 compatibility header
`pluginterfaces/vst2.x/vstfxstore.h`.

The exporter folder keeps its historical `Builds/VisualStudio2019` name for
continuity, but the projects are generated with the `v143` toolset and build in
Visual Studio 2022.

Release outputs:

```text
EchoMatrix/Builds/VisualStudio2019/x64/Release/VST3/echomatrix.vst3
EchoMatrix/Builds/VisualStudio2019/x64/Release/Standalone Plugin/echomatrix.exe
```

## 4. Project reference rules

- Keep module paths relative to the `.jucer` (`../JUCE/modules`). The Projucer
  rewrites them correctly for each exporter and target folder.
- Do not add absolute drive paths to `.jucer`, `.vcxproj`, `.iss`, or the test
  scripts. `JUCE_DIR` / `PROJUCER_PATH` are the machine-specific overrides.
- `<repo>/JUCE` is ignored by git. It may be a junction, symlink, or a full copy
  of the SDK; the build only needs `modules/juce_core/juce_core.h`. On
  macOS/Linux, create it with
  `ln -s /path/to/JUCE <repo>/JUCE` (the PowerShell setup script is Windows-only).
- Regenerate with `scripts/build.ps1 -Regenerate` after editing the `.jucer`;
  do not hand-edit the generated `.vcxproj` files.

## 5. Reproducing the current binary

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Clean
```

If you need to call MSBuild directly, locate it with `vswhere` rather than
hard-coding a Visual Studio install path:

```powershell
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild `
  -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
& $msbuild .\EchoMatrix\Builds\VisualStudio2019\echomatrix.sln `
  /m /p:Configuration=Release /p:Platform=x64 /v:minimal
```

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
  %CommonProgramFiles%\VST3\
  ```
- Rescan plugins in the host.
- For debugging, set the VST3 project's debug command to
  `EchoMatrix/Install/AudioPluginHost.exe` (or your host), set the VST3
  project as startup, and build Debug.
- The installer is built with Inno Setup; sources are under
  `EchoMatrix/Builds/InnoSetup/`. Build it after a Release build with:
  ```powershell
  & "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" `
    .\EchoMatrix\Builds\InnoSetup\EchoMatrixSetupDeps.iss
  ```
  This writes `EchoMatrix/Install/EchoMatrixSetup.exe`. The `[Files]` entry
  uses a wildcard with `recursesubdirs createallsubdirs` so the whole
  `echomatrix.vst3` bundle is packaged; a bare directory `Source` is rejected
  by current Inno Setup versions.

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

The script looks for an AudioPluginHost in the resolved JUCE SDK
(`<JUCE>/extras/AudioPluginHost/Builds/...`), then falls back to
`EchoMatrix/Install/AudioPluginHost.exe`. Set `JUCE_AUDIOPLUGINHOST` or pass
`-HostPath` to use a specific host.

The script computes the VST3 class UID from the bundle's `moduleinfo.json`
using JUCE 8's hash. JUCE 6 used a different hash, so a host built from JUCE 6
needs `-VstUid e94b6a03` (the historical value) instead.

### macOS

Local, on a Mac:

- Put a JUCE 8.0.0 checkout at `<repo>/JUCE`, then build the checked-in Xcode
  project (no Projucer resave needed):

  ```bash
  git clone --depth 1 --branch 8.0.0 https://github.com/juce-framework/JUCE.git JUCE
  xcodebuild -project EchoMatrix/Builds/MacOSX/echomatrix.xcodeproj \
    -target "echomatrix - All" -configuration Release \
    ARCHS="x86_64 arm64" ONLY_ACTIVE_ARCH=NO \
    CODE_SIGN_IDENTITY="-" build
  ```

- Products land in `EchoMatrix/Builds/MacOSX/build/Release/`:
  `echomatrix.vst3` and `echomatrix.component` (universal, ad-hoc signed).
- Install the `.vst3` to `/Library/Audio/Plug-Ins/VST3/` (or
  `~/Library/Audio/Plug-Ins/VST3/`) and the `.component` to
  `/Library/Audio/Plug-Ins/Components/` (or the user equivalent).
- Package with `pkgbuild` from a staged root containing
  `Library/Audio/Plug-Ins/VST3/echomatrix.vst3` and
  `Library/Audio/Plug-Ins/Components/echomatrix.component`, then zip the two
  bundles with `ditto -c -k`. The 2.0 files under `Install/MacOS/` were produced
  this way on 2026-12-11.

#### CI build from Windows (GitHub Actions)

`.github/workflows/build-macos.yml` builds a universal VST3 and AU on a
`macos-15` runner, because the Windows development machine cannot produce Mach-O
binaries. It uses the repository as-is:

1. Clones JUCE `8.0.0` into `<repo>/JUCE`. JUCE is a machine-local junction on
   the dev PC and is not committed.
2. Runs `xcodebuild` against the checked-in
   `EchoMatrix/Builds/MacOSX/echomatrix.xcodeproj` — no Projucer resave, no
   CMake. The generated project has no shared schemes, so targets are named
   directly: `echomatrix - VST3` and `echomatrix - AU`. Products land in
   `EchoMatrix/Builds/MacOSX/build/Release/`.
3. Ad-hoc signs the bundles (`CODE_SIGN_IDENTITY="-"`). This is required, not
   cosmetic: the VST3 target runs `juce_vst3_helper` after linking to write
   `Contents/Resources/moduleinfo.json`, and Apple Silicon refuses to execute an
   unsigned arm64 binary.
4. Uploads the `echomatrix-macos` artifact (`echomatrix.vst3` +
   `echomatrix.component`) and `build-log`. pluginval runs at strictness 10 with
   `--skip-gui-tests` and `continue-on-error`, so it never blocks the artifact.

Trigger it with a push to `main`, a pull request, or **Actions → macOS build →
Run workflow** (`gh workflow run "macOS build"`). Pushing a workflow file needs
the `workflow` token scope:

```powershell
gh auth refresh -h github.com -s workflow
```

Download the artifact and audition it on a Mac. CI proves that the code
compiles, links, and passes the validator; it is not a listening test.
Distribution builds still need a Developer ID and notarization (see section 8).

### First-load checklist

1. Plugin appears in the host after rescan.
2. Stereo in/out is accepted.
3. The Init patch is already audible as a basic stereo delay, even if the
   editor is not opened.
4. The custom editor opens with `Cloud` and `Matrix` tabs, the category filter,
   the preset bar, and the inspector.
5. Moving `Effect Mix` and `Output Gain` changes the values; host automation
   records them.
6. Save the host session, reload, and confirm all 90 values restore.
7. Load a simple matrix patch (e.g. `U6→U0=1`, `U0→U6=1`, `U6→U6=1`,
   `DT U0=250 ms`) and confirm audio.
8. Check that feedback does not run away with the intended patch.

## 8. Build-related caveats

- The build is 64-bit only in the checked-in solution.
- No code signing/notarization is configured. macOS Gatekeeper and Windows
  SmartScreen will warn on unsigned builds.
- The JUCE splash screen is enabled (`displaySplashScreen="1"`). Disabling it
  requires a JUCE license and the appropriate Projucer setting/define.
- The VST3 SDK bundled with JUCE 6.0.8 is old (3.6.x). A current JUCE brings a
  newer SDK.
- CI covers macOS only (`.github/workflows/build-macos.yml`, ad-hoc signed
  VST3 + AU on a `macos-15` runner). Windows builds stay local and no release
  signing or notarization is configured for either platform.
- The repo contains large binaries (installers, `AudioPluginHost.exe`), so
  clones are heavy.
