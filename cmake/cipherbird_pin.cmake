# The CipherBird release the Linux and Windows engines link, pinned by
# content. The archives are the static desktop archives CipherBird's Engines
# workflow builds and attests and its release attaches under these names;
# the header is bridge/cipherbird_c.h at the release commit. Update all of
# it together, from the release's SHA256SUMS and a fetch of the header at
# AVIARY_CIPHERBIRD_COMMIT, never from a local build.

set(AVIARY_CIPHERBIRD_TAG "pending")
set(AVIARY_CIPHERBIRD_COMMIT "")
set(AVIARY_CIPHERBIRD_HEADER_SHA256 "")
set(AVIARY_CIPHERBIRD_SHA256_linux-x64 "99cad46001b0a879e6c116dc2ce7980a7a9d06cfa51865f1adda9dfcee75cb97")
set(AVIARY_CIPHERBIRD_SHA256_linux-arm64 "2f63ba3fccd7aef3c3013fbb04d928b6dd52bf223ebdc47876cbfa3d4e7364c7")
set(AVIARY_CIPHERBIRD_SHA256_windows-x64-mingw "57c9935ecc73b1be15aa1d60c4b9a5620da4b8311480132976bf4b6f00e9ffdc")
