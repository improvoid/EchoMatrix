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

Decision (2026-12-11): macOS VST3 + AU are built on a GitHub Actions macOS
runner, not locally. This PC cannot produce Mach-O binaries: osxcross would need
Apple's SDK (licence-restricted, awkward to source) and the project has no CMake
build, so JUCE 8's `juceaide` target-toolchain problem would have to be solved
first.

## Status: working

First green run 2026-12-11, run
[48831411511](https://github.com/improvoid/EchoMatrix/actions/runs/48831411511),
4m57s on `macos-15` (arm64):

- Both bundles are fat: `Mach-O universal (x86_64 arm64)`.
- `Signature=adhoc`, `Identifier=com.improvoid.echomatrix`.
- `Contents/Resources/moduleinfo.json` present (so `juce_vst3_helper` ran).
- pluginval 10 at strictness 10 with `--skip-gui-tests`: **SUCCESS**.
- Artifact `echomatrix-macos` ≈ 7.9 MB (VST3 + AU), plus `build-log`.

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
- pluginval runs with `--skip-gui-tests` and `continue-on-error: true`, so a
  validator failure never blocks the artifact. It passed anyway.

## Pitfalls hit

- `runs-on: macos-14` fails immediately: GitHub retires hosted images after
  the two newest releases, so the label resolves to nothing and the job is
  cancelled with "The configuration 'macos-14-arm64-us-default' is not
  supported". Use a live label (`macos-15` at the time of writing).
- Pushing a workflow file needs the `workflow` token scope
  (`gh auth refresh -h github.com -s workflow`), otherwise the push is
  rejected even though the commit is created locally.
- `actions/checkout` and `actions/upload-artifact` moved to Node 24 runtimes;
  v4 entries run but warn. v5 is clean.

## Constraints to remember

- A green run proves compile + link + validator only. It is **not** a listening
  test; audition the artifact on a real Mac.
- Deployment target is 10.13, set by the Projucer project; newer Xcode warns but
  builds. Universal output comes from `ARCHS_STANDARD`; the workflow prints
  `lipo -archs` instead of failing if only one arch appears.
- Distribution still needs a Developer ID + notarization. `rcodesign`
  (apple-codesign) signs/notarizes from Windows or macOS; Apple's `codesign`
  and `notarytool` are macOS-only.
- The repo is public, so Actions minutes on standard runners are free,
  including macOS.

Related: [[decisions/basic-memory-setup]] · [[README]]
