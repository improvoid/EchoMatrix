#!/usr/bin/env bash
# Registers this checkout's memory/ folder as the Basic Memory project
# 'echomatrix' on macOS/Linux. Mirrors scripts/setup-basic-memory.ps1.
#
# Basic Memory keeps the notes as plain Markdown in ./memory (committed), and a
# rebuildable SQLite search index in ~/.basic-memory on each machine. This
# script only updates that per-machine registration, so run it once after
# cloning, and again if the repository moves.
#
# It also works around two macOS-specific problems documented in
# memory/tooling/macos-uv-notes.md:
#   - cryptography 47+ publishes no macOS x86_64 wheels, so uvx is called with
#     --with "cryptography<47" (harmless elsewhere).
#   - pre-Ventura macOS has no realpath, which uvx launchers call; a shim is
#     installed into ~/.local/bin.
#   - OpenCode spawns MCP servers with a PATH that omits ~/.local/bin, so the
#     tools are also linked into ~/.opencode/bin when that folder exists.
#
# Safe to re-run. It never deletes notes.
#
#   ./scripts/setup-basic-memory.sh

set -euo pipefail

PROJECT="${PROJECT:-echomatrix}"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MEMORY_PATH="$REPO_ROOT/memory"

if ! command -v python3 >/dev/null 2>&1; then
    echo "python3 is required" >&2
    exit 1
fi
if ! command -v uvx >/dev/null 2>&1; then
    echo "uv/uvx not found. Install uv first:" >&2
    echo "  curl -LsSf https://astral.sh/uv/install.sh | sh" >&2
    exit 1
fi

# uvx calls realpath, which macOS only ships from Ventura onward.
if ! command -v realpath >/dev/null 2>&1; then
    mkdir -p "$HOME/.local/bin"
    cat > "$HOME/.local/bin/realpath" <<'SHIM'
#!/bin/sh
for p in "$@"; do
    python3 -c 'import os,sys; print(os.path.realpath(sys.argv[1]))' "$p"
done
SHIM
    chmod +x "$HOME/.local/bin/realpath"
fi

# OpenCode's MCP spawner drops ~/.local/bin from PATH; expose the tools where
# it does look.
if [ -d "$HOME/.opencode/bin" ]; then
    for tool in uv uvx; do
        ln -sf "$(command -v "$tool")" "$HOME/.opencode/bin/$tool"
    done
    if [ -x "$HOME/.local/bin/realpath" ]; then
        ln -sf "$HOME/.local/bin/realpath" "$HOME/.opencode/bin/realpath"
    fi
fi

UVX=(uvx --with "cryptography<47")

existing="$("${UVX[@]}" basic-memory project list --json | python3 -c '
import json, os, sys
name = sys.argv[1]
try:
    data = json.load(sys.stdin)
except Exception:
    data = {}
for project in data.get("projects", []):
    if project.get("name") == name:
        print(os.path.realpath(os.path.expanduser(project.get("local_path", ""))))
        break
' "$PROJECT")"

resolved="$(python3 -c 'import os,sys; print(os.path.realpath(sys.argv[1]))' "$MEMORY_PATH")"

echo "Basic Memory project: $PROJECT"
echo "Notes folder:         $MEMORY_PATH"

if [ "$existing" = "$resolved" ] && [ -n "$existing" ]; then
    echo "Already registered at this path; nothing to do."
else
    if [ -n "$existing" ]; then
        echo "Registered at a different path: $existing"
        echo "Updating the registration (notes on disk are kept)..."
        "${UVX[@]}" basic-memory project remove "$PROJECT" --local
    fi
    "${UVX[@]}" basic-memory project add "$PROJECT" "$MEMORY_PATH" --local
fi

echo "Done. Check with: opencode mcp list"
