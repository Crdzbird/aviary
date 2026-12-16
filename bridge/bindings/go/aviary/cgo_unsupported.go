//go:build cgo && !aviary_shared && !aviary_static && !aviary_pkgconfig && !((darwin && (amd64 || arm64)) || (linux && (amd64 || arm64)) || (windows && amd64))

package aviary

// This file compiles only on a platform with no engine archive in the module.
// The reference below fails the build with a name that says so. Build the
// engine for the platform and link it with `-tags aviary_shared`,
// `aviary_static` or `aviary_pkgconfig`.

func init() {
	_ = aviary_has_no_engine_for_this_platform__see_README_Building
}
