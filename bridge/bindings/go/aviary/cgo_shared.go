//go:build aviary_shared && !aviary_static

package aviary

// Links the shared library of a local build, selected with
// `-tags aviary_shared`. The repository's own tests use it, so they exercise
// the engine that was just built.
//
// The library is looked for in build/ of the repository this module is checked
// out in, and an absolute rpath to that folder is recorded, so a program built
// here runs with no DYLD_LIBRARY_PATH or LD_LIBRARY_PATH. To link another
// build, name its folder in CGO_LDFLAGS:
//
//	export CGO_LDFLAGS="-L/opt/aviary/lib -Wl,-rpath,/opt/aviary/lib"
//	go build -tags aviary_shared ./...

/*
#cgo LDFLAGS: -L${SRCDIR}/../../../../build -laviary_c -Wl,-rpath,${SRCDIR}/../../../../build
*/
import "C"
