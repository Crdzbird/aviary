#!/usr/bin/env bash
# Package the Swift binding's engine for remote consumption: zip the
# AviaryC.xcframework scripts/apple/build_engine.sh assembled, compute its
# SwiftPM checksum and write both into Package.swift for the given release tag.
# Upload the zip as an asset of the GitHub release named after that tag;
# SwiftPM downloads it by URL and verifies the checksum.
# Usage: bash scripts/apple/package_swift_release.sh <release tag>
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
TAG="${1:?usage: package_swift_release.sh <release tag>}"
OUT="$ROOT/dist/swift"
SWIFT="$ROOT/bridge/bindings/swift"
[[ -d "$SWIFT/Vendor/AviaryC.xcframework" ]] || { echo "run scripts/apple/build_engine.sh first"; exit 1; }
rm -rf "$OUT"; mkdir -p "$OUT"
( cd "$SWIFT/Vendor" && zip -qry "$OUT/AviaryC.xcframework.zip" AviaryC.xcframework )
AVIARY_SUM="$(cd "$ROOT" && swift package compute-checksum "$OUT/AviaryC.xcframework.zip")"
BASE="https://github.com/Crdzbird/aviary/releases/download/$TAG"
python3 - "$ROOT/Package.swift" "$BASE" "$AVIARY_SUM" <<'PY'
import re, sys
path, base, a = sys.argv[1:]
s = open(path).read()
s = re.sub(r'let releaseBase = "[^"]*"', f'let releaseBase = "{base}"', s)
s = re.sub(r'let aviaryChecksum = "[^"]*"', f'let aviaryChecksum = "{a}"', s)
open(path, "w").write(s)
PY
echo "assets:"; ls -la "$OUT" | awk 'NR>1 {print "  " $5 "  " $9}'
echo "AviaryC checksum: $AVIARY_SUM"
echo "upload the zip to the GitHub release $TAG; Package.swift now points at $BASE"
