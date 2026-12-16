# The CipherBird release every engine links, pinned by content. The archives are
# the static desktop archives CipherBird's Engines workflow builds and attests
# and its release attaches under these names; the header is
# bridge/cipherbird_c.h at the release commit. Update all of it together, from
# the release's SHA256SUMS and a fetch of the header at
# AVIARY_CIPHERBIRD_COMMIT, never from a local build.

set(AVIARY_CIPHERBIRD_TAG "v2.0.3")
set(AVIARY_CIPHERBIRD_COMMIT "35845267f00f3823eac38c19bdfb76e494144aa0")
set(AVIARY_CIPHERBIRD_HEADER_SHA256 "d311c58d9d723f61446e7e8454907b1eab2d0ff38b488d8c7acbb95ba879638f")
set(AVIARY_CIPHERBIRD_SHA256_darwin-arm64 "3a7dc0c81451e1af89e97a10d1377e39f1e1224cf4807135dd446af95fa60b7e")
set(AVIARY_CIPHERBIRD_SHA256_darwin-x64 "54acd8c19b88eea21b988f07ff43ccfb088647cb0cc5306d30637eae18d5b8cc")
set(AVIARY_CIPHERBIRD_SHA256_linux-x64 "2982a37ff03e5533d0d6094f0c8c6ff64d0ea7b0bc0d3fa7ef045087678313d0")
set(AVIARY_CIPHERBIRD_SHA256_linux-arm64 "66685bc76e9663474b7fae4bee5d1f7536c1bb42d475808add549cf4082aced8")
set(AVIARY_CIPHERBIRD_SHA256_windows-x64-mingw "88a1164db99c9d68a0ebe5c318936b6dbb254e02b6aa0de6361bf0dac4be8130")
