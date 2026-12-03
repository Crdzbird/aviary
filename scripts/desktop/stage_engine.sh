#!/usr/bin/env bash
# CI only: makes the aviary_dart build hook take an engine this workflow run
# just built, through the same checked paths an app takes. The engine's
# SHA-256 is written into the workspace copy of
# bridge/bindings/dart/native/desktop_engines.sha256 (never committed), and
# the engine is put
#   in native/<slot>/ (the hook's prebuilt path), or
#   with --mirror <dir>, in <dir> under its asset name, for the hook's
#   download path with hooks.user_defines.aviary_dart.engine_mirror.
# Usage: stage_engine.sh <engine-file> [--mirror <dir>]
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ENGINE="${1:?usage: stage_engine.sh <engine-file> [--mirror <dir>]}"
ASSET="$(basename "$ENGINE")"
NATIVE="$ROOT/bridge/bindings/dart/native"
case "$ASSET" in
  libaviary_c-linux-x64.so) SLOT=linux-x64; FILE=libaviary_c.so ;;
  libaviary_c-linux-arm64.so) SLOT=linux-arm64; FILE=libaviary_c.so ;;
  aviary_c-windows-x64.dll) SLOT=windows-x64; FILE=aviary_c.dll ;;
  *) echo "ERROR: $ASSET is not a desktop engine asset name" >&2; exit 1 ;;
esac
HASH="$(if command -v sha256sum > /dev/null; then sha256sum; else shasum -a 256; fi < "$ENGINE" | cut -d' ' -f1)"
PINS="$NATIVE/desktop_engines.sha256"
{ grep -v "  $ASSET\$" "$PINS" || true; printf '%s  %s\n' "$HASH" "$ASSET"; } > "$PINS.new"
mv "$PINS.new" "$PINS"
if [[ "${2:-}" == "--mirror" ]]; then
  MIRROR="${3:?--mirror needs a directory}"
  mkdir -p "$MIRROR"
  cp "$ENGINE" "$MIRROR/$ASSET"
  echo "staged $ASSET ($HASH) in $MIRROR"
else
  mkdir -p "$NATIVE/$SLOT"
  cp "$ENGINE" "$NATIVE/$SLOT/$FILE"
  echo "staged $ASSET ($HASH) as native/$SLOT/$FILE"
fi
