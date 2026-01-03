#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

HOST="${1:-0.0.0.0}"
PORT="${2:-9000}"

exec ./build/dnet_server --host "$HOST" --port "$PORT"


