#!/usr/bin/env bash
# Takes the files `dart pub publish` would upload for aviary_dart, depends on
# them from an empty project, and runs a program both with `dart run` and as a
# built executable bundle.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
unset AVIARY_DYLIB
native() { if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }
(cd "$ROOT/bridge/bindings/dart" && dart pub publish --skip-validation --to-archive "$(native "$WORK/aviary_dart.tar.gz")" > /dev/null)
mkdir -p "$WORK/aviary_dart" "$WORK/app/bin"
tar -xzf "$WORK/aviary_dart.tar.gz" -C "$WORK/aviary_dart"
cd "$WORK/app"
cat > pubspec.yaml <<'YAML'
name: app
environment:
  sdk: ^3.10.0
dependencies:
  aviary_dart:
    path: ../aviary_dart
YAML
cat > bin/app.dart <<'DART'
import 'dart:convert';
import 'dart:typed_data';

import 'package:aviary_dart/aviary.dart';

void main() {
  final aviary = Aviary.instance;
  final digest = aviary.hash(utf8.encode('abc'));
  final node = aviary.createNode(1);
  final alice = node.newAccount();
  node.credit(alice.address, 100);
  node.submitTransfer(alice.secret, Uint8List(32), 40, 0);
  final hex = [for (final b in digest) b.toRadixString(16).padLeft(2, '0')];
  print('${hex.join()} ${node.produceBlock(1)} ${node.balance(alice.address)}');
  node.dispose();
}
DART
WANT="6437b3ac38465133ffb63b75273a8db548c558465d79db03fd359c6cd5bd9d85 1 60"
expect() { [[ "$1" == "$WANT" ]] || { echo "ERROR: $2 printed '$1'" >&2; exit 1; }; echo "ok: $2"; }
dart pub get > /dev/null
expect "$(dart run bin/app.dart | tail -1 | tr -d '\r')" "dart run"
dart build cli --target bin/app.dart --output "$(native "$WORK/out")" > /dev/null
EXE="$(find "$WORK/out" -type f \( -name app -o -name app.exe \) | head -1)"
expect "$("$EXE" | tail -1 | tr -d '\r')" "dart build cli"
echo "aviary_dart archive: $(wc -c < "$WORK/aviary_dart.tar.gz" | tr -d ' ') bytes"
