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
- Every failure of the engine is an `AviaryError` with its reason as the message
  and its kind in `code`, such as `AVIARY_NOT_FOUND` or `AVIARY_BAD_INPUT`. The
  texts changed with it: compare `code`, not the message.
- A node can drop old blocks: `node.prune(height)`, which never drops the newest.
  Until now a long running node kept every block in memory. A credential gate
  can forget the admissions of past epochs: `gate.forgetAdmissionsBefore(epoch)`.
- Windows x64 and Intel Macs have a prebuilt engine.
- `free()` can be called twice on every object, and an object dropped without
  `free()` is released when it is garbage collected. Callbacks are released
  with their object.
- What a callback throws is reported as a process warning instead of being
  dropped, and an empty result is an empty Buffer instead of an error.
- `CIPHERBIRD_LIBRARY` is gone: every engine is self contained. On Windows the
  loader opens `aviary_c.dll`, the name the engine has.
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
- Moves to koffi 3, which installs only the binary of the current platform:
  `node_modules` drops from about 28 MB to 3.4 MB.

## 1.1.1

The prebuilt engines are rebuilt from Aviary 1.1.1 on CipherBird 1.6.0.

- Snapshot restore verifies every archived commit certificate.
  `restoreChain`, `ChainTree.restore` and `chainSnapshotError` used to check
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

- The prebuilt engines are built against CipherBird 1.6.0, whose C ABI is
  now named `cipherbird_*`. `sealShare` and `sealAccountPassphrase` throw
  for a `mem` that is not a multiple of 1024 bytes; zero still selects the
  sensitive preset.
- Subchains version 2 (docs/design/SUBCHAINS.md Part 2): a parent whose
  genesis commits a dynamic policy (`encodeDynamicSubchainPolicy`,
  `encodeRegistrar`) registers, closes and re-keys children in any block
  through registrar signed operations (`opRegister`, `opClose`,
  `opSetRegistrars`, `opDigest`, `signOp`, `addOpApproval`,
  `Chain.proposeSubchain`). The registry is a Merkle tree of fixed 230 byte
  records: `Chain.registryCounts`, `childRecord`, `childProof`,
  `verifyChildProof`, `decodeChildRecord`, `pendingAnchor`,
  `Chain.subchainHopV2`, `encodeSubchainProofV2`, `verifySubchainProofV2`,
  `encodedHeaderHash`, and the `SigAlgo`, `ChildStatus`, `HopFlat` and
  `HopRecord` constants.
- Chain persistence: `Chain.tip`, `Chain.snapshot`, `restoreChain` and
  `chainSnapshotError`; a restored chain continues byte for byte. The block
  archive: `Chain.enableArchive`, `archiveRange`, `archivedBlock`,
  `archivedCertificate`, `pruneArchive`. Chain trees: `ChainTree.snapshot`
  and `ChainTree.restore`.
- `test/dynamic_subchain.test.js` replays `vectors/subchain_v2_vectors.txt`
  call for call.
- `cryptoBackendVersion()` now ends with `(CipherBird <revision>)`, the
  CipherBird revision the engine was built from.

## 1.0.0

First stable release of aviary-ledger, the Aviary ledger for Node.js over
koffi, built on the CipherBird 1.3.0 crypto engine. The public API follows semantic versioning
from this release on.

- The ledger: accounts (Ed25519 and hybrid post quantum), signed transfers,
  a mempool, BFT finality, state and inclusion proofs, snapshots and
  restore.
- Composable chains with foreign engines and proposers written in
  JavaScript, application records (`Chain.write`, `record`, `proveRecord`,
  `recordFromProof`, `writeFromStore`, `signRecordTxHybrid`), `Chain.addTx`
  for any signed transaction with queue events, subchains,
  validator rotation, light clients and chain trees.
- Networking: `NetNode` over an application owned transport, `PeerMesh`
  for in-process meshes, `SecureSession` and `NoiseSession` links, peer
  records and `AddressBook`, and the admission handshake. On record model
  networks `NetNode.record`, `recordNonce` and `proveRecord` answer on every
  node; `setTransactions` lists are cleared when the height commits, so the
  next height's list is set before `advance`.
- Custody: key stores that sign without revealing secrets, portable and
  threshold accounts. Assurance postures, sealed mempools and anonymous
  membership credentials.
- Events (`drainEvents`, `onEvent`) and Prometheus metrics on `Node`,
  `Chain` and `NetNode`.
- EVM, Bitcoin and Solana addresses and signing.
- TypeScript declarations for the whole API in `index.d.ts`.
- One self contained native library each for macOS arm64 and Linux x64
  and arm64 is bundled (6 MB package);
  the engine loads on first use or through `preload()`.
