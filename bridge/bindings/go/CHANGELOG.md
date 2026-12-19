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
- **Breaking:** the module path ends in `/v2`:
  `github.com/Crdzbird/aviary/bridge/bindings/go/v2/aviary`.
- Every failure of the engine is an `*Error` with its reason, and `errors.Is`
  tells the kinds apart: `ErrBadInput`, `ErrNotFound`, `ErrNoMemory` and
  `ErrGenesisSealed`. `ErrRejected` keeps the reason behind it. The texts
  changed with it: compare with `errors.Is`, not the message.
- A node can drop old blocks: `Node.Prune(height)`, which never drops the newest.
  Until now a long running node kept every block in memory. A credential gate
  can forget the admissions of past epochs: `CredentialGate.ForgetAdmissionsBefore(epoch)`.
- **Breaking:** the module no longer depends on CipherBird's Go module, and it
  carries the engine itself: `go get` and `go build` work with nothing else
  built or installed on macOS, Linux and Windows. The engine's private
  libraries are not visible to the program. To link a local build, use
  `-tags aviary_shared` (the old default) or `-tags aviary_static`.
- `Free` can be called twice on every type. A chain with an event hook no
  longer leaks it.
- An empty result is an empty slice, not an error.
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

## 1.1.1

Needs libaviary_c built from the same source.

- Snapshot restore verifies every archived commit certificate.
  `RestoreChain`, `RestoreChainTree` and `ChainSnapshotError` used to check
  only that an archived certificate below the tip named its block, so a
  snapshot whose certificate signature or signer bitmap had been altered
  restored and `ArchivedCertificate` then returned the forged certificate.
  Each certificate is now verified (signer list, quorum power, aggregate BLS
  signature) under the validator set in force at its height, following
  validator rotations. When that set is no longer in the snapshot (it was
  announced in a block pruned from the archive and has since rotated out),
  the certificate must equal the last commit embedded in the next archived
  header. A snapshot that fails either check is refused.
- A snapshot of a chain other than BFT that carries an archive is refused.

## 1.1.0

Needs libaviary_c built from the same source.

- Built on CipherBird 1.6.0: the binding imports CipherBird's Go package
  from `bridge/bindings/go/cipherbird` and links `libcipherbird_c`.
- `PortableAccount.SealPassphrase` and `ShareCard.Seal` return an error for
  a `mem` that is not a multiple of 1024 bytes; zero still selects the
  sensitive preset.
- Subchains version 2: `DynamicSubchainPolicy`, `Registrar`, `OpRegister`,
  `OpClose`, `OpSetRegistrars`, `OpDigest`, `SignOp`, `AddOpApproval`,
  `Chain.ProposeSubchain`, `Chain.RegistryCounts`, `Chain.ChildRecord`,
  `Chain.ChildProof`, `VerifyChildProof`, `PendingAnchor`,
  `Chain.SubchainHopV2`, `EncodeSubchainProofV2`, `VerifySubchainProofV2`
  and `EncodedHeaderHash`.
- Persistence: `Chain.Snapshot`, `RestoreChain`, `ChainSnapshotError`,
  `Chain.Tip`, the opt in archive (`Chain.EnableArchive`, `ArchiveRange`,
  `ArchivedBlock`, `ArchivedCertificate`, `PruneArchive`),
  `ChainTree.Snapshot` and `RestoreChainTree`.
- `CryptoBackendVersion()` now ends with `(CipherBird <revision>)`, the
  CipherBird revision the engine was built from.

## 1.0.0

First stable release. The public API follows semantic versioning from this
release on.

- A faster engine: each transaction's signature is verified once on its
  way into a block instead of three times, and consensus no longer repeats
  vote and block checks within a height.
- Built against CipherBird 1.3.0 (libsodium 1.0.22, OpenSSL 3.5.9, public
  outputs such as digests, ciphertexts and signatures in plain memory
  instead of page-locked buffers); the CipherBird Go module pin moves to
  that commit.
- Application records: `Chain.Write`, `Record`, `ProveRecord`,
  `RecordNonce`, `AddTx`, `PendingCount`, `ChainID`, `StateRoot`;
  `SignRecordTx`, `AddressOf`, `RecordFromProof`.
- `SetEventHook`, `DrainEvents` and `Metrics` on `Chain` and `NetNode`.
- Records signed inside the engine from a key store (`KeyStore.SignRecord`,
  `Chain.WriteFromStore`) and by hybrid accounts (`SignRecordTxHybrid`);
  the chain queue reports `tx_admitted` and `tx_removed` events.
- `PeerMesh`, a deterministic in-memory mesh of `NetNode`s.
- Peer records and `AddressBook`, `NoiseSession`, and the admission
  handshake (`NewAdmissionChallenge`, `CredentialPolicy.AdmissionAnswer`,
  `CredentialGate.AdmissionGranted`).
- `NetNode.Record`, `RecordNonce` and `ProveRecord` on record model
  networks. `SetTransactions` lists are cleared when the height commits, so
  the next height's list is set before `Advance` and reaches its round 0
  proposal.

## 0.1.0

- Module path `github.com/Crdzbird/aviary/bridge/bindings/go`, depending on
  the CipherBird Go module.
- Event hook, snapshot and restore, key store backed signing, `NetNode` and
  `SecureSession` wrappers.

## 0.0.1

- Initial Go binding for the Aviary C ABI over cgo, covering every
  `aviary_*` function at the time: canonical bytes (`Hash`, `Txid`,
  `HeaderHash`), verification (`VerifyStateProof`, `VerifyTxInclusion`,
  `VerifyCommit`), the node, and EVM, Bitcoin and Solana interop.
- Lazy initialization on first use, `Preload()` on a goroutine, and
  `Init()` and `Initialized()` for explicit control.
- Linking through `cgo_local.go` (default), `cgo_pkgconfig.go`
  (`-tags aviary_pkgconfig`) or `cgo_static.go` (`-tags aviary_static`).
