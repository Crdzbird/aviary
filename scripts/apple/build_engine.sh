#!/usr/bin/env bash
# Builds the self-contained Apple engine: the aviary core, its C ABI and
# CipherBird linked into one dynamic library per slice that exports only the
# aviary_* functions and needs nothing but the system libraries. The same
# engine is staged for every package:
#   AviaryC.xcframework   aviary and aviary_lite (each platform directory gets
#                         its own slices) and the Swift package (all of them)
#   libaviary_c.dylib     aviary_dart, the npm package and the JVM jar (macOS,
#                         one per architecture)
# The macOS framework holds both architectures, because a Flutter release
# build makes a universal app.
#
# macOS links the released CipherBird archive; the iOS slices link archives
# built by scripts/cipherbird/build_archives.sh (override the checkout with
# CIPHERBIRD_ROOT).
# Usage: build_engine.sh [slice ...]   iphoneos, iphonesimulator, macosx
#        Nothing is staged unless all three slices are built.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="$ROOT/build-apple"
NAME=AviaryC
VERSION="$(tr -d '[:space:]' < "$ROOT/VERSION")"
SLICES=("$@")
[[ ${#SLICES[@]} -gt 0 ]] || SLICES=(iphoneos iphonesimulator macosx)
WANT="$(grep -c '^AVIARY_API' "$ROOT/bridge/aviary_c.h")"
die() { echo "ERROR: $*" >&2; exit 1; }

SOURCE=""
for slice in "${SLICES[@]}"; do
  if [[ "$slice" != macosx && -z "$SOURCE" ]]; then SOURCE="$(bash "$ROOT/scripts/cipherbird/build_archives.sh" apple)"; fi
done
TAG="$(sed -n 's/^set(AVIARY_CIPHERBIRD_TAG "\(.*\)")$/\1/p' "$ROOT/cmake/cipherbird_pin.cmake")"

build_library() {
  local slice="$1" arch="$2" name="$1" flags
  [[ "$arch" == arm64 ]] || name="$slice-$arch"
  flags=(-DCMAKE_BUILD_TYPE=Release -DAVIARY_BUILD_TESTS=OFF "-DCMAKE_OSX_ARCHITECTURES=$arch")
  if [[ "$slice" == macosx ]]; then
    flags+=(-DCMAKE_OSX_DEPLOYMENT_TARGET=12.0 -DAVIARY_CIPHERBIRD_RELEASE=ON)
    [[ -z "${AVIARY_CIPHERBIRD_CACHE:-}" ]] || flags+=("-DAVIARY_CIPHERBIRD_CACHE=$AVIARY_CIPHERBIRD_CACHE")
  else
    flags+=(-DCMAKE_SYSTEM_NAME=iOS "-DCMAKE_OSX_SYSROOT=$slice" -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DAVIARY_REQUIRE_FRESH_CIPHERBIRD=ON
      "-DCIPHERBIRD_ROOT=$SOURCE" "-DCIPHERBIRD_C_INCLUDE_DIR=$SOURCE/bridge"
      "-DCIPHERBIRD_C_LIBRARY=$SOURCE/build/ios/$slice/libcipherbird_c_merged.a;-framework Security;-framework CoreFoundation")
  fi
  rm -rf "${BUILD:?}/$name"
  cmake -S "$ROOT" -B "$BUILD/$name" -G Ninja "${flags[@]}" > "$BUILD/$name.log" 2>&1 \
    || { tail -40 "$BUILD/$name.log"; die "configuring $name failed"; }
  cmake --build "$BUILD/$name" --target aviary_c >> "$BUILD/$name.log" 2>&1 \
    || { tail -40 "$BUILD/$name.log"; die "building $name failed"; }
  grep -qx "revision $TAG" "$BUILD/$name/cipherbird_revision.txt" || die "$name does not bundle CipherBird $TAG"
}

check_library() {
  local lib="$1" arch
  for arch in $(lipo -archs "$lib"); do check_slice "$lib" "$arch"; done
}

check_slice() {
  local lib="$1" arch="$2" extra have
  extra="$(otool -arch "$arch" -L "$lib" | tail -n +3 | awk '{print $1}' | grep -vE '^(/usr/lib/|/System/Library/)' || true)"
  [[ -z "$extra" ]] || die "$lib needs more than the system libraries: $extra"
  extra="$(nm -arch "$arch" -gU "$lib" | awk '{print $3}' | grep -v '^_aviary_' || true)"
  [[ -z "$extra" ]] || die "$lib exports more than aviary_*: $(echo "$extra" | head -3)"
  have="$(nm -arch "$arch" -gU "$lib" | grep -c ' _aviary_')"
  [[ "$have" == "$WANT" ]] || die "$lib exports $have functions, the header declares $WANT"
}

info_plist() {
  local slice="$1" platform key minimum
  case "$slice" in
    iphoneos) platform=iPhoneOS; key=MinimumOSVersion; minimum=15.0 ;;
    iphonesimulator) platform=iPhoneSimulator; key=MinimumOSVersion; minimum=15.0 ;;
    macosx) platform=MacOSX; key=LSMinimumSystemVersion; minimum=12.0 ;;
  esac
  cat <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleDevelopmentRegion</key><string>en</string>
  <key>CFBundleExecutable</key><string>$NAME</string>
  <key>CFBundleIdentifier</key><string>com.aviary.$NAME</string>
  <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
  <key>CFBundleName</key><string>$NAME</string>
  <key>CFBundlePackageType</key><string>FMWK</string>
  <key>CFBundleShortVersionString</key><string>$VERSION</string>
  <key>CFBundleVersion</key><string>$VERSION</string>
  <key>CFBundleSupportedPlatforms</key><array><string>$platform</string></array>
  <key>$key</key><string>$minimum</string>
</dict></plist>
EOF
}

make_framework() {
  local slice="$1" framework="$BUILD/$1/$NAME.framework" body resources id link
  rm -rf "$framework"
  if [[ "$slice" == macosx ]]; then
    body="$framework/Versions/A"
    resources="$body/Resources"
    id="@rpath/$NAME.framework/Versions/A/$NAME"
  else
    body="$framework"
    resources="$framework"
    id="@rpath/$NAME.framework/$NAME"
  fi
  mkdir -p "$body/Headers" "$body/Modules" "$resources"
  if [[ "$slice" == macosx ]]; then
    lipo -create "$BUILD"/macosx{,-x86_64}/libaviary_c.dylib -output "$body/$NAME"
  else
    cp "$BUILD/$slice/libaviary_c.dylib" "$body/$NAME"
  fi
  install_name_tool -id "$id" "$body/$NAME" 2> /dev/null
  strip -x "$body/$NAME" 2> /dev/null
  check_library "$body/$NAME"
  cp "$ROOT/bridge/aviary_c.h" "$body/Headers/"
  printf 'framework module %s {\n    header "aviary_c.h"\n    export *\n}\n' "$NAME" > "$body/Modules/module.modulemap"
  info_plist "$slice" > "$resources/Info.plist"
  cp "$ROOT/bridge/apple/PrivacyInfo.xcprivacy" "$resources/"
  if [[ "$slice" == macosx ]]; then
    ln -s A "$framework/Versions/Current"
    for link in "$NAME" Headers Modules Resources; do ln -s "Versions/Current/$link" "$framework/$link"; done
  fi
  codesign -f -s - "$framework" 2> /dev/null
  echo "ok: $slice $(stat -f %z "$body/$NAME") bytes, $WANT functions, CipherBird $TAG"
}

assemble() {
  local out="$1/$NAME.xcframework" args=() slice
  shift
  for slice in "$@"; do args+=(-framework "$BUILD/$slice/$NAME.framework"); done
  mkdir -p "$(dirname "$out")"
  rm -rf "$out"
  xcodebuild -create-xcframework "${args[@]}" -output "$out" > /dev/null
  echo "staged $out"
}

mkdir -p "$BUILD"
for slice in "${SLICES[@]}"; do
  build_library "$slice" arm64
  [[ "$slice" != macosx ]] || build_library "$slice" x86_64
  make_framework "$slice"
done
[[ ${#SLICES[@]} -eq 3 ]] || exit 0

BINDINGS="$ROOT/bridge/bindings"
for plugin in aviary aviary_lite; do
  assemble "$BINDINGS/$plugin/ios/$plugin" iphoneos iphonesimulator
  assemble "$BINDINGS/$plugin/macos/$plugin" macosx
done
assemble "$BINDINGS/swift/Vendor" iphoneos iphonesimulator macosx

stage_dylib() {
  local dylib="$BINDINGS/dart/native/$2/libaviary_c.dylib"
  mkdir -p "$(dirname "$dylib")"
  cp "$BUILD/$1/libaviary_c.dylib" "$dylib"
  install_name_tool -id "@rpath/libaviary_c.dylib" "$dylib" 2> /dev/null
  strip -x "$dylib" 2> /dev/null
  codesign -f -s - "$dylib" 2> /dev/null
  check_library "$dylib"
  echo "staged $dylib"
}
stage_dylib macosx darwin-arm64
stage_dylib macosx-x86_64 darwin-x64
for arch in arm64 amd64; do
  bash "$ROOT/scripts/build_static_archive.sh" --arch "$arch" "$BINDINGS/go/aviary/libaviary_c_darwin_$arch.a"
done
