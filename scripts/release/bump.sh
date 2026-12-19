#!/usr/bin/env bash
# Set the project version everywhere it is declared: the VERSION file that
# CMake, the jar and the Android library read, the three pub packages, the npm
# package, the install lines of the READMEs, and the newest section of each
# changelog: "Unreleased" takes the version, and a changelog without one gets a
# fresh section.
# Usage: bash scripts/release/bump.sh X.Y.Z
set -euo pipefail
shopt -s nullglob
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
V="${1:?usage: bump.sh X.Y.Z}"
[[ "$V" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.]+)?$ ]] || { echo "not a semantic version: $V"; exit 1; }
echo "$V" > "$ROOT/VERSION"
for p in dart aviary aviary_lite; do
  sed -i '' -e "s/^version: .*/version: $V/" -e "s/^  aviary_dart: ^.*/  aviary_dart: ^$V/" "$ROOT/bridge/bindings/$p/pubspec.yaml"
done
sed -i '' "s/^version = \".*\"/version = \"$V\"/" "$ROOT/bridge/bindings/aviary/android/build.gradle.kts" "$ROOT/bridge/bindings/aviary_lite/android/build.gradle.kts"
( cd "$ROOT/bridge/bindings/aviary-node" && npm version "$V" --no-git-tag-version --allow-same-version > /dev/null )
sed -i '' -E "s/^(project\\([a-z_]+ VERSION )[0-9.]+/\\1$V/" "$ROOT"/bridge/bindings/aviary{,_lite}/{linux,windows}/CMakeLists.tx[t]
for p in README.md bridge/bindings/dart/README.md bridge/bindings/aviary/README.md bridge/bindings/aviary_lite/README.md; do
  sed -i '' -E "s/(aviary(_dart|_lite)?: \\^)[0-9.]+/\\1$V/" "$ROOT/$p"
done
sed -i '' -E "s|(Crdzbird/aviary\", from: \")[0-9.]+|\\1$V|" "$ROOT/README.md" "$ROOT/Package.swift" "$ROOT/bridge/bindings/swift/README.md"
sed -i '' "s/^Version: .*/Version: $V/" "$ROOT/bridge/bindings/go/aviary/aviary_c.pc.in"
sed -i '' -E "s/aviary-[0-9.]+\\.jar/aviary-$V.jar/" "$ROOT/bridge/bindings/jvm/README.md"
for c in bridge/bindings/dart/CHANGELOG.md bridge/bindings/aviary/CHANGELOG.md bridge/bindings/aviary_lite/CHANGELOG.md bridge/bindings/aviary-node/CHANGELOG.md bridge/bindings/go/CHANGELOG.md; do
  f="$ROOT/$c"
  [[ -f "$f" ]] || continue
  if grep -q "^## Unreleased$" "$f"; then
    sed -i '' "s/^## Unreleased$/## $V/" "$f"
  elif ! grep -q "^## $V" "$f"; then
    python3 - "$f" "$V" <<'PY'
import sys
path, v = sys.argv[1:]
s = open(path).read()
head, sep, rest = s.partition("\n## ")
open(path, "w").write(head.rstrip("\n") + f"\n\n## {v}\n\n- Describe the changes in this release.\n" + (sep + rest if sep else ""))
PY
  fi
done
echo "version set to $V; edit the new changelog sections, then tag:"
echo "  aviary_dart-v$V  aviary_lite-v$V  aviary-v$V  aviary-ledger-v$V  bridge/bindings/go/v$V  swift-v$V"
