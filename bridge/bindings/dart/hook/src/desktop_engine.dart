import 'dart:io';

import 'package:hooks/hooks.dart';

import 'engine_download.dart';
import 'engine_pins.dart';
import 'engine_source_build.dart';
import 'engine_target.dart';

/// Finds the Linux or Windows engine for a build, in this order unless the
/// app's pubspec picks one with hooks.user_defines.aviary_dart.engine:
///   prebuilt  `native/<slot>/` holds a staged engine; it must match the pin.
///   source    the C++ sources are present (git or path dependency); the
///             engine is built from them with CMake.
///   download  the release asset of this version is fetched from GitHub (or
///             hooks.user_defines.aviary_dart.engine_mirror) and must match
///             the pin.
/// Every failure stops the build; no engine is used unchecked.
final class DesktopEngine {
  /// The engine for [target] of the build described by [input].
  const factory DesktopEngine(BuildInput input, EngineTarget target) =
      DesktopEngine._;

  const DesktopEngine._(this.input, this.target);

  final BuildInput input;
  final EngineTarget target;

  /// The verified engine file; [depend] receives every input it read.
  Future<File> resolve(void Function(Uri) depend) async {
    final root = input.packageRoot;
    final pins = EnginePins.load(root);
    depend(root.resolve(EnginePins.pinsPath));
    depend(root.resolve('pubspec.yaml'));
    final mode = input.userDefines['engine'] ?? 'auto';
    final staged = File.fromUri(
      root.resolve('native/${target.slot}/${target.fileName}'),
    );
    final sources = EngineSourceBuild.sourcesAbove(root);
    if (mode == 'prebuilt' || (mode == 'auto' && staged.existsSync())) {
      depend(staged.uri);
      await pins.check(staged, target.assetName);
      return staged;
    }
    if (mode == 'source' || (mode == 'auto' && sources != null)) {
      if (sources == null) {
        throw StateError(
          'aviary_dart: engine: source needs a git or path dependency',
        );
      }
      final shared = input.outputDirectoryShared;
      final build = EngineSourceBuild(sources, shared.resolve('engine-build/'));
      build.inputs().forEach(depend);
      return build.build(target.fileName, shared.resolve('cipherbird/'));
    }
    if (mode != 'download' && mode != 'auto') {
      throw StateError(
        'aviary_dart: hooks.user_defines.aviary_dart.engine is "$mode"; use '
        'auto, prebuilt, source or download',
      );
    }
    final mirror = input.userDefines['engine_mirror'];
    final base = mirror is String
        ? _base(mirror)
        : EngineDownload.releaseBase(pins);
    final download = EngineDownload(
      input.outputDirectoryShared.resolve('engines/'),
      base,
      pins,
    );
    try {
      return await download.fetch(target.assetName, target.fileName);
    } on IOException catch (e) {
      throw StateError(
        'aviary_dart: could not fetch ${target.assetName} from $base ($e). '
        'Allow HTTPS to github.com (http_proxy and https_proxy are honored), '
        'or point hooks.user_defines.aviary_dart.engine_mirror at a copy.',
      );
    }
  }

  Uri _base(String mirror) {
    final asUrl = Uri.tryParse(mirror);
    if (asUrl != null && (asUrl.scheme == 'https' || asUrl.scheme == 'http')) {
      return mirror.endsWith('/') ? asUrl : Uri.parse('$mirror/');
    }
    final dir = input.userDefines.path('engine_mirror')!.toString();
    return Uri.parse(dir.endsWith('/') ? dir : '$dir/');
  }
}
