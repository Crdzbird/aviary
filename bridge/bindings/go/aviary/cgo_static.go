//go:build aviary_static

package aviary

// Fully-static linking, selected with `-tags aviary_static`.
//
// Links the merged archive build/static/libaviary_c.a, which holds the aviary
// core, its C ABI and CipherBird:
//
//	scripts/build_static_archive.sh
//	go build -tags aviary_static ./...
//
// The resulting binary needs no libaviary_c at run time: nothing to ship
// alongside it, no rpath, no DYLD_LIBRARY_PATH/LD_LIBRARY_PATH. Only the C++
// runtime and the system libraries are resolved dynamically.

/*
#cgo CFLAGS: -I${SRCDIR}/../../../
#cgo darwin LDFLAGS: ${SRCDIR}/../../../../build/static/libaviary_c.a -framework Security -framework CoreFoundation -lc++
#cgo linux  LDFLAGS: ${SRCDIR}/../../../../build/static/libaviary_c.a -lstdc++ -lm
*/
import "C"
