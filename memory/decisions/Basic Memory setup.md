---
title: Basic Memory setup
type: note
permalink: echomatrix/decisions/basic-memory-setup
---

# Basic Memory setup

Decision (2026-12-08): Basic Memory notes for this repository live in `memory/`
and are committed to git, so they travel between the desktop and laptop.

- Project name: `echomatrix`, mode local (SQLite index in `~/.basic-memory`).
- OpenCode picks up the scoped server from the repo `opencode.json`
  (`uvx basic-memory mcp --project echomatrix`), which overrides the global
  `main` project at `~/basic-memory`.
- New machine: run `scripts/setup-basic-memory.ps1` once to register the
  checkout path, then `opencode mcp list` to confirm `basic-memory` is connected.
- Intel Mac (macOS 12, uv 0.13): `uvx` launchers call `realpath`, which macOS 12
  does not ship. Add a small `~/.local/bin/realpath` shim (see
  `tooling/macos-uv-notes`), and pin `--with "cryptography<47"` in the MCP
  command, because cryptography 47+ has no macOS x86_64 wheels and would be
  built from source.
- Only Markdown is portable; the search index is rebuilt on startup and stays
  out of git to avoid binary conflicts.
