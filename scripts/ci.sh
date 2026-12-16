#!/usr/bin/env bash
# Full CI gate: C++ build + tests, a sanitized pass, the Dart & Go bindings, and
# Flutter analyze. Run locally or from .github/workflows/ci.yml.
#
# The build links the CipherBird release pinned in cmake/cipherbird_pin.cmake.
# Set CIPHERBIRD_ROOT to link a CipherBird checkout you built instead.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

CMAKE_ARGS=()
if [[ -n "${CIPHERBIRD_ROOT:-}" ]]; then CMAKE_ARGS+=("-DCIPHERBIRD_ROOT=${CIPHERBIRD_ROOT}"); fi

echo "-- 1/6  C++ build + tests --------------------------------------------"
cmake -S . -B build -G "Unix Makefiles" ${CMAKE_ARGS[@]+"${CMAKE_ARGS[@]}"}
cmake --build build
ctest --test-dir build --output-on-failure

echo "-- 2/6  ASan + UBSan -------------------------------------------------"
cmake -S . -B build-asan -G "Unix Makefiles" -DAVIARY_SANITIZE=ON ${CMAKE_ARGS[@]+"${CMAKE_ARGS[@]}"}
cmake --build build-asan
ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build-asan --output-on-failure

echo "-- 3/6  Dart binding -------------------------------------------------"
( cd bridge/bindings/dart && dart pub get && dart run bin/demo.dart && dart run bin/node_demo.dart )

echo "-- 4/6  Go binding ---------------------------------------------------"
( cd bridge/bindings/go && CGO_ENABLED=1 go vet -tags aviary_shared ./... && CGO_ENABLED=1 go test -tags aviary_shared ./... && CGO_ENABLED=1 go run -tags aviary_shared ./cmd/demo )
for example in atlas interop sentinel; do ( cd "examples/$example/server" && CGO_ENABLED=1 go build -tags aviary_shared -o /dev/null ./... ); done

echo "-- 5/6  JVM binding (Java + Kotlin) ----------------------------------"
if command -v javac >/dev/null 2>&1; then
  LIB="$ROOT/build/libaviary_c.dylib"
  [[ -f "$LIB" ]] || LIB="$ROOT/build/libaviary_c.so"
  ( cd bridge/bindings/jvm && javac {src,ffm,demo}/aviary/*.java -d out \
      && java --enable-native-access=ALL-UNNAMED -cp out -Daviary.path="$LIB" aviary.Main >/dev/null \
      && echo "  Java demo OK" )
  if command -v kotlinc >/dev/null 2>&1; then
    ( cd bridge/bindings/jvm && kotlinc demo/Demo.kt -cp out -include-runtime -d demo.jar 2>/dev/null \
        && java --enable-native-access=ALL-UNNAMED -cp out:demo.jar -Daviary.path="$LIB" DemoKt >/dev/null \
        && echo "  Kotlin demo OK" )
  fi
else
  echo "javac not installed - skipping JVM"
fi

echo "-- 6/6  Flutter example (analyze, test) ------------------------------"
if command -v flutter >/dev/null 2>&1; then
  ( cd examples/aviary_demo && flutter pub get && flutter analyze && flutter test )
else
  echo "flutter not installed - skipping analyze"
fi

echo
echo "ok CI passed"
