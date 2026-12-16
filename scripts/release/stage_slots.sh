#!/usr/bin/env bash
# Copies every desktop engine a package carries into <dir>/<os>-<arch>/ under
# the file name its loader opens: the macOS engine this checkout ships, and the
# Linux and Windows engines pinned in bridge/bindings/dart/native, downloaded
# from the workflow run that built and attested them. Used for the npm package
# and the JVM jar.
# Usage: stage_slots.sh <dir>
# AVIARY_DESKTOP_ENGINES names a directory that already holds the pinned
# engines under their asset names (desktop_engines.sh stage <dir>).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${1:?usage: stage_slots.sh <dir>}"
ENGINES="${AVIARY_DESKTOP_ENGINES:-}"
if [[ -z "$ENGINES" ]]; then
  ENGINES="$(mktemp -d)"
  trap 'rm -rf "$ENGINES"' EXIT
  bash "$ROOT/scripts/release/desktop_engines.sh" stage "$ENGINES"
fi
place() {
  mkdir -p "$OUT/$2"
  cp "$1" "$OUT/$2/$3"
  echo "staged $2/$3"
}
place "$ROOT/bridge/bindings/dart/native/darwin-arm64/libaviary_c.dylib" darwin-arm64 libaviary_c.dylib
place "$ENGINES/libaviary_c-linux-x64.so" linux-x64 libaviary_c.so
place "$ENGINES/libaviary_c-linux-arm64.so" linux-arm64 libaviary_c.so
place "$ENGINES/aviary_c-windows-x64.dll" "${AVIARY_WINDOWS_SLOT:-windows-x64}" aviary_c.dll
