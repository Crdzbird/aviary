# Aviary

Aviary is a blockchain that runs inside your own app or service. It keeps a
signed history that nobody can quietly change, and lets anyone check a single
fact from it without having to trust you.

There is no public network to join and no server to rent. You start a chain with
one line of code, on a phone, a desktop, a server or in a browser. The same C++
engine runs under Dart, Flutter, Go, Node.js, Swift, Java, Kotlin and Android, so
they all compute exactly the same result.

## What people build with it

- **Records you can prove.** Audit logs, equipment and device registries,
  document timestamps: who wrote what, in which order, and proof that it was not
  altered.
- **Private payments and settlement.** Accounts and transfers between parties who
  know each other, final as soon as the block is written.
- **Shared state between organizations.** Several parties run a validator each,
  and no single one of them can rewrite the history.
- **A bridge to public chains.** The same keys give you Ethereum, Bitcoin and
  Solana addresses, and the engine signs real transactions for them.

## Try it

```bash
dart pub add aviary_dart
```

```dart
import 'package:aviary_dart/aviary.dart';

void main() {
  final aviary = Aviary.instance;
  final node = aviary.createNode(7);

  final alice = node.fundAccount(1000);
  final bob = node.fundAccount(0);

  node.sendTo(alice, bob, 250);
  node.commit();
  print(node.balance(bob.address));

  final proof = node.proveAccount(bob.address);
  print(aviary.verifyStateProof(node.stateRoot(), proof));

  node.dispose();
}
```

It prints `250` and `true`. In those few lines you created a chain with the id 7,
moved money between two accounts, wrote the transfer into a block, and proved
Bob's balance to someone who knows nothing but the chain's 32 byte fingerprint.

## The words used here

| Word | What it means |
|---|---|
| **Chain** | A list of blocks. Each block contains the fingerprint of the one before it, so changing an old block breaks every later one. |
| **Block** | A group of changes written together. |
| **Validator** | A participant who checks blocks and votes on them. You can run a chain with a single one. |
| **Final** | Approved by more than two thirds of the voting power. A final block is never undone. |
| **State root** | A 32 byte fingerprint of everything the chain holds right now. |
| **Proof** | A small piece of data that shows one balance or record belongs to a state root. |
| **Light client** | An app that follows a chain and checks it without storing it. |

## Choose your language

| You are writing | Install | Guide |
|---|---|---|
| Flutter app | `flutter pub add aviary` | [aviary](bridge/bindings/aviary/README.md) |
| Dart program or server | `dart pub add aviary_dart` | [aviary_dart](bridge/bindings/dart/README.md) |
| Go | `go get github.com/Crdzbird/aviary/bridge/bindings/go/v2` | [Go](bridge/bindings/go/README.md) |
| Node.js | `npm install aviary-ledger` | [Node.js](bridge/bindings/aviary-node/README.md) |
| Swift for iOS and macOS | `.package(url: "https://github.com/Crdzbird/aviary", from: "2.0.0")` | [Swift](bridge/bindings/swift/README.md) |
| Java or Kotlin, JDK 22 or newer | build the jar with `scripts/jvm/build_jar.sh` | [JVM](bridge/bindings/jvm/README.md) |
| Android without Flutter | build the AAR with Gradle | [Android](bridge/bindings/aviary-android/README.md) |

Every package carries the engine for its platforms, so there is nothing else to
install. `aviary_lite` is the same Flutter package under another name; an app
needs only one of the two.

## Common tasks

These examples are in Dart and use the `aviary`, `node`, `alice` and `bob` of the
first one. The other languages have the same functions, named in their own style:
`createNode` is `NewNode` in Go, `newNode` in Node.js and `makeNode` in Swift.

### Store your own data

A chain does not have to be about money. A record has a key, an owner, a version
and any content up to 64 KiB. Only its owner can change it.

```dart
final chain = aviary.assembleRecordChain(
  chainId: 31,
  validator: aviary.newValidator(),
);
final owner = aviary.createNode(1).newAccount();
final pump = aviary.hash('asset:PUMP-0042'.utf8Bytes);

chain.write(owner.secret, pump, RecordOp.put, '{"status":"in service"}'.utf8Bytes);
chain.produceBlock(1);

final record = chain.record(pump)!;
print('version ${record.version}, ${record.value.length} bytes');
print(aviary.verifyStateProof(chain.stateRoot(), chain.proveRecord(pump)));
```

### Save a chain and open it again

The chain lives in memory until you save it.

```dart
var node = await aviary.restoreNodeFrom('chain.bin');
if (node == null) {
  node = aviary.createNode(7);
  node.fundAccount(1000);
}
node.commit();
await node.saveTo('chain.bin');
```

`fundAccount` with an amount works only before the first block. After that, money
moves with transfers.

### Keep private keys safe

A key store encrypts your keys with a passphrase and signs inside the engine, so
the private key never reaches your code.

```dart
final store = aviary.createKeyStore('a long passphrase');
final from = store.addAccount(alice.publicKey, alice.secret);
node.sendFromStore(store, from, bob.address, 250);
store.lock();
```

### React to what happens

```dart
node.eventStream.listen((event) {
  if (event is BlockFinalized) {
    print('block ${event.height} with ${event.txCount} transfers');
  }
});
```

### Run several validators

Four validators agree on each block, and the chain keeps working if one of them
is offline. `PeerMesh` runs them all in one process, which is the easiest way to
learn and to test. In a real network each validator is a `NetNode` and your app
carries the messages between them.

```dart
final keys = [for (var i = 0; i < 4; i++) aviary.newValidator()];
final genesis = aviary.buildGenesis(
  chainId: 42,
  accounts: [(address: alice.address, balance: 1000)],
  validators: [for (final key in keys) key.entry(1)],
);
final mesh = PeerMesh([
  for (var i = 0; i < 4; i++)
    aviary.newNetNode(genesis: genesis, me: i, blsKey: keys[i]),
])..linkAll();

mesh.start();
mesh.settle();
print(mesh.nodes.first.height);
mesh.free();
```

Validators take turns to propose, one block each. Give a pending transaction to
all of them, so that the next one in turn can include it.

## What else is in the box

| You need | Aviary has | Read more |
|---|---|---|
| To follow a chain from a phone | Light clients that check the validators' signatures | [Light clients](docs/GUIDE.md#validators-that-change-and-light-clients) |
| Many chains that trust each other | Subchains that record their state in a parent chain | [Subchains](docs/GUIDE.md#subchains-and-chain-trees) |
| Other rules for writing blocks | Proof of stake, proof of work, or an engine you write yourself | [Composable chains](docs/GUIDE.md#composable-chains) |
| Protection against quantum computers | Accounts that sign with Ed25519 and ML-DSA-65 together | [Ledger](docs/GUIDE.md#ledger-and-finality) |
| A key no single person controls | Accounts that need, for example, 2 of 3 people to sign | [Custody](docs/GUIDE.md#custody) |
| Members who stay anonymous | Credentials that prove membership without saying whose | [Privacy](docs/GUIDE.md#privacy) |
| Encrypted links between nodes | Post quantum sessions, and Noise for other software | [Networking](docs/GUIDE.md#networking) |
| Monitoring | Typed events and Prometheus metrics | [Events and metrics](docs/GUIDE.md#events-and-metrics) |
| Ethereum, Bitcoin, Solana | Addresses, signed transactions and JSON-RPC clients | [Other chains](docs/GUIDE.md#other-chains) |

## Example apps

| Example | What it shows | Run it |
|---|---|---|
| [Registry](examples/registry) | Equipment records with owners and versions, checked by an auditor | `cd examples/registry && dart run bin/registry.dart` |
| [Dashboard](examples/aviary_demo) | Every feature on one Flutter screen | `cd examples/aviary_demo && flutter run -d macos` |
| [Atlas](examples/atlas) | Settlement between institutions, with a validator council | `cd examples/atlas && ./run.sh` |
| [Sentinel](examples/sentinel) | Proof that a device's photos and sensor data existed and were not altered | `cd examples/sentinel && ./run.sh` |
| [Interop](examples/interop) | A Go server and a Flutter app checking each other's chain | `cd examples/interop && ./run.sh` |

Atlas, Sentinel and Interop pair a Go server with a Flutter app; `run.sh` starts
both. To run an example, build the engine once first, as shown in
[Build from source](#build-from-source).

## How fast it is

On an Apple M3 Max, with one processor core and no network:

| Work | Time |
|---|---|
| Sign, check and accept a transfer | 48 us |
| Write a block of 1,000 transfers | 6.2 ms |
| Four validators agree on a block | 28 ms |
| Encrypt and decrypt a 1 KiB message | 4 us |

The engine adds 3.5 MB to an Android app on arm64 and 2.9 MB to an iOS app. See
[how 2.0.0 compares with 1.1.1](benchmarks/releases/README.md),
[how it compares with other Dart packages](benchmarks/pub_compare/README.md) and
[the numbers on a phone](docs/PERFORMANCE.md).

## Before you use it in production

- Aviary has had no external security audit. Get one before a deployment that
  holds real value. The [threat model](docs/THREAT_MODEL.md) lists what the
  engine defends against and what it does not.
- A chain is kept in memory. Save it with a snapshot, and drop old blocks with
  `prune` if the process runs for a long time.
- Linux needs glibc 2.35 or newer (Ubuntu 22.04, Debian 12). Windows needs
  version 10 or 11 on x64.
- **Coming from 1.x?** Validators of 1.x and 2.0 cannot share a network: stop it,
  upgrade every validator, then start it again. Saved chains open as before. The
  [changelog](bridge/bindings/dart/CHANGELOG.md) has the details.

## Build from source

You need CMake 3.20 or newer and a C++20 compiler. CMake downloads the pinned
release of [CipherBird](https://github.com/Crdzbird/CipherBird), which provides
all the cryptography, and checks its SHA-256.

```bash
cmake -S . -B build && cmake --build build
```

```bash
ctest --test-dir build --output-on-failure
```

`bash scripts/build_and_test.sh` also tests the language bindings.
[docs/MOBILE.md](docs/MOBILE.md) explains how the engine is built for each
platform and how a release is published.

## Documentation

| Read this | To learn |
|---|---|
| [Guide](docs/GUIDE.md) | Every feature, with examples |
| [Architecture](docs/ARCHITECTURE.md) | How the engine works and why |
| [Threat model](docs/THREAT_MODEL.md) | What it protects against |
| [Codec](docs/CODEC_SPEC.md) | The exact bytes of every object |
| [Subchains](docs/design/SUBCHAINS.md) and [credentials](docs/design/CREDENTIAL_GATE.md) | The two largest designs |
| [Performance](docs/PERFORMANCE.md) | Measurements and method |
| [Go service](docs/CONSUMER_API_README.md) | A server built on the Go package |
| [Improvements](docs/IMPROVEMENTS.md) | What shipped and what is planned |

The C++ engine is in `src` and `include/aviary`, the C interface in `bridge`, one
directory per language in `bridge/bindings`, and the test vectors every language
replays in `vectors`.

## License

MIT, like CipherBird.
