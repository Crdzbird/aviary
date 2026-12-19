# Guide

Every feature of Aviary, with examples in Dart. The other languages have the same
functions, named in their own style; each package page lists its names. If you are
new here, start with the [README](../README.md): it explains the words used below.

1. [Ledger and finality](#ledger-and-finality)
2. [Application records](#application-records)
3. [Composable chains](#composable-chains)
4. [Subchains and chain trees](#subchains-and-chain-trees)
5. [Validators that change, and light clients](#validators-that-change-and-light-clients)
6. [Networking](#networking)
7. [Custody](#custody)
8. [Privacy](#privacy)
9. [Security levels](#security-levels)
10. [Events and metrics](#events-and-metrics)
11. [Persistence](#persistence)
12. [Other chains](#other-chains)
13. [Errors](#errors)

The examples use `bc` for the engine:

```dart
final bc = Aviary.instance;
```

## Ledger and finality

A `Node` is the simplest way to start: one validator with its accounts, its queue
of pending transfers and its blocks in a single object.

```dart
final node = bc.createNode(7);
final alice = node.fundAccount(1000);
final bob = node.fundAccount(0);
node.sendTo(alice, bob, 250);
node.sendTo(alice, bob, 50);
node.commit();
```

- **Nonces are handled for you.** Every transfer of an account carries a number,
  its nonce, so that it cannot be replayed. `sendTo` picks the next one and counts
  the transfers still waiting, so you can queue several before a block.
- **Blocks are final at once.** Validators vote in rounds, in the style of
  Tendermint, and their votes are combined into one BLS certificate. A final block
  is never undone, and two honest nodes cannot finalize different blocks at the
  same height.
- **Accounts or UTXOs.** You choose the state model when you create the chain:
  accounts with balances and nonces, or UTXOs with multisig outputs.
- **Post quantum signatures.** `fundHybridAccount` creates an account that signs
  with Ed25519 and ML-DSA-65 together. A chain can require such accounts.
- **The same bytes everywhere.** Every object has one valid encoding. The files in
  `vectors/` are replayed by the C++, Dart and Go tests.

Each shortcut has an explicit version for full control: `newAccount` and `credit`
instead of `fundAccount`, `submitTransfer` with a nonce instead of `sendTo`, and
`produceBlock` with a timestamp instead of `commit`.

## Application records

A record chain stores your data instead of balances. A record has:

- a key of 32 bytes that you choose, usually the hash of a name
- an owner, the only one who can update, transfer or delete it
- a version, which grows by one with every write
- a value of up to 64 KiB, in any format

```dart
final chain = bc.assembleRecordChain(chainId: 31, validator: bc.newValidator());
final key = bc.hash('asset:PUMP-0042'.utf8Bytes);

chain.write(facilities.secret, key, RecordOp.put, '{"status":"in service"}'.utf8Bytes);
chain.produceBlock(1);

chain.write(facilities.secret, key, RecordOp.transfer, lab.address);
chain.produceBlock(2);

final proof = chain.proveRecord(key);
print(bc.verifyStateProof(chain.stateRoot(), proof));
print(bc.recordFromProof(proof).version);
```

Proofs, snapshots and events work as they do for balances. To sign a write from a
key store use `chain.writeFromStore(store, author, key, op, value)`, and for a
hybrid account use `signRecordTxHybrid`.

`addTx` queues any signed transaction on any assembled chain, so transfers on the
account and UTXO models go the same way. The [registry example](../examples/registry)
is a complete application. A state model of your own is a C++ `StateMachine`
registered under its own name.

## Composable chains

You build a chain from three parts, chosen when you create it:

| Part | Choices |
|---|---|
| Engine: how blocks are approved | `bft` (votes), `pos` (stake), `vrf-pos` (stake, secret leader), `pow` (work) |
| State model: what the chain stores | `account`, `utxo`, `record` |
| Proposer: whose turn it is, for `pos` | `round-robin`, `stake-weighted` |

The choice is part of the genesis hash, so two chains with different parts are
different chains.

```dart
final validator = bc.newValidator();
final chain = bc.assembleSingleValidator(chainId: 9, validator: validator);
chain.produceBlock(1);
print(chain.height);
```

Every assembled chain works the same way: propose a block, seal it or mine it,
then submit it. `produceBlock` does the three steps.

You can also write an engine or a proposer rule in your own language and register
it under a name with `registerEngine` or `registerProposer`. The C++ core calls
your code to approve and check blocks.

## Subchains and chain trees

A parent chain can have children. The parent knows each child's validators and
records the child's finished blocks in its own, which is called anchoring. Anyone
who trusts the parent can then check a balance or a record on any child.

### Children fixed at the start

The parent's genesis lists its children: `encodeChildRegistration`,
`commitSubchainPolicy` and `commitParentBinding` set it up, `proposeAnchored`
anchors, and `encodeSubchainProof` with `verifySubchainProof` prove something
across both chains.

### Children added later

A parent created with a dynamic policy accepts signed operations in any block:
register a child, close one, or replace the keys that approve these operations.
Proving one child stays small: 634 bytes in a parent with 2,000 children.

```dart
final policy = bc.encodeDynamicSubchainPolicy(
  threshold: 1,
  registrars: [(scheme: SignatureScheme.ed25519, publicKey: registrarPublic)],
);
final mainGenesis = bc.commitSubchainPolicy(genesis, policy);
final mainHash = bc.genesisHash(mainGenesis);
final main = bc.assembleChain(mainGenesis, 0, key.public, key.secret)!;

final op = bc.signOp(
  bc.opRegister(registration),
  parentChainId: 1,
  parentGenesisHash: mainHash,
  registrarIndex: 0,
  secret: registrarSecret,
);
final registering = main.proposeSubchain(now, ops: [op]);
main.submit(registering, main.certify(registering));

final anchor = bc.pendingAnchor(main, userChain);
final anchoring = main.proposeSubchain(later, anchors: [anchor!]);
main.submit(anchoring, main.certify(anchoring));

final record = bc.verifyChildProof(
  bc.headerSubchainRoot(main.tip()),
  main.childProof(userChainId),
);
print(record.tipHeight);
```

The design and its threat analysis are in [SUBCHAINS.md](design/SUBCHAINS.md).

### A whole family at once

A chain tree declares parents and children together and runs them for you.

```dart
final tree = bc.buildChainTree(TreeNode(
  chainId: 1,
  blueprint: pos,
  validators: [root],
  children: [
    TreeNode(chainId: 42, validators: [a, b, c], children: [
      TreeNode(chainId: 420, validators: [d], accounts: [(address: alice, balance: 1000)]),
    ]),
  ],
));
tree.produce(420, 2);
tree.produce(42, 2);
tree.produce(1, 2);
print(tree.verify(tree.proveAccount(420, alice)));
```

`tree.onFinalized` is called for every final block, and `tree.txSource` supplies
the transactions of each chain.

## Validators that change, and light clients

**Changing validators.** `scheduleValidators` announces the next set. The next
block carries the announcement and is approved by the current validators; the new
ones take over in the block after it.

**Light clients** follow a chain without storing it. They start from the genesis
validators and check signatures only.

- `accept(header, certificate)` checks the next block.
- `acceptSkipping(checkpoint)` jumps to a much later block. It needs the
  signatures of validators who hold more than a third of the voting power the
  client already trusts.
- `syncTo` does the same and, when the validators changed too much for one jump,
  fetches the blocks in between that it needs.
- `setMaxSkip` and `setTrustLevel` limit how far a client jumps.

## Networking

`NetNode` is a validator, or an observer that follows without voting. It opens no
sockets and has no clock. You give it what arrives and it answers with what to
send and which timers to start, so your app decides how to connect, retry and
save battery.

```dart
final node = bc.newNetNode(genesis: genesis, me: 0, blsKey: myKey, peers: [1, 2]);

void apply(Outbound out) {
  for (final relay in out.relays) {
    sockets[relay.to].add(frame(sessions[relay.to].encrypt(relay.message)));
  }
  for (final t in out.timeouts) {
    Timer(Duration(milliseconds: 500 * (t.round + 1)), () => apply(node.onTimeout(t)));
  }
}

apply(node.start());
```

When a message from peer `p` arrives, call `apply(node.onGossip(p, message))`.
When `node.committed` is true, call `apply(node.advance())` to start the next
block.

**Whose turn it is.** Validators take turns to propose, one block each. If the one
in turn is offline, its timer runs out and the next one proposes.

**Transactions.** `setTransactions` hands a node the transactions to propose. Give
the same list to every validator, so that it does not matter whose turn it is. The
list is cleared when a block is final: set the next one before `advance`.

**Peers.** A peer that sends invalid data is scored and, in the end, banned
(`peerBanned`). One that connects late catches up with `replayLog`.

### Encrypted links

| | Use it | Protects against quantum computers |
|---|---|---|
| `SecureSession` | Between Aviary nodes | Identity and content |
| `NoiseSession` | With other software that speaks Noise XX | Identity only |

For a `SecureSession`, each node creates an identity with
`generateSecureIdentity`. One side calls `initiateSecureSession`, the other
`acceptSecureSession`, and after that `encrypt` and `decrypt` protect every
message. Always compare `peerIdentity` with the key you expected.

### Finding and admitting peers

- **Address books.** `signPeerRecord` creates a signed note of where a node is
  reached and which keys it uses. An `AddressBook` collects and checks them, and
  never lets someone take over a known name.
- **Admission.** `gate.admissionChallenge`, `policy.admissionAnswer` and
  `gate.admissionGranted` let only members in, without learning who they are. See
  [Privacy](#privacy).

### Many nodes in one process

`PeerMesh` connects nodes directly. It delivers messages in order and lets a timer
run out only when nothing else is left to deliver, so the same inputs always give
the same result. It is made for tests and simulations.

```dart
final mesh = PeerMesh([
  for (var i = 0; i < 4; i++)
    bc.newNetNode(genesis: genesis, me: i, blsKey: keys[i]),
])..linkAll();
mesh.start();
mesh.settle();
mesh.advance();
mesh.settle();
print(mesh.nodes.first.height);
mesh.free();
```

## Custody

- **Key stores.** `createKeyStore(passphrase)` encrypts private keys.
  `store.signTransfer` and `node.sendFromStore` sign inside the engine, and the
  key is wiped after use. Call `lock()` when your app goes to the background,
  `unlock(passphrase)` when it returns, and `loadKeyStore` to open a saved store.
- **Accounts that move between devices.** `sealAccountPassphrase` and
  `openAccountPassphrase` protect an account with a passphrase. `openAccountTo`
  and `openAccountSignedFrom` open one that was sealed to your key or signed by a
  known sender. The `Async` versions keep your interface responsive.
- **Shared keys.** `createThresholdAccount(3, 2)` creates an account that needs two
  of three shares to sign, and `makeCeremony` does it without anyone ever holding
  the whole key. `sealShare` protects a share and `signWithShares` combines enough
  of them into a normal signature.

## Privacy

**Sealed mempools.** `makeSealedMempool` keeps pending transactions encrypted to
the proposer's key. Everyone else sees only the fee, so they cannot read a
transaction and put their own in front of it. The proposer opens them when it
writes the block, so you still trust it not to misuse what it reads.

**Anonymous credentials.** An issuer (`newBBSIssuer`) gives each member a
credential with a level and an expiry date. The member shows a proof of it to a
`CredentialGate`, which lets them in without learning who they are. Two proofs of
the same credential cannot be linked.

With pseudonyms, a member has one stable name per period and purpose. That limits
each member to one entry, and lets you block one (`revokeNym`) without knowing who
it is. With blind issuance not even the issuer sees the member's secret.

The design is in [CREDENTIAL_GATE.md](design/CREDENTIAL_GATE.md).

## Security levels

A chain can fix a security level in its genesis (`describeAssurance`). It decides
which engines are allowed, whether post quantum signatures are required and how
proposers are chosen. A chain that does not meet its own level refuses to start.

## Events and metrics

Nodes, assembled chains and networked nodes report what happens as typed events.
`events()` returns the ones since the last call, and `eventStream` sends them as
they happen.

```dart
node.eventStream.listen((event) {
  switch (event) {
    case BlockFinalized(:final height, :final txCount):
      print('block $height with $txCount transactions');
    case TxAdmitted(:final txid):
      print('pending ${txid.shortHex}');
    case TxRemoved():
    case BlockRejected():
    case UnknownEvent():
      break;
  }
});
print(node.metricValues()['aviary_chain_height']);
```

`metrics()` returns the text Prometheus reads. A networked node also counts the
messages it received, relayed and dropped, the timers that ran out and the peers
it banned.

## Persistence

`node.snapshot()` returns the whole chain as bytes. `restoreNode(bytes)` continues
from the last block at once. `restoreNode(bytes, replay: true)` checks every block
again, which is slower and audits the history. `saveTo(path)` and
`restoreNodeFrom(path)` read and write the file for you.

```dart
final path = '${appDocuments.path}/chain.bin';
var node = await bc.restoreNodeFrom(path);
if (node == null) {
  node = bc.createNode(7);
  node.fundAccount(1000);
}
node.commit();
await node.saveTo(path);
```

`fundAccount` with an amount works only before the first block; after that, use
transfers.

Transfers that are still waiting for a block are not saved.

Assembled chains and chain trees are saved with `chain.snapshot()` and
`tree.snapshot()`, and opened with `bc.restoreChain(genesis, me, blsPublic,
blsSecret, bytes)` and `bc.restoreChainTree`. Call `chain.enableArchive()` first if
the snapshot should include the old blocks. A snapshot holds no private keys. One
that is damaged or belongs to another chain is refused, and
`bc.chainSnapshotError` says why.

A chain keeps every block in memory. `node.prune(height)` drops the old ones.

## Other chains

`ethAddress`, `btcAddress` and `solAddress` turn the keys of an Aviary account into
addresses on Ethereum, Bitcoin and Solana. The engine builds and signs
transactions for each:

- **Ethereum:** EIP-155 transactions, ERC-20 transfers, ABI encoding, `ecrecover`
- **Bitcoin:** P2PKH and P2WPKH with SegWit signatures (BIP143)
- **Solana:** transfers in the native message format

JSON-RPC clients are included; you supply the connection. The results are tested
against transactions from the real networks.

A federated bridge moves value between an Aviary chain and those networks. It
trusts a group of attestors, of whom more than two thirds must agree.

## Errors

A call the engine refuses throws an `AviaryException` with the reason as its
message and the kind in `status`: `badInput`, `notFound`, `genesisSealed`,
`outOfMemory` or `failure`. Compare the status, not the text. The other languages
do the same in their own way: `errors.Is` in Go, `code` in Node.js, `status()` in
Java and Kotlin, `kind` in Swift.
