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
- **Breaking:** the plugin carries its own engine and no longer depends on or
  re-exports `cipherbird`. An app that calls CipherBird adds `cipherbird` to
  its own pubspec; both run side by side.
- The Android library is 3.5 MB on arm64 and needs no second library; 32-bit
  ARM phones are supported (2.6 MB). The iOS
  and macOS directories each ship only their own platform's framework.
- The engines carry CipherBird 2.0.3 (libsodium 1.0.22, BLAKE3 1.8.9, OpenSSL
  3.5.10, liboqs 0.17.0, libsecp256k1 0.8.0, blst 0.3.17). Data sealed and
  signatures made by 1.1.1 still open and verify.
- Less work per block: a block is executed once instead of three times, commit
  certificates and witness signatures are checked once, a node no longer checks
  its own votes, and the mempool keeps its order and the next nonces up to date.
  State copies share what did not change. Roots, blocks, proofs and snapshots
  are the same bytes as before.
- A pending transaction whose nonce is already used is dropped from the mempool.
- Networking has tighter bounds: frame sizes, what is relayed before it is
  verified, and how far ahead of its own round a node keeps messages.
- A block that was committed is no longer reported as rejected when writing
  it to the archive fails, and pending transactions survive a failed commit.
- No C++ exception can leave a C function; a null handle is an error instead
  of a crash. Buffers that held secrets are wiped when freed. The event log
  keeps the newest 16384 events and counts what it dropped.
- Linux desktop (x64 and arm64) and Windows desktop (x64): the plugin
  declares both and an app gets the self contained engine from
  `aviary_dart`'s build hook during `flutter build linux` or `flutter build
  windows`, with its own private copy of CipherBird and nothing to run by
  hand. See `aviary_dart`'s changelog.

## 1.1.1

The bundled AviaryC frameworks and Android libraries are rebuilt from
Aviary 1.1.1 on CipherBird 1.6.0. Requires `aviary_dart` 1.1.1.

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

- Requires `cipherbird` 1.6.0. CipherBird renamed its C ABI to
  `cipherbird_*`, and the bundled AviaryC frameworks and Android library
  now resolve those names against the cipherbird package's engine, which
  `cipherbird` 1.3.0 does not export.
- Through CipherBird 1.6.0, passphrase sealing (`sealShare`,
  `sealAccountPassphrase`) refuses an Argon2id memory cost that is not a
  multiple of 1024 bytes; zero still selects the sensitive preset.
- Subchains version 2 and persistence from `aviary_dart`, re-exported:
  dynamic child registration signed by registrars, a Merkle registry with
  one provable `ChildRecord` per child, closing and registrar rotation,
  version 2 cross chain proofs, chain snapshots with an opt in block
  archive, and chain tree snapshots. The bundled native libraries are
  rebuilt with these functions.
- Web: through `aviary_dart` 1.1.0 the package compiles for the web, where
  `ensureInitialized` loads the WebAssembly engine and the stateless calls
  (hashing, header hashes, proof and certificate checks) work in a browser.
  Await `ensureInitialized` before `instance` on the web.
- The engine reports the CipherBird revision it was built from in
  `cryptoBackend()`.

## 1.0.0

First stable release: the Aviary ledger for Flutter on Android, iOS and
macOS. The public API follows semantic versioning
from this release on.

- The whole `aviary_dart` API: the ledger with BFT finality, composable
  chains with application records, subchains, validator rotation, light
  clients, chain trees, networking with `NetNode`, `SecureSession` and
  `PeerMesh`, custody, assurance postures, sealed mempools, anonymous
  membership credentials, typed event streams and metrics, and record
  queries on networked nodes.
- Shares the native engine with the `cipherbird` package (1.3.0 or later)
  and re-exports its Dart API, so the engine exists once in the app.
- `AviaryShared` entry point (`ensureInitialized`, `instance`) and the shortcut
  extensions of `aviary_dart`.
- Requires Android API 24, iOS 15 and macOS 12, matching the CipherBird
  engine.
- A four tab example app: ledger, events, records and network.
- Ships an Apple privacy manifest: no tracking, no collected data, and the
  file timestamp and system boot time reasons declared.
