---
title: macOS CI build
type: note
permalink: echomatrix/decisions/macos-ci-build
tags:
- build
- ci
- macos
---

# macOS CI build

Decision (2026-12-11): macOS VST3 + AU are built on a GitHub Actions macOS runner
(`macos-14`, arm64), not locally. This PC cannot produce Mach-O binaries:
osxcross would need Apple's SDK (licence-restricted, awkward to source) and the
project has no CMake build, so JUCE 8's `juceaide` target-toolchain problem
would have to be solved first.

## How it works

- Workflow: `.github/workflows/build-macos.yml` (`macOS build`).
- JUCE is **not** in the repo (local junction on the dev PC), so the workflow
  clones `juce-framework/JUCE` at tag `8.0.0` into `<repo>/JUCE`.
- The checked-in Xcode project is driven directly, no regeneration:
  `xcodebuild -project EchoMatrix/Builds/MacOSX/echomatrix.xcodeproj
  -target "echomatrix - VST3" -target "echomatrix - AU" -configuration Release`.
  The project has no shared schemes, so `-target` is used instead of `-scheme`.
- Products land in `EchoMatrix/Builds/MacOSX/build/Release`
  (`CONFIGURATION_BUILD_DIR = $(PROJECT_DIR)/build/$(CONFIGURATION)`).
- Bundles are **ad-hoc signed** (`CODE_SIGN_IDENTITY="-"`). This is required,
  not cosmetic: the VST3 target runs `juce_vst3_helper` as a post-build step
  to write `moduleinfo.json`, and Apple Silicon refuses to exec an unsigned
  arm64 binary. An unsigned build fails at that step.
- Artifact `echomatrix-macos` contains `echomatrix.vst3` and
  `echomatrix.component`; `build-log` is kept for 7 days.
- pluginval runs with `--skip-gui-tests` and `continue-on-error: true`, so a
  validator failure never blocks the artifact.

## Constraints to remember

- A green run proves compile + link only. It is **not** a listening test:
  pluginval/auval results on the runner are advisory, and no DAW loads it there.
- Deployment target is 10.13, set by the Projucer project; Xcode 15 warns but
  builds. Universal (arm64 + x86_64) is expected from `ARCHS_STANDARD`; the
  workflow prints `lipo -archs` rather than failing if only one arch appears.
- Distribution still needs a Developer ID + notarization. `rcodesign`
  (apple-codesign) signs/notarizes from Windows or macOS; Apple's `codesign`
  and `notarytool` are macOS-only.
- Pushing a workflow file needs the `workflow` token scope:
  `gh auth refresh -h github.com -s workflow`.
- The repo is public, so Actions minutes on standard runners are free,
  including macOS.

Related: [[decisions/basic-memory-setup]] · [[README]]
