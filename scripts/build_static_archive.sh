#!/usr/bin/env bash
# Build one static archive, build/static/libaviary_c.a: the aviary core, its C
# ABI and the pinned CipherBird release archive. A program that links it, such
# as a Go binary built with `-tags aviary_static`, needs no shared library of
# ours at run time.
# Usage: scripts/build_static_archive.sh [out_dir]   (macOS/Linux host)
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
OUT="${1:-build/static}"
mkdir -p "$OUT"
cmake -S . -B build-static -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DAVIARY_STATIC=ON -DAVIARY_CIPHERBIRD_RELEASE=ON >/dev/null
cmake --build build-static --target aviary_c >/dev/null
PARTS=(build-static/libaviary_core.a build-static/libaviary_c.a
  "$(sed -n 's/^library //p' build-static/cipherbird_revision.txt)")
for part in "${PARTS[@]}"; do [[ -f "$part" ]] || { echo "missing $part"; exit 1; }; done

rm -f "$OUT/libaviary_c.a"
if [[ "$(uname -s)" == "Darwin" ]]; then
  libtool -static -no_warning_for_no_symbols -o "$OUT/libaviary_c.a" "${PARTS[@]}"
else
  { echo "create $OUT/libaviary_c.a"
    printf 'addlib %s\n' "${PARTS[@]}"
    echo save
    echo end; } | ar -M
fi
echo "built $OUT/libaviary_c.a ($(du -h "$OUT/libaviary_c.a" | awk '{print $1}'))"
