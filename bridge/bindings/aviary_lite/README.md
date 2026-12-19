# aviary_lite

Aviary is a blockchain that runs inside your own app. It keeps a signed history
that nobody can quietly change, and lets anyone check a single fact from it
without having to trust you. There is no public network to join and no server to
rent.

This is the package for Flutter: Android, iOS, macOS, Linux and Windows. The engine
is included, so there is nothing else to install. It is the same as
[`aviary`](https://pub.dev/packages/aviary) under another name; use one of the two.

## What you can do with it

- **Store records you can prove.** Each record has an owner, a version and up to
  64 KiB of any content. Made for audit logs, equipment registries, document
  timestamps and shared app data.
- **Move money between accounts.** A transfer is final as soon as its block is
  written, and is never undone.
- **Prove one fact.** Show a balance or a record to someone who knows only the
  chain's 32 byte fingerprint. They do not have to trust you.
- **Run several validators.** They vote on every block, over any connection your
  app chooses, with encrypted links included.
- **Follow a chain from a phone.** A light client checks the signatures without
  storing the chain.
- **Keep keys safe.** A key store signs inside the engine. Keys can also be split
  between people, or combine classic and post quantum signatures.
- **Connect chains.** Parent chains with subchains, and addresses and signed
  transactions for Ethereum, Bitcoin and Solana.
- **Stay private.** Encrypted pending transactions, and membership proofs that do
  not say who the member is.

The [guide](https://github.com/Crdzbird/aviary/blob/main/docs/GUIDE.md) explains
each one with examples. The Go, Node.js, Java and Swift packages run the same
engine and compute exactly the same result.

## Install

```yaml
dependencies:
  aviary_lite: ^2.0.0
```

Android, iOS, macOS, Linux and Windows are supported. The native library is
bundled per platform and loaded automatically (on Linux and Windows through
`aviary_dart`'s build hook, so an app needs no setup); call `Aviary.ensureInitialized()`
once at start to warm it off the UI isolate.

## Use

```dart
import 'package:aviary_lite/aviary_lite.dart';
import 'package:flutter/material.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  await AviaryLite.ensureInitialized();
  runApp(const MyApp());
}
```

Then anywhere in the app:

```dart
final node = AviaryLite.instance.createNode(7);
final alice = node.fundAccount(1000);
final bob = node.fundAccount(0);
node.sendTo(alice, bob, 250);
node.commit();
final ok = node.verifyAccountProof(node.proveAccount(bob.address));
```

`AviaryLite` is a thin front for `Aviary`; the whole `aviary_dart`
API is re-exported, including its shortcut extensions (`fundAccount`,
`sendTo`, `commit`, `hex`, `assembleSingleValidator`, `signWithShares`,
`produceRound`). See that package for the full surface.

## Example

The example app has four tabs: a ledger round trip with a balance proof, a
live event stream with metrics, an equipment record that is registered,
serviced, handed over and proven, and four validators reaching consensus
over a `PeerMesh`. Run it with `flutter run` from `example/`.
