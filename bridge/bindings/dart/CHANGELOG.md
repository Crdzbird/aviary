# Changelog

## 2.0.0

- **Breaking:** validators sign their proposals, and sign a prevote and a
  precommit as different messages. A 2.0 validator refuses the messages of a
  1.x one, so stop a network between two heights, upgrade every validator and
  start it again. Blocks, certificates, proofs, snapshots and stored chains keep
  their format: 2.0 reads what 1.x wrote, and light clients need no change.
- **Breaking:** validators take turns to propose. The first proposer moves on by
  one with every height, where validator 0 used to open all of them. Give
  pending transactions to every validator: a list only one of them holds waits
  for its turn. A validator that is offline now delays the heights of its turn
  only.
- A validator set whose total voting power exceeds 2^63-1 is refused.
- Every failure carries the engine's reason and its kind. `AviaryStatus` gains
  `notFound` and `outOfMemory`. Where a call threw a `StateError` or a fixed
  text for something the engine refused, it now throws an `AviaryException`.
- A node can drop old blocks: `Node.prune(height)`, which never drops the newest.
  Until now a long running node kept every block in memory. A credential gate
  can forget the admissions of past epochs: `CredentialGate.forgetAdmissionsBefore(epoch)`.
- The engines carry CipherBird 2.0.3 (libsodium 1.0.22, BLAKE3 1.8.9, OpenSSL
  3.5.10, liboqs 0.17.0, libsecp256k1 0.8.0, blst 0.3.17). Data sealed and
  signatures made by 1.1.1 still open and verify.
- Less work per block: a block is executed once instead of three times, commit
  certificates and witness signatures are checked once, a node no longer checks
  its own votes, and the mempool keeps its order and the next nonces up to date.
  State copies share what did not change. Roots, blocks, proofs and snapshots
  are the same bytes as before.
- A pending transaction whose nonce is already used is dropped from the mempool.
- Passing large byte lists to the engine is faster: hashing 64 KiB in a release
  build takes 37 us instead of 217.
- Networking has tighter bounds: frame sizes, what is relayed before it is
  verified, and how far ahead of its own round a node keeps messages.
- A block that was committed is no longer reported as rejected when writing
  it to the archive fails, and pending transactions survive a failed commit.
- No C++ exception can leave a C function; a null handle is an error instead
  of a crash. Buffers that held secrets are wiped when freed. The event log
  keeps the newest 16384 events and counts what it dropped.
- Windows x64: `aviary_c.dll`, built with MinGW-w64. The TCP transport and
  the admission socket run on Winsock 2.
- The Linux and Windows engines are built, tested and attested by CI on their
  own operating systems, against CipherBird's attested static archive. A
  build downloads nothing. In a git or path checkout,
  `hooks.user_defines.aviary_dart.engine: source` builds the engine from the
  C++ sources instead.
- Intel Macs have an engine.
- The Linux engines need glibc 2.35 or newer (built on Ubuntu 22.04, with
  libstdc++ linked in).
- Needs `code_assets` 2.2 and `ffi` 2.2.
- The WebAssembly engine no longer ships inside Android, iOS and desktop
  Flutter apps, which saves 1.2 MB. Needs Flutter 3.41 or later to take effect.

## 1.1.1

The bundled macOS, Linux and web engines are rebuilt from Aviary 1.1.1
on CipherBird 1.6.0.

- Snapshot restore verifies every archived commit certificate.
  `restoreChain`, `restoreChainTree` and `chainSnapshotError` used to check
  only that an archived certificate below the tip named its block, so a
  snapshot whose certificate signature or signer bitmap had been altered
  restored and `archivedCertificate` then returned the forged certificate.
  Each certificate is now verified (signer list, quorum power, aggregate BLS
  signature) under the validator set in force at its height, following
  validator rotations. When that set is no longer in the snapshot (it was
  announced in a block pruned from the archive and has since rotated out),
  the certificate must equal the last commit embedded in the next archived
  header. A snapshot that fails either check is refused.
- A snapshot of a chain other than BFT that carries an archive is refused.

## 1.1.0

The bundled macOS and Linux engines are rebuilt with the functions below.

**Web**

- `package:aviary_dart/aviary.dart` compiles to JavaScript and WebAssembly.
  In a browser it exports the stateless part of the API over a WebAssembly
  build of the same C++ core, so results are byte identical to every other
  binding: `hash`, `txid`, `headerHash`, `verifyStateProof`,
  `verifyTxInclusion`, `verifyCommit`, `blockHeader`, `headerSubchainRoot`,
  `encodedHeaderHash`, `verifyChildProof`, `decodeChildRecord` and
  `verifySubchainProofV2`, with `AviaryException`, `ChildRecord` and the hex
  helpers. Other platforms are unchanged.
- The engine ships as `native/web/aviary.mjs` and `aviary.wasm` (1.1 MB),
  declared as Flutter assets, so a Flutter web app serves it with no setup.
  A page can point elsewhere with `self.aviaryEngineUrl`, or a build with
  the `AVIARY_WEB_ENGINE` define.
- A browser cannot load WebAssembly synchronously: await
  `Aviary.ensureInitialized()` once before `Aviary.instance`, `load` or
  `open`, which throw an `AviaryException` until then. 64 bit arguments
  are exact up to 2 to the 53, the largest integer a browser number holds.
- `ChildRecord` decoding reads its 64 bit fields as two 32 bit halves, the
  same values on every platform.

**Engine**

- The engine reports the CipherBird revision it was built from:
  `cryptoBackend()` now ends with `(CipherBird <revision>)`.
- The bundled macOS, Linux and web engines are built against CipherBird
  1.6.0. Its C ABI is now named `cipherbird_*`, and it carries the P-256
  and libcrypto thread safety fixes and the 1.6.0 input hardening.
- `sealAccountPassphrase` and `sealShare`, and their `Async` forms, throw
  an `AviaryException` for an Argon2id memory cost that is not a multiple
  of 1024 bytes, and opening refuses an envelope that records one.
  Argon2id counts memory in whole KiB, so such a cost was silently rounded
  down before. Zero still selects the sensitive preset.

**Packaging**

- The build hook now bundles the macOS engine as a code asset too, so a
  `dart build cli` bundle carries `libaviary_c` in `bundle/lib` and runs
  with no package config and no `AVIARY_DYLIB`. On macOS the hook leaves the
  engine to the `aviary` and `aviary_lite` plugins when the app depends on
  one of them, so an app never carries two.

**Subchains version 2**

- A parent with a dynamic policy (`encodeDynamicSubchainPolicy`, registrars
  as `RegistrarEntry`) registers children in any block: `opRegister`,
  `opClose`, `opSetRegistrars`, `opDigest`, `signOp`, `addOpApproval` and
  `Chain.proposeSubchain`.
- A Merkle registry with one `ChildRecord` per child: `Chain.childRecord`,
  `Chain.childProof`, `Chain.registryCounts`, `verifyChildProof`,
  `pendingAnchor`, `Chain.subchainHopV2`, `encodeSubchainProofV2`,
  `verifySubchainProofV2` and `encodedHeaderHash`.

**Persistence**

- `Chain.snapshot`, `restoreChain` and `chainSnapshotError`; an opt in block
  archive (`Chain.enableArchive`, `archiveRange`, `archivedBlock`,
  `archivedCertificate`, `pruneArchive`); `Chain.tip`.
- `ChainTree.snapshot` and `restoreChainTree`.

## 1.0.0

First stable release of the Dart API for the Aviary ledger, built on the
CipherBird 1.3.0 crypto engine. The public API follows semantic versioning
from this release on.

**Ledger**

- `Node`: accounts (Ed25519 and hybrid Ed25519 + ML-DSA-65), signed
  transfers, a mempool, BFT finality with BLS aggregated certificates,
  state and transaction inclusion proofs.
- `nextNonce` counts transfers still pending, and `send`, `sendTo` and
  `sendFromStore` use it, so several transfers per account can be queued
  before a block.
- Persistence: `snapshot`, `restoreNode` (resumes from the carried ledger
  state, or `replay: true` to audit every block), `saveTo`,
  `restoreNodeFrom` and `blockAt`.

**Chains**

- Composable chains: blueprints that mix a consensus engine (`bft`, `pos`,
  `vrf-pos`, `pow`), a state model (`account`, `utxo`, `record`) and a
  proposer policy, committed into the genesis hash. Foreign engines and
  proposers written in Dart.
- Application records: `assembleRecordChain` builds a chain that stores
  owned, versioned objects instead of balances. `Chain.write`, `record`,
  `proveRecord` and `recordFromProof` cover the whole lifecycle;
  `writeFromStore` signs inside the engine from a `KeyStore` and
  `signRecordTxHybrid` signs with a hybrid post quantum account.
  `Chain.addTx` queues any signed transaction on any assembled chain, and
  the queue reports `TxAdmitted` and `TxRemoved` events.
- Subchains with anchoring and cross chain proofs, validator rotation,
  light clients with the overlap rule and bisection, and chain trees that
  build and produce a whole family of chains.

**Networking**

- `NetNode` runs BFT consensus over a gossip mesh while the app owns
  sockets and timers; `SecureSession` gives each link a mutually
  authenticated, post quantum hybrid channel.
- `PeerMesh`: a deterministic in-memory mesh of `NetNode`s for tests,
  simulations and single process networks.
- `AddressBook` and self signed peer records with verified peer exchange,
  `NoiseSession` (Noise XX with a post quantum identity proof), and the
  anonymous membership admission handshake (`admissionChallenge`,
  `admissionAnswer`, `admissionGranted`).
- Record model networks: `NetNode.record`, `recordNonce` and `proveRecord`
  answer on every node, observers included. `setTransactions` lists are
  cleared when the height commits, so the next height's list is set before
  `advance` and reaches its round 0 proposal.

**Custody, assurance and credentials**

- `KeyStore` seals secrets at rest and signs inside the engine
  (`signTransfer`, `sendFromStore`, `submitTransferFromStore`), with
  `lock`, `unlock`, `publicKey`, `has` and `addresses`.
- Portable accounts sealed to a passphrase, a recipient or with a
  signature; threshold accounts with ceremonies and sealed shares. Argon2
  bound operations have async variants that run on a worker isolate.
- Assurance postures, sealed mempools and anonymous membership credentials
  with an optional pseudonymous mode.

**Observability**

- Typed events (`BlockFinalized`, `BlockRejected`, `TxAdmitted`,
  `TxRemoved`, `UnknownEvent`) from `events()` and a push based
  `eventStream`, plus Prometheus metrics, on `Node`, `Chain` and `NetNode`.

**Packaging and ergonomics**

- Native symbols are resolved once per library, and each call's inputs
  share one native block that is wiped before it is freed, so secret keys
  do not linger in freed memory.

- The engine ships as one self contained library per platform (macOS arm64
  2.8 MB, Linux x64 and arm64); the build hook
  bundles the Linux library as a code asset, and `Aviary.loadedFrom`
  reports which library was loaded. `AVIARY_DYLIB` points at any other
  build.
- Native handles are released by a finalizer; releasing twice is a no-op.
  `withNode`, `withKeyStore` and `withTree` release at the end of a scope.
- `AviaryException.status` carries the C ABI status (`AviaryStatus`).
- Shortcut extensions: hex helpers, funded accounts, one call blocks,
  single validator chains, whole threshold ceremonies, fluent chain trees.
- API docs are grouped into dartdoc categories. Requires Dart 3.10.
