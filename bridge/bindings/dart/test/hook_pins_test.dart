@TestOn('vm')
library;

import 'dart:io';

import 'package:code_assets/code_assets.dart';
import 'package:test/test.dart';

import '../hook/src/engine_pins.dart';
import '../hook/src/engine_target.dart';

const _hash =
    '0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef';

void main() {
  test('desktop targets name their library and release asset', () {
    final x64 = EngineTarget.of(OS.linux, Architecture.x64)!;
    final arm = EngineTarget.of(OS.linux, Architecture.arm64)!;
    final win = EngineTarget.of(OS.windows, Architecture.x64)!;
    expect(
      [x64.slot, x64.fileName, x64.assetName],
      [
        'linux-x64',
        'libaviary_c.so',
        'libaviary_c-linux-x64.so',
      ],
    );
    expect(arm.assetName, 'libaviary_c-linux-arm64.so');
    expect(
      [win.fileName, win.assetName],
      [
        'aviary_c.dll',
        'aviary_c-windows-x64.dll',
      ],
    );
    expect(EngineTarget.of(OS.windows, Architecture.arm64), isNull);
    expect(EngineTarget.of(OS.macOS, Architecture.arm64), isNull);
  });

  test('pins are read in sha256sum format with the release tag', () async {
    final dir = await Directory.systemTemp.createTemp('aviary_pins');
    addTearDown(() => dir.delete(recursive: true));
    File('${dir.path}/pubspec.yaml').writeAsStringSync(
      'name: aviary_dart\nversion: 9.8.7\n',
    );
    Directory('${dir.path}/native').createSync();
    File('${dir.path}/${EnginePins.pinsPath}').writeAsStringSync(
      '$_hash  aviary_c-windows-x64.dll\n$_hash *libaviary_c-linux-x64.so\n'
      'not a pin\n',
    );
    final pins = EnginePins.load(dir.uri);
    expect(pins.version, '9.8.7');
    expect(pins.releaseTag, 'aviary_dart-v9.8.7');
    expect(pins.of('aviary_c-windows-x64.dll'), _hash);
    expect(pins.of('libaviary_c-linux-x64.so'), _hash);
    expect(pins.of('libaviary_c-linux-arm64.so'), isNull);

    final wrong = File('${dir.path}/engine')..writeAsStringSync('x');
    expect(
      () => pins.check(wrong, 'aviary_c-windows-x64.dll'),
      throwsA(isA<StateError>()),
    );
    expect(
      () => pins.check(wrong, 'libaviary_c-linux-arm64.so'),
      throwsA(isA<StateError>()),
    );
  });

  test('the package pins only well formed hashes for its own assets', () {
    final pins = EnginePins.load(Directory.current.uri);
    for (final name in [
      'libaviary_c-linux-x64.so',
      'libaviary_c-linux-arm64.so',
      'aviary_c-windows-x64.dll',
    ]) {
      final hash = pins.of(name);
      if (hash != null) expect(hash, matches(RegExp(r'^[0-9a-f]{64}$')));
    }
  });
}
