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
- Only Markdown is portable; the search index is rebuilt on startup and stays
  out of git to avoid binary conflicts.
