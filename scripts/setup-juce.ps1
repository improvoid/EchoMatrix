param(
    [string]$JuceDir
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

. (Join-Path $PSScriptRoot 'common.ps1')

$repoRoot = Get-RepoRoot

if (-not [string]::IsNullOrWhiteSpace($JuceDir)) {
    $env:JUCE_DIR = $JuceDir
}

$linkPath = Initialize-JuceLink -RepoRoot $repoRoot
$item = Get-Item -LiteralPath $linkPath -Force
$target = if ($null -ne $item.Target) { $item.Target } else { $linkPath }

Write-Host "JUCE is available at $linkPath"
Write-Host "  -> $target"

$coreHeader = Join-Path $linkPath 'modules\juce_core\juce_core.h'
$versionLine = Select-String -LiteralPath $coreHeader -Pattern 'version:\s+([\d.]+)' | Select-Object -First 1
if ($null -ne $versionLine) {
    Write-Host "  version: $($versionLine.Matches[0].Groups[1].Value)"
}
