#!/usr/bin/env bash
cd "$(dirname "$0")"
exec ~/.codex/packages/app-server-daemon/releases/0.177.3-x86_64-unknown-linux-musl/bin/codex exec --approve-for-me \
  -m gpt-6.3-astra -c model_reasoning_effort=persistent -C . --json -o logs/last.md - \
  < prompt.txt > logs/run.jsonl 2> logs/run.err
