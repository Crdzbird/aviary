import 'dart:io';

/// Builds the engine from the C++ sources of the repository checkout that
/// holds this package (a git or path dependency), with CMake and the pinned
/// CipherBird release archive, as scripts/desktop/build_engine.sh does.
final class EngineSourceBuild {
  /// A build of the sources at [repoRoot] in [buildDir].
  const factory EngineSourceBuild(Uri repoRoot, Uri buildDir) =
      EngineSourceBuild._;

  const EngineSourceBuild._(this.repoRoot, this.buildDir);

  final Uri repoRoot;
  final Uri buildDir;

  /// The repository root above [packageRoot] when its engine sources are
  /// present, or null (a package from pub.dev has none).
  static Uri? sourcesAbove(Uri packageRoot) {
    final root = packageRoot.resolve('../../../');
    const markers = [
      'CMakeLists.txt',
      'bridge/aviary_c.cpp',
      'cmake/cipherbird_pin.cmake',
    ];
    final present = markers.every(
      (m) => File.fromUri(root.resolve(m)).existsSync(),
    );
    return present ? root : null;
  }

  /// The files whose change must rebuild the engine.
  List<Uri> inputs() {
    final files = <Uri>[
      for (final f in [
        'CMakeLists.txt',
        'VERSION',
        'bridge/aviary_c.cpp',
        'bridge/aviary_c.h',
      ])
        repoRoot.resolve(f),
    ];
    for (final dir in ['src/', 'include/', 'cmake/']) {
      final d = Directory.fromUri(repoRoot.resolve(dir));
      files.addAll(
        d.listSync(recursive: true).whereType<File>().map((f) => f.uri),
      );
    }
    return files;
  }

  /// Configures and builds the aviary_c target; returns the built library.
  Future<File> build(String fileName, Uri cipherbirdCache) async {
    final dir = Directory.fromUri(buildDir)..createSync(recursive: true);
    await _run('cmake', [
      '-S',
      Directory.fromUri(repoRoot).path,
      '-B',
      dir.path,
      '-G',
      'Ninja',
      '-DCMAKE_BUILD_TYPE=Release',
      '-DAVIARY_CIPHERBIRD_RELEASE=ON',
      '-DAVIARY_BUILD_TESTS=OFF',
      '-DAVIARY_CIPHERBIRD_CACHE=${Directory.fromUri(cipherbirdCache).path}',
      if (Platform.isLinux)
        '-DCMAKE_SHARED_LINKER_FLAGS=-static-libstdc++ -static-libgcc -Wl,-z,defs',
      if (Platform.isWindows) ...[
        '-DCMAKE_C_COMPILER=gcc',
        '-DCMAKE_CXX_COMPILER=g++',
      ],
    ]);
    await _run('cmake', ['--build', dir.path, '--target', 'aviary_c']);
    return File.fromUri(dir.uri.resolve(fileName));
  }

  static Future<void> _run(String exe, List<String> args) async {
    final ProcessResult r;
    try {
      r = await Process.run(exe, args);
    } on ProcessException {
      throw StateError(
        'aviary_dart: building the engine from source needs $exe, Ninja and '
        'a C++20 compiler on PATH (on Windows the MSYS2 UCRT64 toolchain); '
        'see the aviary_dart README.',
      );
    }
    if (r.exitCode != 0) {
      throw StateError(
        'aviary_dart: $exe ${args.join(' ')} failed (${r.exitCode}):\n'
        '${r.stdout}\n${r.stderr}',
      );
    }
  }
}
