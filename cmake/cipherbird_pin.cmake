# The CipherBird release the Linux and Windows engines link, pinned by
# content. The archives are the static desktop archives CipherBird's Engines
# workflow builds and attests and its release attaches under these names;
# the header is bridge/cipherbird_c.h at the release commit. Update all of
# it together, from the release's SHA256SUMS and a fetch of the header at
# AVIARY_CIPHERBIRD_COMMIT, never from a local build.

set(AVIARY_CIPHERBIRD_TAG "v1.7.1")
set(AVIARY_CIPHERBIRD_COMMIT "e725ee0b865d70a9e72579590d5dbe5fa470fcf7")
set(AVIARY_CIPHERBIRD_HEADER_SHA256 "2c28d9689e16775e8f9db628b8e540f99fe48fc9840c28f0c519f1015f3f0362")
set(AVIARY_CIPHERBIRD_SHA256_linux-x64 "1e10807d4e510bf0cdf0ed16d50da27a05a771f45f9243a078de50dac7135610")
set(AVIARY_CIPHERBIRD_SHA256_linux-arm64 "1eca1da2a429a645473429565a7b35b1fff60b45bf7c761e24d40f47cb5cbbe3")
set(AVIARY_CIPHERBIRD_SHA256_windows-x64-mingw "9c6f458ee56e3eede4ff7d2393b4ec00f4ee48fe2e6a92962c269cf1ada22010")
