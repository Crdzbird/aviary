# Aviary - Go binding

Idiomatic Go bindings for Aviary, a distributed-ledger core (ledger, BFT
consensus, mempool, observability, light-client verification) plus
EVM/Bitcoin/Solana interop, over a stable C ABI (`libaviary_c`) via cgo.

```go
import bc "github.com/Crdzbird/aviary/bridge/bindings/go/v2/aviary"

func main() {
    bc.Preload()                 // optional background warm-up - returns at once

    node := bc.NewNode(1)        // self-initializes; no Init() needed
    defer node.Free()
    aSec, _, aAddr, _ := node.NewAccount()
    _, _, bAddr, _ := node.NewAccount()
    node.Credit(aAddr, 1_000_000)
    node.SubmitTransfer(aSec, bAddr, 250_000, node.Nonce(aAddr))
    node.ProduceBlock(1)         // BFT finalize -> height 1

    // Light-client proof
    bc.VerifyStateProof(node.StateRoot(), node.ProveAccount(bAddr)) // true
}
```

## Initialization - lazy, with an optional background warm-up

The native backend initializes **lazily on first use**, so you never have to
remember `Init()`. To move that one-time work off the calling goroutine, call
`Preload()` near program start - the Go analog of the Flutter/Node fire-and-forget
preload:

| API | Blocks? | Use |
|---|---|---|
| `bc.Preload()` | no | Background warm-up (`go ensure()`); returns immediately. |
| `bc.NewNode(...)` / `bc.Hash(...)` / ... | no | Self-initializing; works with or without `Preload()`. |
| `bc.Init() error` | yes (once) | Optional; runs init synchronously and surfaces any error. |
| `bc.Initialized() bool` | - | `true` once the backend is ready. |

`aviary_init` is idempotent; init runs exactly
once (`sync.Once`), concurrency-safe.

## Crypto backend

The CipherBird engine is linked into `libaviary_c`, so this module has no
dependencies. `bc.CryptoBackendVersion()` reports the release it carries. A
program that also wants CipherBird's own Go API adds
`github.com/Crdzbird/CipherBird/bridge/bindings/go/v2` to its `go.mod`; the two
run side by side.

## Building & linking

Requires `CGO_ENABLED=1` and a C++ compiler for the link. The module carries
the engine, so `go get` and `go build` are all it takes on macOS 12+ (arm64,
amd64), Linux with glibc 2.35+ (amd64, arm64) and Windows with MinGW-w64
(amd64). Nothing of ours is needed at run time, and `go mod vendor` works. A
Linux program loads `libstdc++.so.6` at run time, which minimal container
images lack (`libstdc++6` on Debian).

The engine archive defines the `aviary_*` functions only. CipherBird,
libsodium and OpenSSL inside it are private, so a program can link its own
copies next to it.

To leave out the engine code a program never calls, let the system linker drop
it. Go does not accept these flags from a package, so pass them yourself:

```bash
go build -ldflags '-s -w -extldflags=-Wl,--gc-sections' ./...   # Linux
go build -ldflags '-s -w -extldflags=-Wl,-dead_strip' ./...     # macOS
```

Other ways to link, by build tag:

- `aviary_static` links `build/static/libaviary_c.a` of a checkout, built by
  `scripts/build_static_archive.sh`.
- `aviary_shared` links the shared library in the `build/` folder of a
  checkout and records an rpath to it. The repository's tests use it.
- `aviary_pkgconfig` takes the flags from an `aviary_c.pc` on
  `PKG_CONFIG_PATH` (template: `aviary_c.pc.in`).

## Lifetimes and callbacks

`Free` releases a node, chain, store, gate or session. Calling it twice does
nothing, and a call on a freed object returns an error or a zero value. There
is no finalizer: an object that is never freed lives as long as the process.
Do not call `Free` while another goroutine uses the object. A callback runs
inside the engine, so it must not panic.

```bash
go test ./aviary/      # unit tests + cross-binding determinism
go run  ./example            # ledger, proofs, events and interop
go run  ./cmd/demo           # cross-language golden-vector determinism check
```

## Errors

An error of the engine says why, and `errors.Is` tells the kinds apart:
`ErrBadInput`, `ErrNotFound`, `ErrGenesisSealed` and `ErrNoMemory`.

```go
if _, err := node.BlockAt(height); errors.Is(err, aviary.ErrNotFound) {
	return nil
}
```

A node keeps every block in memory; `node.Prune(height)` drops the old ones.

## Events, persistence, custody signing and networking

- Push events: `node.SetEventHook(func(json string))` (Go), `node.onEvent(cb)`
  (npm), `node.setEventHook(Consumer<String>)` (JVM), `node.setEventHook { }`
  (Swift) receive each chain event as one JSON object; a nil hook restores
  buffering for the drain call.
- The same events and metrics on an assembled chain and a networked node:
  `Chain` and `NetNode` expose drain events, set event hook and metrics in
  every binding. A chain reports block_finalized or block_rejected per submit;
  a networked node reports block_finalized per committed height and counts
  gossip received, relayed and dropped, timeouts fired and peers banned.
- Persistence: `Snapshot` / `RestoreNode` / `BlockAt` rebuild a node from one
  blob by replaying its blocks through consensus.
- Custody signing: `KeyStore.SignTransfer`, `Node.SubmitTransferFromStore` and
  `Node.SubmitTx` sign from the sealed store without the secret ever leaving
  the engine; `PublicKey`, `Has`, `Addresses`, `Lock` round out the store.
- Networking: `NetNode` runs BFT consensus over a gossip mesh with no socket
  and no clock; every input returns the relays to send and the timeouts to
  arm (`Start`, `OnGossip`, `OnTimeout`, `Advance`, `SetTransactions`,
  `ReplayLog`). `SecureSession` protects each link with the mutually
  authenticated post quantum hybrid handshake (`GenerateSecureIdentity`,
  `InitiateSecureSession`, `AcceptSecureSession`, `Encrypt`, `Decrypt`).
  Names follow each language's casing.

## Records, peering and admission

- Records: a chain built from a genesis with state model 2 stores 32 byte
  keys, each with an owner, a version and a value of up to 64 KiB.
  `Chain.Write(secret, key, op, value)` signs and queues a write with the
  nonce taken from the chain; the ops are `RecordPut`, `RecordTransfer` and
  `RecordDelete`, and only the owner may update, transfer or delete.
  `Chain.Record`, `Chain.RecordNonce` and `Chain.ProveRecord` read the
  committed state, and `RecordFromProof(proof)` reads the record out of a
  state proof that verified. `SignRecordTx` signs a write without a chain
  handle.
- Custody and post quantum authors: `Chain.WriteFromStore(store, from, key,
  op, value)` and `KeyStore.SignRecord` sign record writes from the sealed key
  store, with the scheme taken from the stored key. `Node.NewAccountHybrid`,
  `Node.SubmitTransferHybrid` and `SignRecordTxHybrid` sign with Ed25519 and
  ML-DSA-65 together in the version 2 envelope.
- Networked records: on a record model network `NetNode.Record`,
  `NetNode.RecordNonce` and `NetNode.ProveRecord` answer on every node,
  observers included. A proposer includes the list given to `SetTransactions`.
  Validators take turns, one height each, so give the list to all of them. It
  is cleared when the height commits: set the next height's list after the
  commit and before `Advance`.
- In process meshes: `NewPeerMesh(nodes...)` with `Link`, `LinkAll`, `Start`,
  `Advance`, `Step` and `Settle(validators...)` relay in emission order and
  fire timeouts only when nothing is pending, for tests and single process
  networks.
- Peer exchange: `SignPeerRecord`, `VerifyPeerRecord` and `ReadPeerRecord`
  handle self signed peer records (id, host, port, KEM and signature keys,
  optional prekey). `NewAddressBook` / `DecodeAddressBook` give an
  `AddressBook` with `Add`, `Merge`, `Record(id)`, `Records` and `Encode`; a
  merge verifies every record and never overwrites a known id.
- Noise links: `GenerateNoiseIdentity`, `InitiateNoiseSession(me, prologue)`
  and `AcceptNoiseSession(me, msg0, prologue)`; the session runs
  `HandshakeMessage`, `CompleteInitiator` / `CompleteResponder`, exchanges
  `IdentityProof` / `VerifyIdentityProof`, then `Encrypt` and `Decrypt`. Pin
  `PeerIdentity` so a reconnecting peer cannot change keys.
- Admission: `NewAdmissionChallenge(epoch)` gives a nonce to keep and a wire
  to send; the peer answers with `CredentialPolicy.AdmissionAnswer(credential,
  wire)` and the verifier checks it with
  `CredentialGate.AdmissionGranted(epoch, nonce, answer, now)`, so only
  credential holders get past the handshake.

## Install

```bash
go get github.com/Crdzbird/aviary/bridge/bindings/go/v2@latest
```

The binding is a cgo wrapper over a C library, so a fetched copy needs that
library available through pkg-config: install `libaviary_c` with its `.pc` file
(`bridge/bindings/go/aviary/aviary_c.pc.in` is the template) and build with

```bash
go build -tags aviary_pkgconfig ./...
```

Inside this repository the root `go.work` puts the binding and the example
servers in one workspace, so plain
`go build` and `go test` link the development build in `build/` without any
tags.
