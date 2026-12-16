#!/usr/bin/env bash
# Builds the static CipherBird archives its release does not publish: iOS,
# Android and WebAssembly. Desktop engines need none of this; they link the
# released archive (cmake/cipherbird_release.cmake).
#
# The source is the commit pinned in cmake/cipherbird_pin.cmake, cloned into
# build-cipherbird/, or the checkout named by CIPHERBIRD_ROOT, which must be at
# that commit. CipherBird's own scripts fetch and build its C libraries from
# their pinned, hashed sources; what is already built is kept.
#
# Usage: build_archives.sh <apple|android|web>
# Writes nothing to stdout but the path of the checkout.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TARGET="${1:-}"
die() { echo "ERROR: $*" >&2; exit 1; }
pin() { sed -n "s/^set(AVIARY_CIPHERBIRD_$1 \"\\(.*\\)\")\$/\\1/p" "$ROOT/cmake/cipherbird_pin.cmake"; }
TAG="$(pin TAG)"
COMMIT="$(pin COMMIT)"
SOURCE="${CIPHERBIRD_ROOT:-$ROOT/build-cipherbird}"

if [[ -z "${CIPHERBIRD_ROOT:-}" ]]; then
  if [[ "$(git -C "$SOURCE" rev-parse HEAD 2>/dev/null || true)" != "$COMMIT" ]]; then
    rm -rf "$SOURCE"
    git clone --quiet --depth 1 --branch "$TAG" https://github.com/Crdzbird/CipherBird.git "$SOURCE" >&2
  fi
fi
HAVE="$(git -C "$SOURCE" rev-parse HEAD 2>/dev/null || true)"
[[ "$HAVE" == "$COMMIT" ]] || die "$SOURCE is at ${HAVE:-no commit}, but cmake/cipherbird_pin.cmake pins $TAG ($COMMIT)"
DEPS=(libsodium blake3 openssl liboqs blst secp256k1)

case "$TARGET" in
  apple)
    for slice in iphoneos iphonesimulator; do
      for dep in "${DEPS[@]}"; do bash "$SOURCE/scripts/ios/deps/build_$dep.sh" "$slice" >&2; done
      [[ -f "$SOURCE/build/ios/$slice/libcipherbird_c_merged.a" ]] \
        || bash "$SOURCE/scripts/ios/build_cipherbird_slice.sh" "$slice" >&2
    done
    ;;
  android)
    : "${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME to the NDK in scripts/lib/toolchain_pins.sh of CipherBird}"
    for abi in ${AVIARY_ANDROID_ABIS:-arm64-v8a armeabi-v7a x86_64}; do
      for dep in "${DEPS[@]}"; do bash "$SOURCE/scripts/android/deps/build_$dep.sh" "$abi" >&2; done
      out="$SOURCE/build-android-static/$abi"
      [[ -f "$out/libcipherbird_c.a" ]] && continue
      cmake -B "$out" -S "$SOURCE" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-24 -DCMAKE_BUILD_TYPE=Release \
        -DCIPHERBIRD_STATIC=ON -DCIPHERBIRD_DEPS_ROOT="$SOURCE/third_party/android/$abi" \
        -DCMAKE_CXX_FLAGS="-ffunction-sections -fdata-sections" \
        -DCIPHERBIRD_BUILD_EXAMPLE=OFF -DCIPHERBIRD_BUILD_TESTS=OFF >&2
      cmake --build "$out" --target cipherbird_c >&2
    done
    ;;
  web)
    [[ -f "$SOURCE/third_party/web/wasm32/lib/liboqs.a" ]] || bash "$SOURCE/scripts/web/build_all.sh" >&2
    ;;
  *) die "usage: build_archives.sh <apple|android|web>" ;;
esac
echo "$SOURCE"
