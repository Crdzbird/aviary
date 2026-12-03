import 'dart:io';

import 'engine_pins.dart';

/// Fetches a pinned engine release asset into a cache directory and accepts
/// it only with its pinned SHA-256. A cached copy with the right hash is
/// reused without the network; anything else is deleted and the build fails.
final class EngineDownload {
  /// Downloads into [cacheDir] from [base], a URL or a local directory that
  /// holds the assets under their asset names.
  const factory EngineDownload(Uri cacheDir, Uri base, EnginePins pins) =
      EngineDownload._;

  const EngineDownload._(this.cacheDir, this.base, this.pins);

  final Uri cacheDir;
  final Uri base;
  final EnginePins pins;

  /// The release download location of this package version's assets.
  static Uri releaseBase(EnginePins pins) => Uri.parse(
    'https://github.com/Crdzbird/aviary/releases/download/${pins.releaseTag}/',
  );

  /// The verified local copy of [assetName], stored as [fileName] (the name
  /// the library keeps in the app bundle).
  Future<File> fetch(String assetName, String fileName) async {
    final want = pins.of(assetName);
    if (want == null) {
      throw StateError(
        'aviary_dart ${pins.version} pins no prebuilt engine named '
        '$assetName. Depend on aviary_dart from a git checkout or a path '
        'to build the engine from source instead.',
      );
    }
    final dir = Directory.fromUri(cacheDir.resolve('$want/'));
    final file = File.fromUri(dir.uri.resolve(fileName));
    if (file.existsSync() && await EnginePins.digest(file) == want) return file;
    await dir.create(recursive: true);
    final part = File('${file.path}.part');
    try {
      await _copy(base.resolve(assetName), part);
      await pins.check(part, assetName);
      return await part.rename(file.path);
    } finally {
      if (part.existsSync()) await part.delete();
    }
  }

  Future<void> _copy(Uri source, File target) async {
    if (source.scheme == 'file') {
      await File.fromUri(source).copy(target.path);
      return;
    }
    final client = HttpClient()
      ..findProxy = HttpClient.findProxyFromEnvironment
      ..connectionTimeout = const Duration(seconds: 30);
    try {
      final response = await (await client.getUrl(source)).close();
      if (response.statusCode != HttpStatus.ok) {
        await response.drain<void>();
        throw HttpException('HTTP ${response.statusCode}', uri: source);
      }
      await response.pipe(target.openWrite());
    } finally {
      client.close(force: true);
    }
  }
}
