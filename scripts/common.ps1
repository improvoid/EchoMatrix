# Shared helpers for the EchoMatrix build and test scripts.
# All locations are discovered at runtime; nothing here depends on a drive letter.

Set-StrictMode -Version Latest

function Get-RepoRoot {
    return (Split-Path -Parent $PSScriptRoot)
}

function Test-JuceRoot {
    param([string]$Path)

    if ([string]::IsNullOrWhiteSpace($Path)) { return $false }

    $coreHeader = Join-Path $Path 'modules\juce_core\juce_core.h'
    return (Test-Path -LiteralPath $coreHeader -PathType Leaf)
}

function Get-JuceCandidates {
    param([string]$RepoRoot)

    $candidates = [System.Collections.Generic.List[string]]::new()

    if (-not [string]::IsNullOrWhiteSpace($env:JUCE_DIR)) {
        $candidates.Add($env:JUCE_DIR)
    }

    # Preferred layout: the build uses a local link/copy at <repo>\JUCE.
    $candidates.Add((Join-Path $RepoRoot 'JUCE'))

    # A couple of conventional sibling layouts, relative to the repo.
    $candidates.Add((Join-Path (Split-Path -Parent $RepoRoot) 'JUCE'))
    $candidates.Add((Join-Path $env:USERPROFILE 'JUCE'))

    # Look for common install folder names on every filesystem drive instead of
    # hard-coding a drive letter.
    $relativeNames = @(
        'Projects_Audio\JUCE',
        'Projects_Audio\JUCE_8\JUCE',
        'Projects_Audio\JUCE_v7_09',
        'Projects_Audio\JUCE_old',
        'Projects\JUCE',
        'JUCE',
        'Apps\JUCE',
        'SDKs\JUCE'
    )

    foreach ($drive in Get-PSDrive -PSProvider FileSystem) {
        foreach ($name in $relativeNames) {
            $candidates.Add((Join-Path $drive.Root $name))
        }
    }

    return $candidates
}

function Find-JuceRoot {
    param([string]$RepoRoot = (Get-RepoRoot))

    foreach ($candidate in (Get-JuceCandidates -RepoRoot $RepoRoot)) {
        if (Test-JuceRoot -Path $candidate) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }

    return $null
}

function Resolve-JuceRoot {
    param([string]$RepoRoot = (Get-RepoRoot))

    $juceRoot = Find-JuceRoot -RepoRoot $RepoRoot
    if ($null -eq $juceRoot) {
        throw @"
JUCE was not found.

Install JUCE 8 (or point at an existing copy) and either:
  - set the JUCE_DIR environment variable, or
  - run:  powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\setup-juce.ps1 -JuceDir <path-to-JUCE>

The build expects a JUCE folder whose modules live in <JUCE>\modules.
"@
    }

    return $juceRoot
}

function Initialize-JuceLink {
    param([string]$RepoRoot = (Get-RepoRoot))

    $linkPath = Join-Path $RepoRoot 'JUCE'

    if (Test-JuceRoot -Path $linkPath) {
        return $linkPath
    }

    if (Test-Path -LiteralPath $linkPath) {
        $item = Get-Item -LiteralPath $linkPath -Force
        if ($null -ne $item.LinkType) {
            Remove-Item -LiteralPath $linkPath -Force
        } else {
            throw "The folder '$linkPath' exists but is not a valid JUCE SDK (missing modules\juce_core\juce_core.h)."
        }
    }

    $juceRoot = Resolve-JuceRoot -RepoRoot $RepoRoot

    try {
        New-Item -ItemType Junction -Path $linkPath -Target $juceRoot -ErrorAction Stop | Out-Null
    } catch {
        throw "Could not create the JUCE link at '$linkPath' -> '$juceRoot'. Create it manually (mklink /J) or set JUCE_DIR so the build can find JUCE.`n$($_.Exception.Message)"
    }

    return $linkPath
}

function Resolve-MSBuild {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $result = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' 2>$null
        if ($LASTEXITCODE -eq 0 -and -not [string]::IsNullOrWhiteSpace(($result | Select-Object -First 1))) {
            return ($result | Select-Object -First 1)
        }
    }

    $globs = @(
        (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\*\*\MSBuild\Current\Bin\MSBuild.exe'),
        (Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\*\*\MSBuild\Current\Bin\MSBuild.exe')
    )

    foreach ($glob in $globs) {
        $match = Get-ChildItem -Path $glob -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($null -ne $match) { return $match.FullName }
    }

    $command = Get-Command msbuild -ErrorAction SilentlyContinue
    if ($null -ne $command) { return $command.Source }

    throw "MSBuild was not found. Install Visual Studio with the C++ desktop workload."
}

function Resolve-Projucer {
    param([string]$JuceRoot)

    if (-not [string]::IsNullOrWhiteSpace($env:PROJUCER_PATH) -and
        (Test-Path -LiteralPath $env:PROJUCER_PATH -PathType Leaf)) {
        return $env:PROJUCER_PATH
    }

    $candidates = @(
        (Join-Path $JuceRoot 'Projucer.exe'),
        (Join-Path $JuceRoot 'extras\Projucer\Builds\VisualStudio2022\x64\Release\App\Projucer.exe'),
        (Join-Path $JuceRoot 'extras\Projucer\Builds\VisualStudio2019\x64\Release\App\Projucer.exe')
    )

    foreach ($candidate in $candidates) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
    }

    $command = Get-Command Projucer -ErrorAction SilentlyContinue
    if ($null -ne $command) { return $command.Source }

    throw "Projucer was not found in '$JuceRoot'. Set PROJUCER_PATH or install the JUCE Projucer."
}
