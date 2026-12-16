#!/usr/bin/env bash
# Copies every desktop engine into <dir>/<os>-<arch>/ under the file name its
# loader opens, from the engines aviary_dart carries. Used for the npm package
# and the JVM jar.
# Usage: stage_slots.sh <dir>
#   AVIARY_WINDOWS_SLOT renames the windows-x64 directory (npm: win32-x64).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${1:?usage: stage_slots.sh <dir>}"
NATIVE="$ROOT/bridge/bindings/dart/native"
for slot in darwin-arm64 darwin-x64 linux-x64 linux-arm64 windows-x64; do
  target="$slot"
  [[ "$slot" != windows-x64 ]] || target="${AVIARY_WINDOWS_SLOT:-windows-x64}"
  mkdir -p "$OUT/$target"
  cp "$NATIVE/$slot"/*aviary_c.* "$OUT/$target/"
  echo "staged $target"
done
