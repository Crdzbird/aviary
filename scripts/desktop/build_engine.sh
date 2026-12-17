#!/usr/bin/env bash
# Builds the self-contained desktop engine for the host and checks it:
#   Linux x64 or arm64       libaviary_c-linux-<arch>.so
#   Windows x64 (MSYS2 UCRT64 shell, MinGW-w64)   aviary_c-windows-x64.dll
# CipherBird is linked in from the static archive of the release pinned in
# cmake/cipherbird_pin.cmake, downloaded and checked by SHA-256 at configure
# time (cmake/cipherbird_release.cmake); its symbols stay out of the export
# table. libstdc++ and libgcc (and winpthread on Windows) are linked in, so
# the engine needs only the system C library: glibc on Linux, the Universal
# C Runtime that ships with Windows 10 and later on Windows.
#
# Usage: build_engine.sh [--tests] <out-dir>
#   --tests   also build and run the C++ test suite (ctest) against the same
#             configuration before packaging.
# Writes <out-dir>/<asset> and <out-dir>/<asset>.sha256 (sha256sum format).
# Requires cmake 3.20+, ninja and a C++20 compiler; on Linux GCC 12 or newer
# (CI builds on Ubuntu 22.04, so the engine runs on glibc 2.35 and newer).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TESTS=OFF
if [[ "${1:-}" == "--tests" ]]; then TESTS=ON; shift; fi
OUT="${1:?usage: build_engine.sh [--tests] <out-dir>}"
die() { echo "ERROR: $*" >&2; exit 1; }
trap 'echo "ERROR: ${BASH_SOURCE[0]} failed at line $LINENO: $BASH_COMMAND" >&2' ERR
# Counts the names on stdin that start with one of the given prefixes; never
# fails on zero, unlike grep -c under set -o pipefail.
count() { awk -v re="^($1)" '$0 ~ re {n++} END {print n + 0}'; }
LEAKY='cipherbird_|crypto_|sodium_|OQS_|blst_|EVP_'

case "$(uname -s)" in
  Linux) OS=linux ;;
  MINGW*|MSYS*|UCRT*) OS=windows ;;
  *) die "unsupported host $(uname -s): build on Linux or in an MSYS2 UCRT64 shell" ;;
esac
case "$(uname -m)" in
  x86_64|amd64) ARCH=x64 ;;
  aarch64|arm64) ARCH=arm64 ;;
  *) die "unsupported architecture $(uname -m)" ;;
esac
[[ "$OS" == windows && "$ARCH" != x64 ]] && die "the Windows engine is built for x64 only"

BUILD="${AVIARY_DESKTOP_BUILD_DIR:-$ROOT/build-desktop}"
FLAGS=(-DCMAKE_BUILD_TYPE=Release -DAVIARY_CIPHERBIRD_RELEASE=ON -DAVIARY_BUILD_TESTS="$TESTS")
if [[ "$OS" == linux ]]; then
  LIB=libaviary_c.so; ASSET="libaviary_c-linux-$ARCH.so"
  FLAGS+=("-DCMAKE_SHARED_LINKER_FLAGS=-static-libstdc++ -static-libgcc -Wl,-z,defs"
          "-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc")
else
  LIB=aviary_c.dll; ASSET="aviary_c-windows-x64.dll"
  FLAGS+=("-DCMAKE_EXE_LINKER_FLAGS=-static")
fi
[[ -n "${AVIARY_CIPHERBIRD_CACHE:-}" ]] && FLAGS+=("-DAVIARY_CIPHERBIRD_CACHE=$AVIARY_CIPHERBIRD_CACHE")

cmake -S "$ROOT" -B "$BUILD" -G Ninja "${FLAGS[@]}"
if [[ "$TESTS" == ON ]]; then
  cmake --build "$BUILD"
  ctest --test-dir "$BUILD" --output-on-failure -j "$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"
else
  cmake --build "$BUILD" --target aviary_c
fi

mkdir -p "$OUT"
cp "$BUILD/$LIB" "$OUT/$ASSET"
strip --strip-unneeded "$OUT/$ASSET"
WANT="$(grep -c '^AVIARY_API' "$ROOT/bridge/aviary_c.h")"

if [[ "$OS" == linux ]]; then
  EXPORTS="$(nm -D --defined-only "$OUT/$ASSET" | awk '$2 == "T" {print $3}')"
  HAVE="$(echo "$EXPORTS" | count aviary_)"
  LEAK="$(echo "$EXPORTS" | count "$LEAKY")"
  NEEDED="$(readelf -d "$OUT/$ASSET" | awk '/NEEDED/ {gsub(/[][]/, "", $5); print $5}')"
  EXTRA="$(echo "$NEEDED" | grep -vE '^(libc|libm|libpthread|libdl|librt|ld-linux[a-z0-9_-]*)\.so(\.[0-9]+)*$' || true)"
  [[ -z "$EXTRA" ]] || die "$ASSET needs libraries beyond glibc: $EXTRA"
  GLIBC="$(objdump -T "$OUT/$ASSET" | grep -oE 'GLIBC_[0-9.]+' | sort -t. -k2,2n -k3,3n -u | tail -1)"
  echo "needed: $(echo "$NEEDED" | tr '\n' ' ')"
  echo "newest glibc symbol: $GLIBC"
else
  EXPORTS="$(objdump -p "$OUT/$ASSET" | sed -n '/\[Ordinal\/Name Pointer\] Table/,/^$/p' | awk '/\[ *[0-9]+\]/ {print $NF}')"
  HAVE="$(echo "$EXPORTS" | count aviary_)"
  LEAK="$(echo "$EXPORTS" | count "$LEAKY")"
  DLLS="$(objdump -p "$OUT/$ASSET" | awk '/DLL Name:/ {print $3}')"
  EXTRA="$(echo "$DLLS" | grep -viE '^(kernel32|advapi32|ws2_32|crypt32|user32|bcrypt|ntdll|api-ms-win-[a-z0-9-]+)\.dll$' || true)"
  [[ -z "$EXTRA" ]] || die "$ASSET needs DLLs beyond Windows itself: $EXTRA"
  echo "imports: $(echo "$DLLS" | tr '\n' ' ')"
fi
[[ "$HAVE" == "$WANT" ]] || die "$ASSET exports $HAVE aviary_ functions, the header declares $WANT"
[[ "$LEAK" == 0 ]] || die "$ASSET exports $LEAK CipherBird or dependency symbols"

bash "$ROOT/scripts/release/check_sizes.sh" "$OUT/$ASSET"

( cd "$OUT" && if command -v sha256sum > /dev/null; then sha256sum "$ASSET"; else shasum -a 256 "$ASSET"; fi ) > "$OUT/$ASSET.sha256"
echo "built $OUT/$ASSET ($HAVE exports, $(du -h "$OUT/$ASSET" | cut -f1)): $(cut -d' ' -f1 "$OUT/$ASSET.sha256")"
