# Native multi-platform builds (iOS / Android / macOS / Swift / JVM)

Aviary's C ABI (`libaviary_c`) compiles to every platform and is
consumed by the language bindings. The C ABI calls the CipherBird C ABI
(`cipherbird_*` symbols, header `bridge/cipherbird_c.h` in the CipherBird repo),
so every platform build needs CipherBird's native artifact for that platform.

CipherBird lives at `../cryptolib` (git remote Crdzbird/CipherBird). Set
`CIPHERBIRD_ROOT` if it is not a sibling checkout.

## Prerequisite: CipherBird native artifacts

In the CipherBird repo:

```bash
cd ../cryptolib
bash scripts/ios/build_all.sh
bash scripts/ios/assemble_xcframework.sh
bash scripts/android/build_all.sh
```

That produces the per-slice static archives (`libcipherbird_c_merged.a`) used by
the lite packaging, the dynamic `CipherBird.xcframework` shipped by the
`cipherbird` pub package, and `libcipherbird.so` per Android ABI.

The lite Android build additionally needs CipherBird's static Android archives:

```bash
cd ../cryptolib
for abi in arm64-v8a x86_64; do
  cmake -S . -B build-android-static/$abi \
    -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
    -DANDROID_ABI=$abi -DANDROID_PLATFORM=android-24 \
    -DCIPHERBIRD_STATIC=ON -DCIPHERBIRD_DEPS_ROOT=third_party/android/$abi \
    -DCIPHERBIRD_BUILD_EXAMPLE=OFF -DCIPHERBIRD_BUILD_TESTS=OFF
  cmake --build build-android-static/$abi --target cipherbird_c
done
```

## The two Flutter packages

| Package | Native packaging | CipherBird |
|---|---|---|
| `aviary_lite` | Static merged `Aviary.xcframework` (iOS + macOS) and a self-contained `libaviary_c.so` per Android ABI. | Linked inside the binary. No pub dependency. |
| `aviary` | Dynamic `AviaryC.xcframework` built with `-undefined dynamic_lookup`, and a thin `libaviary_c.so`. | Depends on and re-exports the `cipherbird` pub package, which ships the engine. |

Both expose the same Dart API through `aviary_dart`.

## Build aviary's native artifacts

```bash
# lite: static xcframework into bridge/bindings/aviary_lite/{ios,macos}
bash scripts/apple/build_xcframework.sh

# full: dynamic xcframework into bridge/bindings/aviary/{ios,macos}
bash scripts/apple/build_dynamic_xcframework.sh

# Android, one of:
bash scripts/android/build_so.sh lite   # self-contained .so
bash scripts/android/build_so.sh full   # links libcipherbird.so from the cipherbird package
bash scripts/macos/build_dylib.sh       # self-contained macOS engine for aviary_dart, npm and the jar
bash scripts/web/build_wasm.sh          # WebAssembly engine for aviary_dart in a browser
```

Every build says which CipherBird it bundles. Configuring prints
`aviary: cipherbird revision = <git describe>` and writes it, with the
library and its build time, to `cipherbird_revision.txt` in the build
directory; the engine returns it from `aviary_crypto_backend_version`
(`3.0.0 (CipherBird v1.4.0-13-ge3d93a2)`). A CipherBird library older than
its checkout's last commit is a configure warning, and an error with
`-DAVIARY_REQUIRE_FRESH_CIPHERBIRD=ON`, which `build_dylib.sh` sets: rebuild
it in the CipherBird checkout first (`scripts/build_selfcontained.sh` for the
host library a development build links, `scripts/ios/build_cipherbird_slice.sh
macosx` for the archive `build_dylib.sh` merges).

The Android script strips the output with `llvm-strip --strip-unneeded`. The
lite `.so` is 8 to 9 MB per ABI; the full one is about 1 MB.

## How each binding loads it

| Binding | Native loading |
|---|---|
| Flutter `aviary_lite` | ffiPlugin. iOS/macOS: SPM binary target, the static archive is linked into the app and Dart uses `DynamicLibrary.process()`. Android: `DynamicLibrary.open('libaviary_c.so')`. |
| Flutter `aviary` | ffiPlugin. iOS/macOS: SPM binary target, `AviaryC.framework` and `CipherBird.framework` are both embedded. Android: the loader opens `libcipherbird.so` first, then `libaviary_c.so`. Linux (and Windows once a binary exists): the plugin bundles nothing; `aviary_dart`'s build hook supplies the self contained engine, which carries its own private copy of CipherBird instead of linking the `cipherbird` package's library. |
| Pure Dart `aviary_dart` | macOS arm64, Linux (and Windows once a binary exists): the build hook `hook/build.dart` declares `native/<os>-<arch>/` as a code asset, the Dart or Flutter build copies it next to the executable (`bundle/lib` for `dart build cli`), and the loader reopens it through `aviary_library_path`. On macOS the hook skips the asset when the app's package graph contains `aviary` or `aviary_lite`, since those plugins already link the engine. The package root lookup through `package_config.json` remains as a fallback. `AVIARY_DYLIB` overrides everything. |
| Swift (`bridge/bindings/swift`) | SPM package with binary target xcframeworks (AviaryC + CipherBird). CipherBird ships iOS and macOS as two bundles, so run `bash scripts/apple/vendor_cipherbird.sh` once to merge them into the gitignored `Vendor/CipherBird.xcframework`. |
| Pure Dart `aviary_dart` on the web | `package:aviary_dart/aviary.dart` exports a `dart:js_interop` library instead of the `dart:ffi` one. `Aviary.ensureInitialized()` imports `native/web/aviary.mjs`, which instantiates `aviary.wasm`; Flutter serves both from the package's assets (`assets/packages/aviary_dart/native/web/`). `self.aviaryEngineUrl` on the page or the `AVIARY_WEB_ENGINE` define points elsewhere. |
| JVM | Foreign Function and Memory API loading `libaviary_c` (desktop uses the host dylib). |

## Linux

`scripts/linux/build_so.sh` builds the self-contained `libaviary_c.so` for the
host architecture against CipherBird's merged static archive
(`scripts/build_static_archive_linux.sh` in the CipherBird checkout) and
drops it into `bridge/bindings/dart/native/linux-<x64|arm64>/`. The GitHub
Actions workflow `native-linux.yml` does exactly that on `ubuntu-24.04` and
`ubuntu-24.04-arm`, runs the Dart smoke tests through the build hook, and
uploads the libraries as artifacts; the x64 and arm64 libraries from run
38063524511 are committed under `native/linux-x64` and `native/linux-arm64`.
The engine links CipherBird's from-source OpenSSL 3.6 because Ubuntu's 3.0
lacks AES-256-GCM-SIV, which the sealed mempool needs. Both Flutter plugins
declare Linux with a CMake file that bundles nothing, so a Flutter Linux app
gets these same libraries through the hook; the Dart packages workflow
builds both examples for Linux and checks `bundle/lib/libaviary_c.so`.
Windows has no binary yet: CipherBird's dependency build has no Windows
port, which is the prerequisite, and `src/p2p/tcp_transport.cpp` and
`src/p2p/admission_socket.cpp` need a Winsock port (the rest of the engine
compiles with mingw-w64 GCC 16).

## Web

`scripts/web/build_wasm.sh` builds `bridge/bindings/dart/native/web/aviary.mjs`
and `aviary.wasm` with Emscripten: the aviary core as a static library, the
CipherBird C ABI compiled from that checkout's source with the feature set
of CipherBird's own web engine, and the wasm32 dependencies CipherBird's
`scripts/web/build_all.sh` leaves in `third_party/web/wasm32`. Only the
stateless functions the web library wraps are exported, so the linker keeps
1.1 MB. `bridge/web/aviary_web.cpp` adds three entry points that take each
64 bit argument as two 32 bit halves, because a JavaScript number holds 53
bits. The engine is single threaded; a browser gets hashing, header hashes,
and proof and certificate checks, not nodes or networking. The browser
suite runs with `dart test -p chrome -c dart2js,dart2wasm test/web` in
`bridge/bindings/dart`.

## Privacy manifests

`bridge/apple/PrivacyInfo.xcprivacy` is the single source. It declares no
tracking, no tracking domains, no collected data, and two required reason API
categories: file timestamps (reason C617.1, files inside the app container:
the key value store and OpenSSL's `stat` calls) and system boot time (reason
35F9.1, elapsed time: libsodium's `sysctlbyname`). Copies live in each Swift
target (`Sources/<target>/PrivacyInfo.xcprivacy`, declared as a processed
resource in the manifests of both Flutter plugins and of the Swift binding),
and the dynamic xcframework build embeds it in every `AviaryC.framework`
slice. Edit the source file and copy it to the targets when it changes.

## When the C ABI changes

The Linux engines in `aviary_dart` are built by the Native Linux workflow, so
an ABI addition lands in two commits: first the source change with the Apple
and Android artifacts rebuilt locally, then, once that workflow has run, the
downloaded Linux libraries and the restaged npm prebuilds. The Dart packages
workflow's Linux leg is red in between, because it tests the committed Linux
library against the new Dart code; it goes green on the second commit.

## Publishing notes

- pub only ships git-tracked files and honors the root `.gitignore`, so the
  binaries are force-added and each package has a `.pubignore` that re-includes
  them with `!` patterns.
- `pubspec_overrides.yaml` points `aviary_dart` at `../dart` for local
  development; it is excluded from the archive and the published packages
  resolve `aviary_dart` from pub.
- pub flattens symlinks in the archive. The macOS slice of a versioned
  framework therefore arrives with `Versions/Current` as a real directory. Xcode
  logs "Couldn't resolve framework symlink" as a warning and the build still
  succeeds; the install name points at `Versions/A`, which is unaffected.
- Android plugins must pin the Kotlin JVM target to 17 to match `compileOptions`,
  otherwise Gradle fails with "Inconsistent JVM-target compatibility".

## Why the build is simple

`aviary_c` is pure C++ that only needs CipherBird's header to compile.
Its `cipherbird_*` calls resolve when the final app links (iOS/macOS, or inside
the merged lite archive) or at load time from `libcipherbird.so` (full
Android). The per-platform build compiles aviary's sources only.
