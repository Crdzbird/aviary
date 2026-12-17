# Aviary against pub.dev

pub.dev has no other embeddable ledger engine for Dart: nothing that combines
signed transactions, a mempool, BFT finality, state commitments and proofs.
What it has are the pieces a Dart team would build one from. This package
measures Aviary against those pieces, and against a ledger assembled from
them, on the same machine and in the same process.

## What was compared

| Package | Version | Role here | Implementation |
|---|---|---|---|
| `crypto` | 3.0.8 | SHA-256 | pure Dart |
| `hashlib` | 4.2.3 | SHA-256, BLAKE2b-256 | pure Dart |
| `blake3_ffi` | 1.2.5 | BLAKE3 | native, FFI |
| `ed25519_edwards` | 0.3.2 | Ed25519 | pure Dart |
| `pinenacl` | 0.6.0 | Ed25519 (TweetNaCl) | pure Dart |
| `cryptography` | 2.9.0 | Ed25519 (`DartEd25519`) | pure Dart |
| `pqcrypto` | 0.5.0 | ML-DSA-65 | pure Dart |
| `dart_merkle_lib` | 1.0.1 | Merkle roots | pure Dart |

`HandLedger` (`lib/hand_ledger.dart`) is the ledger those packages make:
Ed25519 signatures from `ed25519_edwards`, nonce and balance checks in maps,
BLAKE2b transaction ids, and `dart_merkle_lib` roots over the transactions
and the state. It has no consensus, no second validation pass and no
certificate, so it does less work per block than Aviary.

Left out on purpose:

- `lunaris_engine` lists PBFT, proof of stake, Ed25519 and BLS, but its
  signatures hash with a placeholder (`data[i % len] ^ i`) and its PBFT only
  counts quorums. Timing it would compare against cryptography that does not
  exist.
- `bls_dart` verifies BLS signatures but cannot create them and needs a
  flutter_rust_bridge runtime.
- `blockchain_utils`, `coinlib`, `flutterchain`, `activeledger` and the chain
  SDKs are clients for existing networks, not ledgers.
- `origami_blockchain` (2021) and `merkletree` (2019) are unmaintained.

## Results

Apple M3 Max, Dart 3.14.2, Aviary 2.0.0 on CipherBird 2.0.3, measured on
2026-12-17. Each figure is the best of four runs of five interleaved rounds per
contender, so a burst of load elsewhere costs a round, not the result. Time per
operation; lower is better. AOT is what a Flutter release build runs.

### Hashing

| Work | Library | `dart run` (JIT) | `dart build cli` (AOT) |
|---|---|---|---|
| Hash 32 B | aviary_dart, BLAKE3 (FFI) | 0.32 us | 0.32 us |
| Hash 32 B | blake3_ffi, BLAKE3 (FFI) | 0.23 us | 0.21 us |
| Hash 32 B | hashlib, BLAKE2b-256 | 0.39 us | 0.37 us |
| Hash 32 B | hashlib, SHA-256 | 0.57 us | 0.59 us |
| Hash 32 B | crypto, SHA-256 | 0.56 us | 0.42 us |
| Hash 1 KiB | aviary_dart, BLAKE3 (FFI) | 1.27 us | 1.29 us |
| Hash 1 KiB | blake3_ffi, BLAKE3 (FFI) | 1.11 us | 1.09 us |
| Hash 1 KiB | hashlib, BLAKE2b-256 | 1.49 us | 1.49 us |
| Hash 1 KiB | hashlib, SHA-256 | 7.84 us | 7.60 us |
| Hash 1 KiB | crypto, SHA-256 | 7.26 us | 5.42 us |
| Hash 64 KiB | aviary_dart, BLAKE3 (FFI) | 36.0 us | 37.3 us |
| Hash 64 KiB | blake3_ffi, BLAKE3 (FFI) | 33.7 us | 33.9 us |
| Hash 64 KiB | hashlib, BLAKE2b-256 | 87.7 us | 86.7 us |
| Hash 64 KiB | hashlib, SHA-256 | 450.5 us | 442.3 us |
| Hash 64 KiB | crypto, SHA-256 | 426.5 us | 312.2 us |

### Ed25519

| Work | Library | `dart run` (JIT) | `dart build cli` (AOT) |
|---|---|---|---|
| Ed25519 sign | ed25519_edwards | 176.0 us | 499.9 us |
| Ed25519 verify | ed25519_edwards | 342.9 us | 1.23 ms |
| Ed25519 sign | pinenacl | 1.00 ms | 791.4 us |
| Ed25519 verify | pinenacl | 1.94 ms | 1.52 ms |
| Ed25519 sign | cryptography (pure Dart) | 1.74 ms | 1.51 ms |
| Ed25519 verify | cryptography (pure Dart) | 1.75 ms | 1.56 ms |
| Ed25519 transfer: sign, verify, admit | aviary_dart (engine) | 47.3 us | 44.7 us |

### Post quantum signatures

| Work | Library | `dart run` (JIT) | `dart build cli` (AOT) |
|---|---|---|---|
| ML-DSA-65 sign | pqcrypto (pure Dart) | 3.76 ms | 3.62 ms |
| ML-DSA-65 verify | pqcrypto (pure Dart) | 885.4 us | 901.4 us |
| Hybrid transfer: sign and verify both | ed25519_edwards + pqcrypto | 4.80 ms | 5.82 ms |
| Hybrid transfer: sign, verify both, admit | aviary_dart (engine) | 192.8 us | 195.9 us |

### A block of 1,000 transfers

| Work | Library | `dart run` (JIT) | `dart build cli` (AOT) |
|---|---|---|---|
| Sign, verify and admit 1,000 transfers | hand built: ed25519_edwards + hashlib + dart_merkle_lib | 515.6 us | 1.69 ms |
| Produce the block of 1,000 | hand built: ed25519_edwards + hashlib + dart_merkle_lib | 3.18 us | 3.05 us |
| Admit and finalize, end to end | hand built: ed25519_edwards + hashlib + dart_merkle_lib | 518.8 us | 1.70 ms |
| Sign, verify and admit 1,000 transfers | aviary_dart (engine, with BFT certificate) | 46.6 us | 45.2 us |
| Produce the block of 1,000 | aviary_dart (engine, with BFT certificate) | 5.59 us | 5.70 us |
| Admit and finalize, end to end | aviary_dart (engine, with BFT certificate) | 52.6 us | 51.1 us |
| Follower: verify and apply received blocks | hand built: ed25519_edwards + hashlib + dart_merkle_lib | 348.9 us | 1.26 ms |
| Follower: verify and apply received blocks | aviary_dart (engine, with BFT certificate) | 37.0 us | 36.5 us |

## Reading the results

- **Ledger work.** Under AOT, admitting and finalizing a transfer costs 51 us
  in Aviary and 1.70 ms in the hand built ledger, 33 times less, while Aviary
  also certifies the block with BLS. A follower that verifies the blocks it
  receives is 35 times faster. The hand built ledger wins at producing a
  block, 3 us a transfer against 6, because it makes no certificate.
- **Signatures.** Aviary signs, verifies and admits an Ed25519 transfer in 45
  to 47 us. The fastest pure Dart package takes 176 us only to sign under JIT,
  and 500 us under AOT.
- **Post quantum.** A hybrid Ed25519 + ML-DSA-65 transfer is 25 to 30 times
  cheaper in Aviary than signing and verifying the same pair with
  `ed25519_edwards` and `pqcrypto`.
- **Hashing.** `blake3_ffi` is the fastest here: it takes 0.21 us for 32 bytes
  against 0.32, because Aviary copies inputs through memory it wipes after the
  call, and it stays about a tenth ahead on larger ones. For 32 bytes the pure
  Dart hashes are close to both. At 64 KiB the two BLAKE3 packages are 2.3
  times or more ahead of pure Dart BLAKE2b and 8 to 13 times ahead of SHA-256.
- **Merkle trees.** `dart_merkle_lib` duplicates the last node of an odd
  level, the construction behind CVE-2012-2459 that lets two different
  transaction lists share a root. Aviary carries a lone node up instead.

Against earlier Aviary releases, see [releases](../releases/README.md).

## Run it

```bash
dart pub get
dart run bin/compare.dart
```

For the AOT column:

```bash
dart build cli -t bin/compare.dart -o build/aot
./build/aot/bundle/bin/compare
```

Run from this directory so `aviary_dart` finds its engine through the
package config, or point `AVIARY_DYLIB` at a `libaviary_c` build. A run
takes about a minute per mode.
