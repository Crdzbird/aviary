#!/usr/bin/env bash
# Stages the engines into the npm package's prebuilds/<platform>-<arch>/, so
# require('aviary-ledger') works with nothing else installed. Each engine is
# self contained; see scripts/release/stage_slots.sh for where they come from.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT
AVIARY_WINDOWS_SLOT=win32-x64 bash "$ROOT/scripts/release/stage_slots.sh" "$STAGE"
PREBUILDS="$ROOT/bridge/bindings/aviary-node/prebuilds"
rm -rf "$PREBUILDS"
cp -R "$STAGE" "$PREBUILDS"
