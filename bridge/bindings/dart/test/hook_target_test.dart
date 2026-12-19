@TestOn('vm')
library;

import 'dart:io';

import 'package:aviary_dart/src/hook/engine_target.dart';
import 'package:code_assets/code_assets.dart';
import 'package:test/test.dart';

void main() {
  test('every desktop target names a library this package ships', () {
    final targets = [
      EngineTarget.of(OS.linux, Architecture.x64)!,
      EngineTarget.of(OS.linux, Architecture.arm64)!,
      EngineTarget.of(OS.windows, Architecture.x64)!,
    ];
    expect(
      [for (final target in targets) '${target.slot}/${target.fileName}'],
      [
        'linux-x64/libaviary_c.so',
        'linux-arm64/libaviary_c.so',
        'windows-x64/aviary_c.dll',
      ],
    );
    for (final target in targets) {
      final file = File('native/${target.slot}/${target.fileName}');
      expect(file.existsSync(), isTrue, reason: file.path);
    }
  });

  test('a platform with no engine has no target', () {
    expect(EngineTarget.of(OS.windows, Architecture.arm64), isNull);
    expect(EngineTarget.of(OS.macOS, Architecture.arm64), isNull);
  });
}
