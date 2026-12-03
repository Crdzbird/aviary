# The CipherBird release the Linux and Windows engines link, pinned by
# content. The archives are the static desktop archives CipherBird's Engines
# workflow builds and attests and its release attaches under these names;
# the header is bridge/cipherbird_c.h at the release commit. Update all of
# it together, from the release's SHA256SUMS and a fetch of the header at
# AVIARY_CIPHERBIRD_COMMIT, never from a local build.

set(AVIARY_CIPHERBIRD_TAG "v1.7.0")
set(AVIARY_CIPHERBIRD_COMMIT "6587085bb8e0d04d48b8748407823febbd34f776")
set(AVIARY_CIPHERBIRD_HEADER_SHA256 "2c28d9689e16775e8f9db628b8e540f99fe48fc9840c28f0c519f1015f3f0362")
set(AVIARY_CIPHERBIRD_SHA256_linux-x64 "67d4b57ccbdbee67a0d32cc0e6ed539c78f8ec54f1179960aeef3f72d3f76866")
set(AVIARY_CIPHERBIRD_SHA256_linux-arm64 "8477ad7718ceda5a9d692b69875347e9681163fa46ae55e9f1b23138521e4cf1")
set(AVIARY_CIPHERBIRD_SHA256_windows-x64-mingw "d53bb195c3bfead157cbace3eef165d4194fce5050f0ae408d22172f3fb082c0")
