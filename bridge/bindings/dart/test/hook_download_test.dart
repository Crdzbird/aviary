@TestOn('vm')
library;

import 'dart:io';

import 'package:crypto/crypto.dart';
import 'package:test/test.dart';

import '../hook/src/engine_download.dart';
import '../hook/src/engine_pins.dart';

const _asset = 'libaviary_c-linux-x64.so';
const _file = 'libaviary_c.so';
final _engine = List<int>.generate(4096, (i) => i * 7 % 251);

Future<EnginePins> _pins(Directory dir, List<int> pinned) async {
  File('${dir.path}/pubspec.yaml').writeAsStringSync('version: 1.0.0\n');
  Directory('${dir.path}/native').createSync();
  File('${dir.path}/${EnginePins.pinsPath}').writeAsStringSync(
    '${sha256.convert(pinned)}  $_asset\n',
  );
  return EnginePins.load(dir.uri);
}

/// Serves [body] for the asset after a redirect, as GitHub releases do.
Future<HttpServer> _serve(List<int> body) async {
  final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
  server.listen((req) async {
    if (req.uri.path.startsWith('/releases/')) {
      req.response.redirect(Uri.parse('/objects/$_asset'));
      return;
    }
    req.response.add(body);
    await req.response.close();
  });
  return server;
}

void main() {
  late Directory dir;
  setUp(() async => dir = await Directory.systemTemp.createTemp('aviary_dl'));
  tearDown(() => dir.delete(recursive: true));

  test('a pinned engine is downloaded through a redirect and cached', () async {
    final server = await _serve(_engine);
    final base = Uri.parse('http://127.0.0.1:${server.port}/releases/');
    final cache = Uri.directory('${dir.path}/cache');
    final download = EngineDownload(cache, base, await _pins(dir, _engine));
    final file = await download.fetch(_asset, _file);
    expect(await file.readAsBytes(), _engine);
    expect(file.uri.pathSegments.last, _file);
    await server.close(force: true);
    final again = await download.fetch(_asset, _file);
    expect(again.path, file.path);
  });

  test('an engine that is not the pinned one is refused', () async {
    final server = await _serve(_engine.reversed.toList());
    addTearDown(() => server.close(force: true));
    final base = Uri.parse('http://127.0.0.1:${server.port}/releases/');
    final cache = Uri.directory('${dir.path}/cache');
    final download = EngineDownload(cache, base, await _pins(dir, _engine));
    await expectLater(
      download.fetch(_asset, _file),
      throwsA(isA<StateError>()),
    );
    final left = Directory.fromUri(cache).listSync(recursive: true);
    expect(left.whereType<File>(), isEmpty);
  });

  test('a mirror directory is checked like a download', () async {
    final mirror = Directory('${dir.path}/mirror')..createSync();
    File('${mirror.path}/$_asset').writeAsBytesSync(_engine);
    final cache = Uri.directory('${dir.path}/cache');
    final good = EngineDownload(cache, mirror.uri, await _pins(dir, _engine));
    expect(await (await good.fetch(_asset, _file)).readAsBytes(), _engine);
    final bad = EngineDownload(cache, mirror.uri, await _pins(dir, [1, 2, 3]));
    await expectLater(bad.fetch(_asset, _file), throwsA(isA<StateError>()));
  });

  test('an asset without a pin is never fetched', () async {
    final download = EngineDownload(
      Uri.directory('${dir.path}/cache'),
      Uri.parse('http://127.0.0.1:9/'),
      await _pins(dir, _engine),
    );
    await expectLater(
      download.fetch('aviary_c-windows-x64.dll', 'aviary_c.dll'),
      throwsA(isA<StateError>()),
    );
  });
}
