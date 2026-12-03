param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release',

    [switch]$Regenerate,

    [switch]$Clean,

    [string]$JuceDir,

    [string]$PlatformToolset
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

. (Join-Path $PSScriptRoot 'common.ps1')

$repoRoot = Get-RepoRoot
$jucerPath = Join-Path $repoRoot 'EchoMatrix\EchoMatrix.jucer'
$solutionPath = Join-Path $repoRoot 'EchoMatrix\Builds\VisualStudio2019\echomatrix.sln'

if (-not [string]::IsNullOrWhiteSpace($JuceDir)) {
    $env:JUCE_DIR = $JuceDir
}

$juceLink = Initialize-JuceLink -RepoRoot $repoRoot
Write-Host "JUCE: $juceLink"

if ($Regenerate) {
    $projucer = Resolve-Projucer -JuceRoot $juceLink
    Write-Host "Regenerating project files with $projucer"

    # Projucer is a GUI-subsystem executable, so use Start-Process -Wait instead
    # of relying on $LASTEXITCODE from the call operator.
    $projucerProcess = Start-Process -FilePath $projucer `
        -ArgumentList @('--resave', $jucerPath) `
        -Wait -PassThru -NoNewWindow

    if ($projucerProcess.ExitCode -ne 0) {
        throw "Projucer failed with exit code $($projucerProcess.ExitCode)."
    }
}

$msbuild = Resolve-MSBuild
Write-Host "MSBuild: $msbuild"

$arguments = @(
    $solutionPath,
    '/m',
    "/p:Configuration=$Configuration",
    '/p:Platform=x64',
    '/v:minimal'
)

if ($Clean) {
    $arguments += '/t:Rebuild'
} else {
    $arguments += '/t:Build'
}

if (-not [string]::IsNullOrWhiteSpace($PlatformToolset)) {
    $arguments += "/p:PlatformToolset=$PlatformToolset"
}

& $msbuild @arguments
if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE."
}

$outputRoot = Join-Path $repoRoot "EchoMatrix\Builds\VisualStudio2019\x64\$Configuration"
Write-Host ""
Write-Host "Build succeeded ($Configuration)."
Write-Host "  VST3:       $(Join-Path $outputRoot 'VST3\echomatrix.vst3')"
Write-Host "  Standalone: $(Join-Path $outputRoot 'Standalone Plugin\echomatrix.exe')"
