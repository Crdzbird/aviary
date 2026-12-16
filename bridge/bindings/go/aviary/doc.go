// Package aviary provides idiomatic Go bindings for Aviary, a
// distributed-ledger core (ledger, BFT consensus, mempool, observability,
// light-client verification) plus EVM/Bitcoin/Solana interop, exposed through a
// stable C ABI (libaviary_c).
//
// # Initialization
//
// The native backend self-initializes lazily on first use, so callers never
// have to remember to call [Init]. To move that one-time work off the calling
// goroutine, call [Preload] (fire-and-forget) near program start:
//
//	aviary.Preload() // background warm-up; returns immediately
//	node := aviary.NewNode(1) // synchronous; self-initializes if needed
//
// # Requirements
//
// This package uses cgo and links against libaviary_c, which carries its crypto
// engine (CipherBird) inside. CGO_ENABLED=1 is required. Build the library once
// and make it discoverable at link and run time (see cgo_local.go /
// cgo_pkgconfig.go).
package aviary
