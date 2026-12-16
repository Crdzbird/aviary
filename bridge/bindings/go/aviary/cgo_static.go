//go:build aviary_static

package aviary

// Links the static archive of a local build, build/static/libaviary_c.a,
// selected with `-tags aviary_static`. Build it first:
//
//	scripts/build_static_archive.sh
//	go build -tags aviary_static ./...
//
// CI uses this tag to test a new archive before it is copied into the module.

/*
#cgo darwin LDFLAGS: ${SRCDIR}/../../../../build/static/libaviary_c.a -framework Security -framework CoreFoundation -lc++
#cgo linux LDFLAGS: ${SRCDIR}/../../../../build/static/libaviary_c.a -lstdc++ -lm -lpthread -ldl
#cgo windows CFLAGS: -DAVIARY_STATIC
#cgo windows LDFLAGS: ${SRCDIR}/../../../../build/static/libaviary_c.a -static -lstdc++ -lws2_32 -lcrypt32 -ladvapi32 -luser32 -lbcrypt
*/
import "C"
