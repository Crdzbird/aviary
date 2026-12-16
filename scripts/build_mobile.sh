#!/usr/bin/env bash
# Builds the engines the packages carry for iOS, macOS, Android and the web and
# stages them in bridge/bindings. Each is self contained. The Linux and Windows
# engines come from the Desktop engines workflow (scripts/release/desktop_engines.sh).
# Requires Xcode, ANDROID_NDK_HOME and Emscripten; see docs/MOBILE.md.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
bash "$ROOT/scripts/apple/build_engine.sh"
bash "$ROOT/scripts/android/build_so.sh"
bash "$ROOT/scripts/web/build_wasm.sh"
bash "$ROOT/scripts/node/stage_prebuild.sh"
