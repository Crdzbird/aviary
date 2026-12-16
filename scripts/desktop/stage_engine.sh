#!/usr/bin/env bash
# CI only: puts an engine this workflow run just built where the packages
# carry theirs, so their tests run against it.
# Usage: stage_engine.sh <directory of an engine artifact>
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DIR="${1:?usage: stage_engine.sh <artifact directory>}"
NATIVE="$ROOT/bridge/bindings/dart/native"
for engine in "$DIR"/*; do
  name="$(basename "$engine")"
  case "$name" in
    libaviary_c-linux-*.so) slot="${name#libaviary_c-}"; target="$NATIVE/${slot%.so}/libaviary_c.so" ;;
    aviary_c-windows-x64.dll) target="$NATIVE/windows-x64/aviary_c.dll" ;;
    libaviary_c_*.a) target="$ROOT/bridge/bindings/go/aviary/$name" ;;
    *.sha256) continue ;;
    *) echo "ERROR: $name is not an engine" >&2; exit 1 ;;
  esac
  mkdir -p "$(dirname "$target")"
  cp "$engine" "$target"
  echo "staged $name"
done
