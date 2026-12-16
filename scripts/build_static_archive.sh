#!/usr/bin/env bash
# Builds one static archive with the whole engine: the aviary core, its C ABI
# and the pinned CipherBird release archive, linked into a single object that
# defines the aviary_* functions and nothing else. Its private libsodium,
# OpenSSL and the rest cannot clash with another copy in the same program.
# The Go module ships one per platform, and any C or C++ program can link it.
#
# Usage: build_static_archive.sh [--arch arm64|amd64] [out-file]
#   out-file defaults to build/static/libaviary_c.a. --arch picks the Mac
#   architecture; Linux and Windows (MSYS2 UCRT64) build for the host.
#   AVIARY_CROSS_PREFIX=x86_64-w64-mingw32- cross builds for Windows, to try a
#   change before CI builds the archive that ships.
#   AVIARY_CIPHERBIRD_CACHE names a directory with downloaded releases.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
die() { echo "ERROR: $*" >&2; exit 1; }
ARCH=""
if [[ "${1:-}" == --arch ]]; then ARCH="${2:?--arch needs arm64 or amd64}"; shift 2; fi
OUT="${1:-$ROOT/build/static/libaviary_c.a}"
CROSS="${AVIARY_CROSS_PREFIX:-}"
case "${CROSS:-$(uname -s)}" in
  x86_64-w64-mingw32-) OS=windows; ARCH=amd64 ;;
  Darwin) OS=darwin ;;
  Linux) OS=linux ;;
  MINGW*|MSYS*|UCRT*) OS=windows ;;
  *) die "unsupported host $(uname -s)" ;;
esac
HOST="$(uname -m)"
case "${ARCH:-$HOST}" in
  arm64|aarch64) ARCH=arm64; MACHINE=arm64 ;;
  amd64|x86_64) ARCH=amd64; MACHINE=x86_64 ;;
  *) die "unsupported architecture ${ARCH:-$HOST}" ;;
esac

BUILD="$ROOT/build-static/$OS-$ARCH"
FLAGS=(-DCMAKE_BUILD_TYPE=Release -DAVIARY_STATIC=ON -DAVIARY_CIPHERBIRD_RELEASE=ON -DAVIARY_BUILD_TESTS=OFF)
[[ -z "${AVIARY_CIPHERBIRD_CACHE:-}" ]] || FLAGS+=("-DAVIARY_CIPHERBIRD_CACHE=$AVIARY_CIPHERBIRD_CACHE")
if [[ "$OS" == darwin ]]; then
  FLAGS+=("-DCMAKE_OSX_ARCHITECTURES=$MACHINE" -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0)
fi
if [[ -n "$CROSS" ]]; then
  FLAGS+=(-DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=AMD64
          "-DCMAKE_C_COMPILER=${CROSS}gcc" "-DCMAKE_CXX_COMPILER=${CROSS}g++")
fi
cmake -S "$ROOT" -B "$BUILD" -G Ninja "${FLAGS[@]}" > /dev/null
cmake --build "$BUILD" --target aviary_c > /dev/null
CIPHERBIRD="$(sed -n 's/^library //p' "$BUILD/cipherbird_revision.txt" | tr -d '\r')"
[[ -f "$CIPHERBIRD" ]] || die "no CipherBird archive at $CIPHERBIRD"

OBJECT="$BUILD/aviary_c.o"
LINKED="$BUILD/linked.o"
NAMES="$BUILD/exports.txt"
awk '/^AVIARY_API/ {found = 1} found {line = line $0 " "}
     found && /\(/ {match(line, /aviary_[a-z0-9_]+[ ]*\(/); name = substr(line, RSTART, RLENGTH)
                    gsub(/[ (]/, "", name); print name; found = 0; line = ""}' \
  "$ROOT/bridge/aviary_c.h" | sort -u > "$NAMES"
WANT="$(grep -c '^AVIARY_API' "$ROOT/bridge/aviary_c.h")"
[[ "$(wc -l < "$NAMES" | tr -d ' ')" == "$WANT" ]] || die "read $(wc -l < "$NAMES") names from the header, expected $WANT"

if [[ "$OS" == darwin ]]; then
  link() {
    ld -r -arch "$MACHINE" -platform_version macos 12.0 "$(xcrun --show-sdk-version)" \
      -exported_symbol '_aviary_*' -o "$LINKED" "$@" \
      -force_load "$BUILD/libaviary_c.a" "$BUILD/libaviary_core.a" "$CIPHERBIRD"
  }
  link
  # ld keeps C common symbols public; giving them storage here makes them private.
  nm -m "$LINKED" | awk '/\(common\)/ {
    size = ("0x" $1); align = 4
    if (match($0, /alignment 2\^[0-9]+/)) align = substr($0, RSTART + 12, RLENGTH - 12)
    print ".globl " $NF "\n.zerofill __DATA,__bss," $NF "," size "," align }' > "$BUILD/common.s"
  if [[ -s "$BUILD/common.s" ]]; then
    clang -arch "$MACHINE" -mmacosx-version-min=12.0 -c "$BUILD/common.s" -o "$BUILD/common.o"
    link "$BUILD/common.o"
  fi
  strip -x -S "$LINKED" -o "$OBJECT"
  nm -gU "$OBJECT" | awk '{sub(/^_/, "", $3); print $3}' | sort -u > "$BUILD/have.txt"
else
  SCRIPT=()
  [[ "$OS" != windows ]] || SCRIPT=(-T "$ROOT/cmake/windows_object.ld")
  "${CROSS}ld" -r -d --force-group-allocation ${SCRIPT[@]+"${SCRIPT[@]}"} -o "$LINKED" \
    --whole-archive "$BUILD/libaviary_c.a" --no-whole-archive "$BUILD/libaviary_core.a" "$CIPHERBIRD"
  case "$OS" in
    linux) python3 "$ROOT/scripts/release/elf_unique_to_global.py" "$LINKED" ;;
    windows) python3 "$ROOT/scripts/release/coff_prepare_private.py" "$LINKED" ;;
  esac
  "${CROSS}objcopy" --strip-debug --keep-global-symbols="$NAMES" "$LINKED" "$OBJECT"
  "${CROSS}strip" --strip-unneeded "$OBJECT"
  "${CROSS}nm" -g --defined-only "$OBJECT" | awk '{print $3}' | sort -u > "$BUILD/have.txt"
fi
cmp -s "$NAMES" "$BUILD/have.txt" || die "the object does not define exactly the aviary_* functions: $(comm -3 "$NAMES" "$BUILD/have.txt" | head -5 | tr -s '\t\n' ' ')"

mkdir -p "$(dirname "$OUT")"
rm -f "$OUT"
ZERO_AR_DATE=1 "${CROSS}ar" rcs "$OUT" "$OBJECT"
echo "built $OUT for $OS/$ARCH ($(wc -c < "$OUT" | tr -d ' ') bytes, $WANT functions)"
