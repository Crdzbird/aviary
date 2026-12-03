import 'package:code_assets/code_assets.dart';

/// A desktop target with a CI-built engine: Linux x64, Linux arm64 or
/// Windows x64.
final class EngineTarget {
  /// The target for [os] and [arch], or null when no engine is built for it.
  static EngineTarget? of(OS os, Architecture arch) {
    if (os == OS.linux &&
        (arch == Architecture.x64 || arch == Architecture.arm64)) {
      return EngineTarget._('linux-${arch.name}', 'libaviary_c.so');
    }
    if (os == OS.windows && arch == Architecture.x64) {
      return const EngineTarget._('windows-x64', 'aviary_c.dll');
    }
    return null;
  }

  const EngineTarget._(this.slot, this.fileName);

  /// The directory under native/ that may hold a staged engine.
  final String slot;

  /// The library file the loader opens: libaviary_c.so or aviary_c.dll.
  final String fileName;

  /// The release asset name: libaviary_c-linux-x64.so,
  /// libaviary_c-linux-arm64.so or aviary_c-windows-x64.dll.
  String get assetName {
    final dot = fileName.lastIndexOf('.');
    return '${fileName.substring(0, dot)}-$slot${fileName.substring(dot)}';
  }
}
