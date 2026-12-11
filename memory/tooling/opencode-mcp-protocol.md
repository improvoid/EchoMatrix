---
title: OpenCode MCP protocol negotiation
type: note
permalink: echomatrix/tooling/opencode-mcp-protocol
tags:
- tooling
- opencode
- mcp
---

# OpenCode MCP protocol negotiation

Symptom (2026-12-11): `basic-memory` showed as `✗ failed` in `opencode mcp list`
with "connection is serving the 2026-07-28 protocol; the initialize handshake
is not accepted". The project registration and SQLite index were fine.

## Cause

OpenCode probes each server for the MCP `2026-07-28` revision with a ~5 s
budget. `uvx basic-memory` cold-starts slower than that, so OpenCode falls back
to the legacy `initialize` handshake on a connection the server has already
upgraded; the server rejects it. This is an OpenCode negotiation bug, not a
Basic Memory misconfiguration.

## Fix

Pin the revision in the server entry (repo `opencode.json`):

```jsonc
"basic-memory": {
  "type": "local",
  "command": ["uvx", "basic-memory", "mcp", "--project", "echomatrix"],
  "protocol": "2026-07-28"
}
```

Use `"protocol": "legacy"` for servers that only speak the old handshake
(same error text, opposite cause — e.g. `google-workspace` on this machine).
The setting lives under `mcp.servers.<name>`; the deprecated top-level `mcp`
layout drops it.

Verify with `opencode mcp list` — a running session picks the fix up on
reconnect, no restart needed.

Related: [[decisions/basic-memory-setup]] · [[README]]
