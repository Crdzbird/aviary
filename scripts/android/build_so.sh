#!/usr/bin/env bash
# Builds the self-contained Android engine, libaviary_c.so per ABI, and stages
# it for the aviary and aviary_lite plugins. CipherBird is linked in from the
# archives of scripts/cipherbird/build_archives.sh (override the checkout with
# CIPHERBIRD_ROOT); only the aviary_* functions are exported.
# Usage: build_so.sh            requires ANDROID_NDK_HOME
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
: "${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME}"
export ANDROID_NDK_HOME
ABIS="${AVIARY_ANDROID_ABIS:-arm64-v8a armeabi-v7a x86_64}"
BUILD="$ROOT/build-android"
WANT="$(grep -c '^AVIARY_API' "$ROOT/bridge/aviary_c.h")"
TAG="$(sed -n 's/^set(AVIARY_CIPHERBIRD_TAG "\(.*\)")$/\1/p' "$ROOT/cmake/cipherbird_pin.cmake")"
TOOLS="$(echo "$ANDROID_NDK_HOME"/toolchains/llvm/prebuilt/*/bin)"
die() { echo "ERROR: $*" >&2; exit 1; }
SOURCE="$(AVIARY_ANDROID_ABIS="$ABIS" bash "$ROOT/scripts/cipherbird/build_archives.sh" android)"

for abi in $ABIS; do
  engine="$SOURCE/build-android-static/$abi/libcipherbird_c.a"
  for dep in libsodium libblake3 liboqs libcrypto libblst libsecp256k1; do
    engine="$engine;$SOURCE/third_party/android/$abi/lib/$dep.a"
  done
  mkdir -p "$BUILD"
  rm -rf "${BUILD:?}/$abi"
  cmake -B "$BUILD/$abi" -S "$ROOT" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-24 -DCMAKE_BUILD_TYPE=Release -DAVIARY_REQUIRE_FRESH_CIPHERBIRD=ON \
    -DCIPHERBIRD_ROOT="$SOURCE" -DCIPHERBIRD_C_INCLUDE_DIR="$SOURCE/bridge" \
    -DCIPHERBIRD_C_LIBRARY="$engine" > "$BUILD/$abi.log" 2>&1 \
    || { tail -40 "$BUILD/$abi.log"; die "configuring $abi failed"; }
  cmake --build "$BUILD/$abi" --target aviary_c >> "$BUILD/$abi.log" 2>&1 \
    || { tail -40 "$BUILD/$abi.log"; die "building $abi failed"; }
  grep -qx "revision $TAG" "$BUILD/$abi/cipherbird_revision.txt" || die "$abi does not bundle CipherBird $TAG"
  lib="$BUILD/$abi/libaviary_c.so"
  "$TOOLS/llvm-strip" --strip-unneeded "$lib"
  exports="$("$TOOLS/llvm-nm" -D --defined-only "$lib" | awk '{print $3}')"
  [[ "$(echo "$exports" | grep -c '^aviary_')" == "$WANT" && "$(echo "$exports" | grep -vc '^aviary_')" == 0 ]] \
    || die "$abi does not export exactly the $WANT functions of aviary_c.h"
  needed="$("$TOOLS/llvm-readelf" -d "$lib" | sed -n 's/.*NEEDED.*\[\(.*\)\]/\1/p' | grep -vxE 'lib(c|m|dl|log)\.so' || true)"
  [[ -z "$needed" ]] || die "$abi needs more than the system libraries: $needed"
  for plugin in aviary aviary_lite; do
    out="$ROOT/bridge/bindings/$plugin/android/src/main/jniLibs/$abi"
    mkdir -p "$out"
    cp "$lib" "$out/"
  done
  echo "ok: $abi $(wc -c < "$lib" | tr -d ' ') bytes, $WANT functions, CipherBird $TAG"
done
