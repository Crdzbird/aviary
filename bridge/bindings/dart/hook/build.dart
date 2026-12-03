import 'dart:io';
import 'dart:isolate';

import 'package:code_assets/code_assets.dart';
import 'package:hooks/hooks.dart';

import 'src/desktop_engine.dart';
import 'src/engine_target.dart';

/// The Flutter plugins that link the macOS engine into the app through their
/// own xcframeworks.
const _macOSPlugins = ['aviary', 'aviary_lite'];

/// Bundles the engine for the target as a code asset, so a Dart or Flutter
/// application on Linux, Windows or macOS carries the library with its
/// executable and loads it with no package config and no AVIARY_DYLIB.
///
/// Linux and Windows: the engine is a CI build, checked against the SHA-256
/// pinned in native/desktop_engines.sha256, or a build from the C++ sources
/// when this package comes from a checkout of the repository. See
/// [DesktopEngine] and the README, "Linux and Windows engines".
///
/// macOS: the prebuilt engine in `native/darwin-<arch>/`, unless the
/// application depends on the aviary or aviary_lite plugin: those link the
/// engine themselves (aviary against the CipherBird framework of the
/// cipherbird package), and a second copy would end up in the app. The hook
/// runs with the package config of the application, so that check sees the
/// whole dependency graph. iOS and Android are always served by the plugins.
void main(List<String> args) async {
  await build(args, (input, output) async {
    if (!input.config.buildCodeAssets) return;
    final code = input.config.code;
    final desktop = EngineTarget.of(code.targetOS, code.targetArchitecture);
    if (desktop != null) {
      final engine = await DesktopEngine(
        input,
        desktop,
      ).resolve(output.dependencies.add);
      _add(input, output, engine.uri);
      return;
    }
    if (code.targetOS != OS.macOS || !_macOSBundles(output)) return;
    final arch = code.targetArchitecture;
    if (arch != Architecture.x64 && arch != Architecture.arm64) return;
    final file = input.packageRoot.resolve(
      'native/darwin-${arch.name}/libaviary_c.dylib',
    );
    if (await File.fromUri(file).exists()) _add(input, output, file);
  });
}

void _add(BuildInput input, BuildOutputBuilder output, Uri file) =>
    output.assets.code.add(
      CodeAsset(
        package: input.packageName,
        name: 'aviary.dart',
        linkMode: DynamicLoadingBundled(),
        file: file,
      ),
    );

bool _macOSBundles(BuildOutputBuilder output) {
  final config = Isolate.packageConfigSync;
  if (config != null) output.dependencies.add(config);
  return !_macOSPlugins.any(_inGraph);
}

bool _inGraph(String package) =>
    Isolate.resolvePackageUriSync(Uri.parse('package:$package/')) != null;
