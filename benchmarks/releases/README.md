# Aviary 2.0.0 against 1.1.1

Both engines are the files their packages ship. `compare.py` takes the old one
from its release tag, builds one program against the C interface, and runs it
with each engine in turn.

```bash
python3 benchmarks/releases/compare.py --from aviary_dart-v1.1.1 --rounds 7
```

`tools/bench_paths.cpp` covers transfers, key stores, sealed transactions and
validator networks. `bench_scale.cpp` covers what an app feels as its chain
grows: a large state, long queues, snapshots and memory.

## The engine

Apple M3 Max, best of seven alternating rounds, measured on 2026-12-17. Time per
operation; lower is better.

| Path | Work | 1.1.1 | 2.0.0 | Old / new |
|---|---|---|---|---|
| plain | Ed25519 transfer, sign and admit | 49.5 us | 47.7 us | 1.04 |
| plain | BFT block of 1,000, validate, apply, certify | 9.60 us | 6.20 us | 1.55 |
| plain | Follower replay, all signatures and certificates | 39.1 us | 38.3 us | 1.02 |
| plain | Hybrid Ed25519 + ML-DSA-65 transfer, sign and admit | 453.5 us | 198.3 us | 2.29 |
| key store | Create the store (Argon2id key derivation) | 111.80 ms | 114.99 ms | 0.97 |
| key store | Seal an account into the store | 19.7 us | 7.90 us | 2.49 |
| raw secret | Ed25519 transfer, sign and admit | 48.6 us | 48.6 us | 1.00 |
| key store | Ed25519 transfer, unseal, sign and admit | 71.7 us | 51.4 us | 1.39 |
| key store | Unlock a saved store (Argon2id) | 59.23 ms | 52.85 ms | 1.12 |
| plain mempool | Admit a signed transaction | 36.1 us | 35.5 us | 1.02 |
| plain mempool | Admit and finalize | 45.0 us | 41.3 us | 1.09 |
| sealed mempool | Seal to the proposer (client side) | 88.3 us | 61.0 us | 1.45 |
| sealed mempool | Admit sealed, no decryption | 0.20 us | 0.20 us | 1.00 |
| sealed mempool | Proposer opens the batch | 82.2 us | 55.7 us | 1.48 |
| sealed mempool | Seal, admit, open, admit and finalize | 221.3 us | 161.8 us | 1.37 |
| plaintext links | 4 validator BFT height, full mesh | 38.00 ms | 28.18 ms | 1.35 |
| Noise links | Handshake per link, both sides | 939.2 us | 580.5 us | 1.62 |
| Noise links | 4 validator BFT height, full mesh | 38.05 ms | 28.42 ms | 1.34 |
| SecureSession links | Handshake per link, both sides | 910.7 us | 496.9 us | 1.83 |
| SecureSession links | 4 validator BFT height, full mesh | 39.82 ms | 27.62 ms | 1.44 |
| Noise | Encrypt and decrypt a 1 KiB frame | 6.30 us | 4.00 us | 1.57 |
| SecureSession | Encrypt and decrypt a 1 KiB frame | 8.90 us | 4.30 us | 2.07 |
| start | Initialize the engine | 1.67 ms | 945.0 us | 1.76 |
| hash | Hash 32 bytes | 0.15 us | 0.16 us | 0.96 |
| hash | Hash 1024 bytes | 1.04 us | 1.07 us | 0.97 |
| hash | Hash 65536 bytes | 33.2 us | 33.4 us | 0.99 |
| long queue | Next nonce while 3,840 transfers queue up | 247.8 us | 0.13 us | 1863.11 |
| long queue | Finalize a transfer out of 3,840 queued | 14.1 us | 5.47 us | 2.58 |
| large state | Block of 10 transfers over 100,000 accounts | 2.93 ms | 1.28 ms | 2.28 |
| large state | Write a snapshot | 63.71 ms | 8.99 ms | 7.09 |
| large state | Open a snapshot | 93.52 ms | 86.08 ms | 1.09 |
| memory | Peak of this program | 117.8 MB | 105.6 MB | 1.12 |

## Through the Dart binding

The suite in [pub_compare](../pub_compare/README.md), run with `aviary_dart`
1.1.1 from pub.dev and with 2.0.0, best of four alternating runs.

| Work | 1.1.1 JIT | 2.0.0 JIT | 1.1.1 AOT | 2.0.0 AOT |
|---|---|---|---|---|
| Hash 32 B | 0.33 us | 0.32 us | 0.42 us | 0.32 us |
| Hash 1 KiB | 1.92 us | 1.27 us | 4.11 us | 1.29 us |
| Hash 64 KiB | 76.1 us | 36.0 us | 219.0 us | 37.3 us |
| Ed25519 transfer: sign, verify, admit | 47.0 us | 47.3 us | 47.6 us | 44.7 us |
| Hybrid transfer: sign, verify both, admit | 435.4 us | 192.8 us | 453.7 us | 195.9 us |
| Sign, verify and admit 1,000 transfers | 47.0 us | 46.6 us | 47.9 us | 45.2 us |
| Produce the block of 1,000 | 8.77 us | 5.59 us | 8.87 us | 5.70 us |
| Admit and finalize, end to end | 56.2 us | 52.6 us | 56.7 us | 51.1 us |
| Follower: verify and apply received blocks | 38.1 us | 37.0 us | 39.1 us | 36.5 us |

## Size

The engine an app carries, in MB. In 1.1.1 the `aviary` package also needed
CipherBird's own library; 2.0.0 needs no second library anywhere.

| Package and platform | 1.1.1 | 2.0.0 |
|---|---|---|
| `aviary_lite`, Android arm64 | 7.1 | 3.5 |
| `aviary_lite`, Android x86_64 | 8.6 | 4.7 |
| `aviary`, Android arm64 | 6.8 (two libraries) | 3.5 |
| `aviary`, Android x86_64 | 8.3 (two libraries) | 4.7 |
| Both, Android 32-bit ARM | not supported | 2.6 |
| `aviary_dart` and npm, Linux x64 | 8.7 | 7.2 |
| `aviary_dart` and npm, Linux arm64 | 7.0 | 5.5 |
| `aviary_dart` and npm, macOS arm64 | 3.6 | 3.7 |
| `aviary_dart` and npm, macOS x64 | not shipped | 5.3 |
| `aviary_dart` and npm, Windows x64 | not shipped | 9.6 |
| `aviary_dart`, web | 1.1 | 1.1 |

## Reading the results

- **Faster.** Blocks (1.5 times), validator networks (1.3 to 1.4), hybrid post
  quantum transfers (2.3), encrypted links (1.6 to 2.1), and everything that
  depends on how much a node holds: blocks over a large state (2.3), long
  queues (2.6) and snapshots (7 times faster to write). Asking for the next
  nonce no longer walks the queue.
- **The same.** Signing, verifying and admitting an Ed25519 transfer, hashing
  inside the engine and Argon2id. Their cost is the cryptography itself, which
  both releases do once. Differences of a few percent are noise.
- **Dart.** Large byte lists cross into the engine faster: in a release
  build 5.9 times at 64 KiB and 3.2 times at 1 KiB.
- **Larger.** The macOS engine grew by 3 percent. `aviary` on Android is listed
  with the CipherBird library it used to need.
