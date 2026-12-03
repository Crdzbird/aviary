import 'dart:io';

import 'package:crypto/crypto.dart';

/// The SHA-256 of each desktop engine this package version accepts, read
/// from native/desktop_engines.sha256 (sha256sum format), and the release
/// those engines are attached to, `aviary_dart-v<version>`.
final class EnginePins {
  /// Reads the pins and the version of the package at [packageRoot].
  static EnginePins load(Uri packageRoot) {
    final pins = File.fromUri(packageRoot.resolve(pinsPath));
    final hashes = <String, String>{};
    final lines = pins.existsSync() ? pins.readAsLinesSync() : const <String>[];
    for (final line in lines) {
      final m = RegExp(r'^([0-9a-f]{64}) [ *]?(\S+)$').firstMatch(line.trim());
      if (m != null) hashes[m.group(2)!] = m.group(1)!;
    }
    final pubspec = File.fromUri(packageRoot.resolve('pubspec.yaml'));
    final version = RegExp(
      r'^version:\s*(\S+)',
      multiLine: true,
    ).firstMatch(pubspec.readAsStringSync())?.group(1);
    if (version == null) {
      throw StateError('aviary_dart: pubspec has no version');
    }
    return EnginePins._(hashes, version);
  }

  const EnginePins._(this._hashes, this.version);

  /// Where the pins live inside the package.
  static const pinsPath = 'native/desktop_engines.sha256';

  final Map<String, String> _hashes;

  /// This package's version.
  final String version;

  /// The GitHub release that carries this version's engines.
  String get releaseTag => 'aviary_dart-v$version';

  /// The pinned SHA-256 of [assetName], or null when none is pinned.
  String? of(String assetName) => _hashes[assetName];

  /// The SHA-256 of [file], hex encoded.
  static Future<String> digest(File file) async =>
      (await sha256.bind(file.openRead()).first).toString();

  /// Throws unless [file] has the pinned SHA-256 of [assetName].
  Future<void> check(File file, String assetName) async {
    final want = of(assetName);
    if (want == null) {
      throw StateError(
        'aviary_dart $version pins no engine named $assetName in $pinsPath',
      );
    }
    final have = await digest(file);
    if (have != want) {
      throw StateError(
        'aviary_dart: ${file.path} has SHA-256 $have, but $pinsPath pins '
        '$want for $assetName. Refusing it.',
      );
    }
  }
}
