---
title: macOS uv and Basic Memory notes
type: note
permalink: echomatrix/tooling/macos-uv-notes
tags:
- tooling
- macos
- uv
- basic-memory
---

# macOS uv and Basic Memory notes

Fixes applied on the Intel Mac (macOS 12.7.6, uv 0.13.14, Python 3.12) on
2026-12-11.

## uvx launcher needs realpath

`uvx` environments on macOS 12 fail with `realpath: command not found` because
the generated launcher calls `realpath`, which macOS only ships from Ventura.
Fix: a shim at `~/.local/bin/realpath` (that directory is on PATH):

```sh
#!/bin/sh
for p in "$@"; do
    python3 -c 'import os,sys; print(os.path.realpath(sys.argv[1]))' "$p"
done
```

`uv tool install` does not have this problem; `basic-memory` is also installed
as a uv tool and runs directly.

## cryptography has no Intel macOS wheels

`basic-memory` depends on `pyjwt[crypto]` → `cryptography`. Version 47 and newer
publish macOS wheels only for arm64, so on Intel macOS uv tries a from-source
Rust build and fails. The repo `opencode.json` therefore runs:

```text
uvx --with "cryptography<47" basic-memory mcp --project echomatrix
```

cryptography 46.x still ships a universal2 wheel that works on x86_64.

## Registration

The `echomatrix` project is local-only and points at the repo `memory/` folder:

```text
basic-memory project add echomatrix <repo>/memory --local
```

Index lives in `~/.basic-memory/memory.db`; notes stay in git. The original
`main` project at `~/basic-memory` is untouched.

Related: [[decisions/basic-memory-setup]] · [[tooling/opencode-mcp-protocol]] · [[README]]
