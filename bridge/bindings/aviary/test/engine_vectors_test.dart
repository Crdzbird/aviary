import 'dart:typed_data';

import 'package:aviary/aviary.dart' hide CipherBirdBytes, CipherBirdText;
import 'package:flutter_test/flutter_test.dart';

/// The golden values of vectors/hash_blake3.txt and vectors/block_vectors.txt
/// at the repository root, which every binding must reproduce.
const _hashEmpty =
    'af1349b9f5f9a1a6a0404dea36dcc9499bcb25c9adc112b7cc9a93cae41f3262';
const _hashAviary =
    '6345ac5b1229b0a0eba19d679ca4359442f623f4f6a1cf823d5b9c280f289b2b';
const _txid =
    'be99a206b50a87b74e8359ab3a2895ed2f082169089b7ff9ec416d9df18d36dd';
const _headerHash =
    '0ad7e2e233a9ebf827717d33b72a685eb993d8bac70b3cee517ba8023dd79793';

Uint8List _fill(int byte, int n) => Uint8List(n)..fillRange(0, n, byte);

void main() {
  test('the engine loads and names its CipherBird revision', () {
    final engine = AviaryShared.instance;
    expect(Aviary.loadedFrom, isNotNull);
    expect(engine.version(), matches(RegExp(r'^\d+\.\d+\.\d+')));
    expect(engine.cryptoBackend(), contains('(CipherBird '));
  });

  test('BLAKE3 replays the golden vectors', () {
    final engine = AviaryShared.instance;
    expect(engine.hash(Uint8List(0)).hex, _hashEmpty);
    expect(engine.hash('617669617279'.hexBytes).hex, _hashAviary);
  });

  test('txid and header hash replay the golden vectors', () {
    final engine = AviaryShared.instance;
    final txid = engine.txid(
      1,
      7,
      'hello'.utf8Bytes,
      _fill(0x11, 32),
      _fill(0x22, 64),
    );
    expect(txid.hex, _txid);
    final header = engine.headerHash(
      1,
      7,
      42,
      Uint8List(32),
      1000,
      _fill(0xAA, 32),
      _fill(0xBB, 32),
      Uint8List(0),
    );
    expect(header.hex, _headerHash);
  });
}
