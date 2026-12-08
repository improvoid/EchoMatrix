# Registers this checkout's memory/ folder as the Basic Memory project
# 'echomatrix', which the basic-memory MCP server uses for this repository.
#
# Basic Memory keeps the notes themselves as plain Markdown in ./memory (so
# they travel with the repo), and keeps a rebuildable SQLite search index in
# %USERPROFILE%\.basic-memory on each machine. This script only updates that
# per-machine registration, so run it once after cloning, and again if the
# repository moves to a different path.
#
# Safe to re-run. It never deletes notes.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\setup-basic-memory.ps1

param(
    [string]$Project = "echomatrix",
    [string]$Path
)

$ErrorActionPreference = "Stop"

if (-not $Path)
{
    $Path = Join-Path (Split-Path -Parent $PSScriptRoot) "memory"
}

$memoryPath = (Resolve-Path -LiteralPath $Path).Path -replace '\\', '/'
$memoryPath = $memoryPath.TrimEnd('/')

Write-Host "Basic Memory project: $Project"
Write-Host "Notes folder:         $memoryPath"

$projects = (uvx basic-memory project list --json | Out-String) | ConvertFrom-Json
$existing = $projects.projects | Where-Object { $_.name -eq $Project }

if ($existing)
{
    $current = ($existing.local_path -replace '\\', '/').TrimEnd('/')

    if ($current -ieq $memoryPath)
    {
        Write-Host "Already registered at this path; nothing to do."
        exit 0
    }

    Write-Host "Registered at a different path: $current"
    Write-Host "Updating the registration (notes on disk are kept)..."
    uvx basic-memory project remove $Project --local | Out-Null
}

uvx basic-memory project add $Project $memoryPath --local
if ($LASTEXITCODE -ne 0)
{
    throw "basic-memory project add failed with exit code $LASTEXITCODE"
}

Write-Host "Done. Check with: opencode mcp list"
