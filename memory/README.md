---
permalink: echomatrix/readme
title: README
type: note
---

# EchoMatrix — project memory

This folder is a **Basic Memory** project (`echomatrix`) used by the
`basic-memory` MCP server. Notes written by the agent or by you live here as
plain Obsidian-compatible Markdown, so they are versioned with the repository.

## How it is wired

- Basic Memory project name: `echomatrix`
- Project path: this folder (`<repo>/memory`)
- Routing mode: local SQLite (no cloud account, no network calls)
- The repository `opencode.json` starts the MCP server with
  `uvx basic-memory mcp --project echomatrix`, which overrides the global
  server definition for sessions started in this repository.

## What is portable and what is not

| Data | Location | Portable? |
| --- | --- | --- |
| Notes (source of truth) | `<repo>/memory/**/*.md` | **Yes** — committed to git |
| Search index / embeddings | `%USERPROFILE%\.basic-memory\memory.db` | No — rebuilt from the notes on startup |
| Project registration | `%USERPROFILE%\.basic-memory\config.json` | No — one command per machine |

Only the Markdown is real storage; the SQLite database is a disposable index
(mixed FTS + vector cache). Keeping it out of git avoids binary merge conflicts
between the desktop and laptop, and the index is rebuilt automatically from the
notes, so edits made on one machine are searchable on the other after a pull.

## Setting up a new machine

Windows:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\setup-basic-memory.ps1
```

macOS/Linux:

```bash
./scripts/setup-basic-memory.sh
```

Either script registers `memory/` as the `echomatrix` project for the current
checkout path, re-registers it if the repository moved, and never deletes
notes. The macOS script also handles pre-Ventura `realpath`, the Intel-Mac
`cryptography` wheel pin, and OpenCode's stripped MCP PATH (see
`tooling/macos-uv-notes`). Then confirm the server picks it up:

```
opencode mcp list
```

## Conventions

- One topic per note; put notes in subfolders (`decisions/`, `builds/`,
  `dsp/`, ...) rather than one giant file.
- Links use `[[wikilinks]]` to the note title or permalink.
- Do not store secrets, credentials, or machine-specific paths that matter.
- Deleting a note from disk is enough; Basic Memory re-indexes on start.
