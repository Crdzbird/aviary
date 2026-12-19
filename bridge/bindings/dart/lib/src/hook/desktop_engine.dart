import 'dart:io';

import 'package:hooks/hooks.dart';

import 'engine_source_build.dart';
import 'engine_target.dart';

/// The Linux or Windows engine for a build: the one this package ships, or,
/// when the app's pubspec sets hooks.user_defines.aviary_dart.engine to
/// `source`, a build of the C++ sources around a git or path dependency.
final class DesktopEngine {
  /// The engine for [target] of the build described by [input].
  const factory DesktopEngine(BuildInput input, EngineTarget target) =
      DesktopEngine._;

  const DesktopEngine._(this.input, this.target);

  final BuildInput input;
  final EngineTarget target;

  /// The engine file; [depend] receives every input it read.
  Future<File> resolve(void Function(Uri) depend) async {
    final mode = input.userDefines['engine'] ?? 'bundled';
    return switch (mode) {
      'bundled' => _bundled(depend),
      'source' => _fromSource(depend),
      _ => throw StateError(
        'aviary_dart: hooks.user_defines.aviary_dart.engine is "$mode"; use '
        'bundled or source',
      ),
    };
  }

  File _bundled(void Function(Uri) depend) {
    final file = File.fromUri(
      input.packageRoot.resolve('native/${target.slot}/${target.fileName}'),
    );
    if (!file.existsSync()) {
      throw StateError('aviary_dart: ${file.path} is missing');
    }
    depend(file.uri);
    return file;
  }

  Future<File> _fromSource(void Function(Uri) depend) {
    final sources = EngineSourceBuild.sourcesAbove(input.packageRoot);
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
}
