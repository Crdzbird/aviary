# aviary

Aviary is a blockchain that runs inside your own app. It keeps a signed history
that nobody can quietly change, and lets anyone check a single fact from it
without having to trust you. There is no public network to join and no server to
rent.

This is the package for Flutter: Android, iOS, macOS, Linux and Windows. The engine
is included, so there is nothing else to install.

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
  aviary: ^2.0.0
```

Android, iOS, macOS, Linux desktop (x64 and arm64) and Windows desktop
(x64) are supported. The native library is bundled per platform and loaded
automatically; call `Aviary.ensureInitialized()` once at start to warm it
off the UI isolate.

## Use

```dart
import 'package:aviary/aviary.dart';
import 'package:flutter/material.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  await AviaryShared.ensureInitialized();
  runApp(const MyApp());
}
```

Then anywhere in the app:

```dart
final node = AviaryShared.instance.createNode(7);
final alice = node.fundAccount(1000);
final bob = node.fundAccount(0);
node.sendTo(alice, bob, 250);
node.commit();
final ok = node.verifyAccountProof(node.proveAccount(bob.address));
```

`AviaryShared` is a thin front for `Aviary`; the whole `aviary_dart`
API is re-exported, including its shortcut extensions (`fundAccount`,
`sendTo`, `commit`, `hex`, `assembleSingleValidator`, `signWithShares`,
`produceRound`). See that package for the full surface.

## Example

The example app has four tabs: a ledger round trip with a balance proof, a
live event stream with metrics, an equipment record that is registered,
serviced, handed over and proven, and four validators reaching consensus
over a `PeerMesh`. Run it with `flutter run` from `example/`.

## The engine

The plugin carries one library per platform, `AviaryC.framework` on iOS and
macOS and `libaviary_c.so` on Android. The CipherBird crypto engine is linked
into it and stays private: only the `aviary_*` functions are exported. An app
that also uses the `cipherbird` package, or any other crypto library, runs it
next to Aviary without conflict. Until 1.1.1 this package depended on
`cipherbird` and re-exported it; add `cipherbird` to your own pubspec if you
call it directly.

## Desktop: Linux and Windows

An app gets the engine on the desktop through `aviary_dart`'s build hook,
not through this plugin's native build: the plugin's `linux/` and
`windows/` CMake files bundle nothing. When Flutter builds the app, the
hook puts the engine for the target into the bundle as a native code asset
and the Dart loader opens it from there, with nothing to run by hand:

```bash
flutter build linux     # bundle/lib/libaviary_c.so
flutter build windows   # aviary_c.dll next to the executable
```

The engine is built and attested by CI and ships inside `aviary_dart`, so a
build downloads nothing. Each
engine is self contained: CipherBird and its dependencies are linked in
with their symbols kept private, so it needs only the system C library,
exports no `cipherbird_*` symbol, and loads next to the `cipherbird`
package's own library without clashing (at the cost of a second copy of
the CipherBird code). `aviary_crypto_backend_version` names the CipherBird
release it was built from. The design, the `hooks.user_defines` switches
and the end user and build machine requirements are in the `aviary_dart`
README, "Linux and Windows engines". In short: users need glibc 2.35 or
newer on Linux, or Windows 10 or 11 on x64, and nothing else; a build
machine needs only Flutter, or for a source build CMake, Ninja and a
C++20 compiler (MinGW-w64 from MSYS2 UCRT64 on Windows).
