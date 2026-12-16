# Native multi-platform builds (iOS / Android / macOS / Swift / JVM)

Aviary's C ABI (`libaviary_c`) compiles to every platform and is
consumed by the language bindings. Every engine is self contained: CipherBird
and its C libraries are linked in, only the `aviary_*` functions are exported,
and nothing but the system libraries is needed at run time. An app can
therefore use Aviary next to any other copy of CipherBird, libsodium or
OpenSSL.

## Where CipherBird comes from

`cmake/cipherbird_pin.cmake` pins one CipherBird release by tag, commit and
SHA-256, for every platform:

- macOS, Linux and Windows link the static archive that release publishes.
  CMake downloads it at configure time and refuses any other content, so a
  plain `cmake -S . -B build` needs no CipherBird checkout.
- iOS, Android and the web have no published static archive.
  `scripts/cipherbird/build_archives.sh <apple|android|web>` clones the pinned
  commit into `build-cipherbird/` and builds it there with CipherBird's own
  scripts, which fetch the C libraries from pinned, hashed sources. The engine
  scripts below call it themselves.

`CIPHERBIRD_ROOT` names an existing checkout instead; the mobile and web
scripts refuse one that is not at the pinned commit. For a desktop build,
`-DCIPHERBIRD_ROOT=<path>` links the library built in that checkout.

## Build the engines

```bash
export ANDROID_NDK_HOME=...            # the NDK CipherBird pins
bash scripts/apple/build_engine.sh     # iOS, iOS simulator, macOS
bash scripts/android/build_so.sh       # arm64-v8a, x86_64
bash scripts/web/build_wasm.sh         # needs the Emscripten CipherBird pins
bash scripts/node/stage_prebuild.sh    # npm: macOS, Linux and Windows engines
```

`scripts/build_mobile.sh` runs all four. Each script checks what it built: the
exports are exactly the functions of `aviary_c.h`, no library beyond the system
ones is needed, and the engine names the pinned CipherBird release. The same
engine is staged for every package of a platform, so `aviary`, `aviary_lite`,
the Swift package, `aviary_dart`, npm and the jar do not differ.

Configuring prints `aviary: cipherbird revision = <release>` and writes it to
`cipherbird_revision.txt` in the build directory; the engine returns it from
`aviary_crypto_backend_version` (`4.0.0 (CipherBird v2.0.3)`).

## How each binding loads it

| Binding | Native loading |
|---|---|
| Flutter `aviary` and `aviary_lite` | ffiPlugin. iOS/macOS: SPM binary target, `AviaryC.framework` is embedded in the app and Dart uses `DynamicLibrary.process()`. Android: `DynamicLibrary.open('libaviary_c.so')`. Linux and Windows: the plugin bundles nothing; `aviary_dart`'s build hook supplies the engine. |
| Pure Dart `aviary_dart` | macOS arm64, Linux x64 and arm64, Windows x64: the build hook `hook/build.dart` declares the engine as a code asset (on macOS `native/darwin-arm64/`; on Linux and Windows a CI-built engine checked against `native/desktop_engines.sha256`, or a build from a checkout's sources, see the Desktop section), the Dart or Flutter build copies it next to the executable (`bundle/lib` for `dart build cli`), and the loader reopens it through `aviary_library_path`. On macOS the hook skips the asset when the app's package graph contains `aviary` or `aviary_lite`, since those plugins already link the engine. The package root lookup through `package_config.json` remains as a fallback. `AVIARY_DYLIB` overrides everything. |
| Swift (`bridge/bindings/swift`) | SPM package with one binary target, `AviaryC.xcframework`. `scripts/apple/build_engine.sh` assembles the local copy in the gitignored `bridge/bindings/swift/Vendor/`. |
| Pure Dart `aviary_dart` on the web | `package:aviary_dart/aviary.dart` exports a `dart:js_interop` library instead of the `dart:ffi` one. `Aviary.ensureInitialized()` imports `native/web/aviary.mjs`, which instantiates `aviary.wasm`; Flutter serves both from the package's assets (`assets/packages/aviary_dart/native/web/`). `self.aviaryEngineUrl` on the page or the `AVIARY_WEB_ENGINE` define points elsewhere. |
| JVM | Foreign Function and Memory API loading `libaviary_c` (desktop uses the host dylib). |

## Desktop: Linux and Windows

The engines are `libaviary_c-linux-x64.so`, `libaviary_c-linux-arm64.so`
and `aviary_c-windows-x64.dll`, and none is committed. The Desktop engines
workflow (`.github/workflows/desktop-engines.yml`) runs on every push to
`main`, on pull requests and on `aviary_dart-v*` tags:

- `linux` (Ubuntu 22.04 x64 and arm64, GCC 12) and `windows` (Windows
  2025, MSYS2 UCRT64 MinGW-w64) run `scripts/desktop/build_engine.sh
  --tests`: CMake links CipherBird's attested static archive from the
  release pinned in `cmake/cipherbird_pin.cmake`, downloaded and refused
  unless its SHA-256 matches; the whole C++ suite runs; the engine must
  export exactly the functions of `aviary_c.h`, no CipherBird or dependency
  symbol, and need nothing beyond glibc or the Windows system DLLs. The
  engine is attested and uploaded with its SHA-256.
- `check` stages each engine into `aviary_dart` on its own OS
  (`scripts/desktop/stage_engine.sh`) and runs the whole `aviary_dart`
  suite and the `aviary` plugin's engine vectors through the build hook.
- `example` builds the `aviary` example with `flutter build linux` and
  `flutter build windows`, once building the engine from source during the
  app build and once downloading it from a mirror of release assets
  checked against the pin, then runs the widget test and the desktop
  integration test.
- `release`, on a tag, attaches the engines pinned in
  `bridge/bindings/dart/native/desktop_engines.sha256` (the attested files
  of the run in `desktop_engines.run`, refused unless they are the pinned
  content) to that release, which is where the hook downloads them from.

The Windows engine is built with MinGW-w64 because that is what CipherBird's
Windows archive is built with, and because the engine uses `unsigned
__int128`. `src/p2p/net_compat.hpp` maps the TCP transport's and the
admission socket's calls to Winsock 2 (`WSAPoll`, `ioctlsocket`,
`closesocket`). How an app gets the engine, and what users and build
machines need, is in the `aviary_dart` README, "Linux and Windows engines".

## Web

`scripts/web/build_wasm.sh` builds `bridge/bindings/dart/native/web/aviary.mjs`
and `aviary.wasm` with Emscripten: the aviary core as a static library, the
CipherBird C ABI compiled from the pinned commit with the feature set of
CipherBird's own web engine, and its wasm32 dependencies. Only the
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

The Linux and Windows engines are never committed, so an ABI change is one
commit: the Desktop engines workflow builds and tests the new engines, and
an app building from a checkout gets them from the sources. Before a
release, pin the green run with `scripts/release/desktop_engines.sh pin
<run-id>`, then run `scripts/node/stage_prebuild.sh`.

## Publishing notes

- pub only ships git-tracked files and honors the root `.gitignore`, so the
  binaries are force-added and each package has a `.pubignore` that re-includes
  them with `!` patterns.
- The Linux and Windows engines are not in git and need not be in the
  archive: tag `aviary_dart-v<version>` first so the release carries the
  pinned engines the hook downloads. A package staged with
  `scripts/release/desktop_engines.sh stage` into `native/<os>-<arch>/`
  ships them too, and the hook still checks them against the pins.
- `pubspec_overrides.yaml` points `aviary_dart` at `../dart` for local
  development; it is excluded from the archive and the published packages
  resolve `aviary_dart` from pub.
- pub flattens symlinks in the archive. The macOS slice of a versioned
  framework therefore arrives with `Versions/Current` as a real directory. Xcode
  logs "Couldn't resolve framework symlink" as a warning and the build still
  succeeds; the install name points at `Versions/A`, which is unaffected.
- Android plugins must pin the Kotlin JVM target to 17 to match `compileOptions`,
  otherwise Gradle fails with "Inconsistent JVM-target compatibility".
