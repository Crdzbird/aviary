#!/usr/bin/env bash
# Builds the self-contained JVM jar: the compiled classes and one engine per
# desktop platform (macOS and Linux on x64 and arm64, Windows x64), each slot
# with the index.txt NativeLoader reads. See scripts/release/stage_slots.sh for
# where the engines come from.
# Usage: bash scripts/jvm/build_jar.sh [version]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VERSION="${1:-$(tr -d '[:space:]' < "$ROOT/VERSION")}"
OUT="$ROOT/dist/jvm"
JAR="$OUT/aviary-$VERSION.jar"
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$OUT"
SOURCES="$ROOT/bridge/bindings/jvm"
javac --release 22 "$SOURCES"/{src,ffm}/aviary/*.java -d "$STAGE"
bash "$ROOT/scripts/release/stage_slots.sh" "$STAGE/native"
for slot in "$STAGE"/native/*/; do
  ( cd "$slot" && find . -type f | sed 's#^\./##' > "$STAGE/index" && mv "$STAGE/index" index.txt )
done
jar --create --file "$JAR" -C "$STAGE" .
echo "ok: $JAR ($(du -h "$JAR" | cut -f1))"
jar --list --file "$JAR" | grep "native/" | grep -v "/$"
