//go:build !aviary_shared && !aviary_static && !aviary_pkgconfig && ((darwin && (amd64 || arm64)) || (linux && (amd64 || arm64)) || (windows && amd64))

package aviary

// Default linking: the engine archive of the target platform, which ships in
// this directory. Nothing has to be built, installed or configured, and the
// program needs no Aviary library at run time.
//
// Each archive is one object built by scripts/build_static_archive.sh. It
// defines the aviary_* functions only; CipherBird and its libraries inside it
// are private, so a program may also link CipherBird, libsodium or OpenSSL.
// The archives sit next to the Go files because `go mod vendor` copies only
// the directories of packages.
//
// macOS and Linux link the C++ runtime of the system. On Windows it is linked
// statically, so the program needs no MinGW DLL.

/*
#cgo darwin,amd64 LDFLAGS: ${SRCDIR}/libaviary_c_darwin_amd64.a
#cgo darwin,arm64 LDFLAGS: ${SRCDIR}/libaviary_c_darwin_arm64.a
#cgo linux,amd64 LDFLAGS: ${SRCDIR}/libaviary_c_linux_amd64.a
#cgo linux,arm64 LDFLAGS: ${SRCDIR}/libaviary_c_linux_arm64.a
#cgo windows,amd64 LDFLAGS: ${SRCDIR}/libaviary_c_windows_amd64.a
#cgo darwin LDFLAGS: -framework Security -framework CoreFoundation -lc++
#cgo linux LDFLAGS: -lstdc++ -lm -lpthread -ldl
#cgo windows CFLAGS: -DAVIARY_STATIC
#cgo windows LDFLAGS: -static -lstdc++ -lws2_32 -lcrypt32 -ladvapi32 -luser32 -lbcrypt
*/
import "C"
