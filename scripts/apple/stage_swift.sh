#!/usr/bin/env bash
# Assembles the Swift package's AviaryC.xcframework (iOS, iOS simulator, macOS)
# from the engines the aviary plugin carries, in the gitignored
# bridge/bindings/swift/Vendor. Nothing is compiled.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PLUGIN="$ROOT/bridge/bindings/aviary"
OUT="$ROOT/bridge/bindings/swift/Vendor/AviaryC.xcframework"
args=()
for framework in "$PLUGIN"/{ios,macos}/aviary/AviaryC.xcframework/*/AviaryC.framework; do
  args+=(-framework "$framework")
done
[[ ${#args[@]} -eq 6 ]] || { echo "ERROR: expected three slices, found $((${#args[@]} / 2))" >&2; exit 1; }
mkdir -p "$(dirname "$OUT")"
rm -rf "$OUT"
xcodebuild -create-xcframework "${args[@]}" -output "$OUT" > /dev/null
echo "staged $OUT"
