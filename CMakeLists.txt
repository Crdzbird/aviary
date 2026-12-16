cmake_minimum_required(VERSION 3.20)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" AVIARY_VERSION_FROM_FILE LIMIT_COUNT 1)
string(STRIP "${AVIARY_VERSION_FROM_FILE}" AVIARY_VERSION_FROM_FILE)
project(aviary VERSION ${AVIARY_VERSION_FROM_FILE} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Hidden by default; the C ABI marks its exports explicitly (AVIARY_API).
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# Optional AddressSanitizer + UndefinedBehaviorSanitizer over all targets. The
# deterministic fuzz-lite test then runs under sanitizers in `ctest`.
option(AVIARY_SANITIZE "Build with ASan + UBSan" OFF)
if(AVIARY_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=address,undefined)
endif()
option(AVIARY_SANITIZE_THREAD "Build with ThreadSanitizer (exclusive with AVIARY_SANITIZE)" OFF)
if(AVIARY_SANITIZE_THREAD)
  add_compile_options(-fsanitize=thread -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=thread)
endif()

# Optional libFuzzer targets (needs a libFuzzer-capable clang, e.g. LLVM clang).
option(AVIARY_BUILD_FUZZERS "Build libFuzzer targets" OFF)

# Build the C ABI as a STATIC archive. In this mode cipherbird_c is not linked;
# its symbols are resolved when the final program links, and only the header is
# needed. scripts/build_static_archive.sh merges both into one archive.
option(AVIARY_STATIC "Build aviary_c as a STATIC archive" OFF)

# Cross builds want the library alone unless they ask for the tests, which then
# run on a device or an emulator. A static aviary_c has none.
if(CMAKE_CROSSCOMPILING)
  set(_aviary_tests_default OFF)
else()
  set(_aviary_tests_default ON)
endif()
option(AVIARY_BUILD_TESTS "Build the test suite + tools" ${_aviary_tests_default})
if(AVIARY_STATIC)
  set(AVIARY_BUILD_TESTS OFF CACHE BOOL "" FORCE)
endif()
# Distribution builds (tests off) default to link time optimization and dead
# section elimination so the shipped engines carry only what the C ABI reaches.
# Host builds with the test suite keep LTO off: every test links the core and
# would repeat the whole program optimization.
if(AVIARY_BUILD_TESTS)
  set(_aviary_lto_default OFF)
else()
  set(_aviary_lto_default ON)
endif()
option(AVIARY_LTO "Link time optimization for the core and the C ABI library" ${_aviary_lto_default})
option(AVIARY_GC_SECTIONS "Compile with function and data sections and let the linker drop unreferenced ones (Linux, Android, Windows)" ON)
# Engines that ship inside a phone app are built for size. The hashing and
# signature code comes from CipherBird's archives and keeps its own flags, so
# ledger and consensus throughput does not change.
if((ANDROID OR CMAKE_SYSTEM_NAME STREQUAL "iOS") AND NOT AVIARY_BUILD_TESTS)
  set(_aviary_size_default ON)
else()
  set(_aviary_size_default OFF)
endif()
option(AVIARY_OPTIMIZE_SIZE "Compile the engine for size" ${_aviary_size_default})
if(AVIARY_OPTIMIZE_SIZE)
  add_compile_options(-Os)
endif()
if(AVIARY_GC_SECTIONS AND (CMAKE_SYSTEM_NAME STREQUAL "Linux" OR CMAKE_SYSTEM_NAME STREQUAL "Android" OR MINGW))
  set(_aviary_gc ON)
else()
  set(_aviary_gc OFF)
endif()
# A static archive must hold machine code: LTO would leave LLVM bitcode in it,
# which xcodebuild and app linkers of other toolchains refuse.
if(AVIARY_LTO AND NOT AVIARY_STATIC AND NOT AVIARY_SANITIZE AND NOT AVIARY_SANITIZE_THREAD AND NOT AVIARY_BUILD_FUZZERS)
  include(CheckIPOSupported)
  check_ipo_supported(RESULT _aviary_ipo OUTPUT _aviary_ipo_msg LANGUAGES CXX)
  if(_aviary_ipo)
    message(STATUS "aviary: link time optimization ON")
  else()
    message(STATUS "aviary: link time optimization unavailable: ${_aviary_ipo_msg}")
  endif()
else()
  set(_aviary_ipo OFF)
endif()

# -----------------------------------------------------------------------------
# Locate the prebuilt cipherbird_c C ABI.
# Decision (ARCHITECTURE section 3): link cipherbird's self-contained C ABI, not its
# header-only C++ API - decouples our build from cipherbird's transitive deps.
# Override the checkout location with -DCIPHERBIRD_ROOT=<path> if not a sibling.
# -----------------------------------------------------------------------------
#
# By default a desktop build needs no checkout: it links CipherBird's released
# static archive, downloaded and checked against cmake/cipherbird_pin.cmake
# (see cmake/cipherbird_release.cmake). Naming a checkout, a header directory or
# a library selects those instead.
if(CMAKE_CROSSCOMPILING OR CIPHERBIRD_ROOT OR CIPHERBIRD_C_LIBRARY OR CIPHERBIRD_C_INCLUDE_DIR)
  set(_aviary_release_default OFF)
else()
  set(_aviary_release_default ON)
endif()
option(AVIARY_CIPHERBIRD_RELEASE "Link the pinned CipherBird release archive"
  ${_aviary_release_default})
set(CIPHERBIRD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../cryptolib"
    CACHE PATH "Path to the cipherbird checkout")
if(AVIARY_CIPHERBIRD_RELEASE)
  include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/cipherbird_release.cmake")
endif()

find_path(CIPHERBIRD_C_INCLUDE_DIR
  NAMES cipherbird_c.h
  HINTS "${CIPHERBIRD_ROOT}/bridge"
  NO_DEFAULT_PATH)

if(NOT CIPHERBIRD_C_INCLUDE_DIR)
  message(FATAL_ERROR "cipherbird_c.h not found - set -DCIPHERBIRD_ROOT=<path>.")
endif()
message(STATUS "aviary: cipherbird_c header  = ${CIPHERBIRD_C_INCLUDE_DIR}")

# The cipherbird BINARY is only needed when we actually link it (the host SHARED
# build, or an Android .so). For a STATIC archive its symbols resolve at app
# link, so the library is optional. Pass -DCIPHERBIRD_C_LIBRARY=<path> to override
# (e.g. point at the Android libcipherbird_c.so).
if(NOT AVIARY_STATIC)
  if(NOT CIPHERBIRD_C_LIBRARY)
    find_library(CIPHERBIRD_C_LIBRARY
      NAMES cipherbird_c
      HINTS
        "${CIPHERBIRD_ROOT}/build/selfcontained"
        "${CIPHERBIRD_ROOT}/build/release"
        "${CIPHERBIRD_ROOT}/build"
      NO_DEFAULT_PATH)
  endif()
  if(NOT CIPHERBIRD_C_LIBRARY)
    message(FATAL_ERROR "cipherbird_c library not found - build it or pass -DCIPHERBIRD_C_LIBRARY=<path>.")
  endif()
  list(GET CIPHERBIRD_C_LIBRARY 0 _cipherbird_first)
  get_filename_component(CIPHERBIRD_C_LIBDIR "${_cipherbird_first}" DIRECTORY)
  message(STATUS "aviary: cipherbird_c library = ${CIPHERBIRD_C_LIBRARY}")
endif()
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/cipherbird_revision.cmake")

# -- Core static library ------------------------------------------------------
add_library(aviary_core STATIC
  src/version.cpp
  src/crypto/hash.cpp
  src/crypto/signatures.cpp
  src/crypto/bbs.cpp
  src/crypto/opaque.cpp
  src/crypto/channels.cpp
  src/crypto/keyring.cpp
  src/crypto/custody_signing.cpp
  src/crypto/threshold.cpp
  src/codec/codec.cpp
  src/core/merkle.cpp
  src/core/types.cpp
  src/state/account_state.cpp
  src/state/utxo_state.cpp
  src/state/record_state.cpp
  src/state/state_serialize.cpp
  src/core/ledger.cpp
  src/core/signature_cache.cpp
  src/core/genesis.cpp
  src/core/assurance.cpp
  src/core/chain_blueprint.cpp
  src/core/subchain.cpp
  src/core/dynamic_subchain.cpp
  src/core/block_store.cpp
  src/core/fork_choice.cpp
  src/storage/file_store.cpp
  src/storage/kvstore.cpp
  src/consensus/commit_verifier.cpp
  src/consensus/consensus.cpp
  src/consensus/bft_engine.cpp
  src/consensus/round_state.cpp
  src/consensus/round_driver.cpp
  src/consensus/pow_engine.cpp
  src/consensus/pos_engine.cpp
  src/consensus/vrf_pos.cpp
  src/consensus/credential_gate.cpp
  src/p2p/mempool.cpp
  src/p2p/admission.cpp
  src/p2p/admission_socket.cpp
  src/p2p/sealed_mempool.cpp
  src/p2p/gossip.cpp
  src/p2p/peer_book.cpp
  src/p2p/armored.cpp
  src/p2p/networked_node.cpp
  src/p2p/tcp_transport.cpp
  src/p2p/secure_session.cpp
  src/p2p/noise_session.cpp
  src/p2p/wire.cpp
  src/observability/metrics.cpp
  src/observability/event_log.cpp
  src/observability/log.cpp
  src/client/light_client.cpp
  src/client/proofs.cpp
  src/interop/rlp.cpp
  src/interop/evm.cpp
  src/interop/abi.cpp
  src/interop/json.cpp
  src/interop/rpc.cpp
  src/interop/eth_client.cpp
  src/interop/encoding.cpp
  src/interop/solana.cpp
  src/interop/bitcoin.cpp
  src/interop/bridge.cpp
  src/node/profiled_validator.cpp
  src/node/chain_assembler.cpp
  src/node/foreign_engine.cpp
  src/node/subchain_relay.cpp
  src/node/chain_snapshot.cpp
  src/node/chain_tree.cpp
  src/node/remote_guard.cpp
  src/node/demo_node.cpp)
target_compile_definitions(aviary_core PRIVATE AVIARY_VERSION_STRING="${PROJECT_VERSION}"
  AVIARY_CIPHERBIRD_REVISION="${AVIARY_CIPHERBIRD_REVISION}")
# Windows builds use MinGW-w64, the toolchain CipherBird's Windows archive is
# built with: Winsock for the TCP transport, the CipherBird header without
# dllimport (the archive is linked in), and Windows 10 APIs (WSAPoll).
if(WIN32)
  target_compile_definitions(aviary_core PUBLIC CIPHERBIRD_STATIC _WIN32_WINNT=0x0A00
    WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(aviary_core PUBLIC ws2_32)
endif()
target_include_directories(aviary_core
  PUBLIC  "${CMAKE_CURRENT_SOURCE_DIR}/include"
  PRIVATE "${CIPHERBIRD_C_INCLUDE_DIR}")
set_target_properties(aviary_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(NOT AVIARY_STATIC)
  target_link_libraries(aviary_core PRIVATE ${CIPHERBIRD_C_LIBRARY})
endif()

# The TCP transport reactor drives one node per thread; the multi-validator test
# spawns them with std::thread. Link the platform thread library publicly so
# tests inherit it.
find_package(Threads REQUIRED)
target_link_libraries(aviary_core PUBLIC Threads::Threads)
if(_aviary_ipo)
  set_target_properties(aviary_core PROPERTIES INTERPROCEDURAL_OPTIMIZATION ON)
endif()
if(_aviary_gc)
  target_compile_options(aviary_core PRIVATE -ffunction-sections -fdata-sections)
endif()

# -- C ABI library: SHARED on host (loaded by bindings), STATIC for XCFramework -
set(_aviary_bridge
  bridge/src/chain.cpp
  bridge/src/chain_tree.cpp
  bridge/src/core.cpp
  bridge/src/credentials.cpp
  bridge/src/custody.cpp
  bridge/src/foreign.cpp
  bridge/src/interop.cpp
  bridge/src/light_client.cpp
  bridge/src/links.cpp
  bridge/src/network.cpp
  bridge/src/node.cpp
  bridge/src/persistence.cpp
  bridge/src/records.cpp
  bridge/src/sealed.cpp
  bridge/src/subchains.cpp
  bridge/src/subchains_v2.cpp
  bridge/src/threshold.cpp
)
if(AVIARY_STATIC)
  add_library(aviary_c STATIC ${_aviary_bridge})
  target_compile_definitions(aviary_c PUBLIC AVIARY_STATIC)
else()
  add_library(aviary_c SHARED ${_aviary_bridge})
  target_compile_definitions(aviary_c PRIVATE AVIARY_BUILD_SHARED)
  set_target_properties(aviary_c PROPERTIES BUILD_RPATH "${CIPHERBIRD_C_LIBDIR}")
  # The engine exports the aviary_* functions and nothing else, so its private
  # copy of CipherBird and that library's dependencies never meet another copy
  # in the same process. On ELF this also lets the linker resolve their
  # relocations locally, which a shared object otherwise refuses for objects
  # that were not built position independent.
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR CMAKE_SYSTEM_NAME STREQUAL "Android" OR MINGW)
    target_link_options(aviary_c PRIVATE -Wl,--exclude-libs,ALL)
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR CMAKE_SYSTEM_NAME STREQUAL "Android")
    set(_aviary_exports "${CMAKE_CURRENT_SOURCE_DIR}/cmake/aviary_exports.map")
    target_link_options(aviary_c PRIVATE "-Wl,--version-script=${_aviary_exports}")
    set_property(TARGET aviary_c APPEND PROPERTY LINK_DEPENDS "${_aviary_exports}")
  elseif(APPLE)
    target_link_options(aviary_c PRIVATE -Wl,-dead_strip "-Wl,-exported_symbol,_aviary_*")
  endif()
  # aviary_c.dll, the name the Dart loader and the build hook expect, with the
  # GCC runtime, libstdc++ and winpthread linked in so the DLL needs only
  # system DLLs.
  if(MINGW)
    set_target_properties(aviary_c PROPERTIES PREFIX "")
    target_link_options(aviary_c PRIVATE -static -static-libgcc -static-libstdc++)
  endif()
  if(_aviary_gc)
    target_compile_options(aviary_c PRIVATE -ffunction-sections -fdata-sections)
    target_link_options(aviary_c PRIVATE -Wl,--gc-sections)
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Android")
    # Packed relocations and the GNU symbol hash load on every Android this
    # library supports (API 23 and later) and save 0.3 MB.
    target_link_options(aviary_c PRIVATE -Wl,--icf=all -Wl,-O2
      -Wl,--pack-dyn-relocs=android -Wl,--hash-style=gnu)
  endif()
endif()
if(_aviary_ipo)
  set_target_properties(aviary_c PROPERTIES INTERPROCEDURAL_OPTIMIZATION ON)
endif()
target_include_directories(aviary_c
  PUBLIC  "${CMAKE_CURRENT_SOURCE_DIR}/bridge"
  PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(aviary_c PRIVATE aviary_core)

if(NOT AVIARY_BUILD_TESTS)
  return()  # cross / static builds only need the library
endif()

# -- Golden-vector generator (not a test; documents how vectors are derived) --
add_executable(print_vectors tools/print_vectors.cpp)
target_link_libraries(print_vectors PRIVATE aviary_core)
set_target_properties(print_vectors PROPERTIES BUILD_RPATH "${CIPHERBIRD_C_LIBDIR}")

# -- State-commitment micro-benchmark (not a test; documents the P1 win) ------
add_executable(bench_state tools/bench_state.cpp)
target_link_libraries(bench_state PRIVATE aviary_core)
set_target_properties(bench_state PROPERTIES BUILD_RPATH "${CIPHERBIRD_C_LIBDIR}")

# End to end engine throughput for the README's performance table.
add_executable(bench_engine tools/bench_engine.cpp)
target_link_libraries(bench_engine PRIVATE aviary_core)
set_target_properties(bench_engine PROPERTIES BUILD_RPATH "${CIPHERBIRD_C_LIBDIR}")

# Plain and encrypted paths through the C ABI only, so the same file runs
# against any shipped libaviary_c (see scripts/android/bench_paths.sh).
add_executable(bench_paths tools/bench_paths.cpp)
target_link_libraries(bench_paths PRIVATE aviary_c)
target_include_directories(bench_paths PRIVATE bridge)

# Generator for vectors/subchain_v2_vectors.txt, through the C ABI only.
if(NOT AVIARY_STATIC)
  add_executable(print_subchain_vectors tools/print_subchain_vectors.cpp)
  target_link_libraries(print_subchain_vectors PRIVATE aviary_c)
  target_include_directories(print_subchain_vectors PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  set_target_properties(print_subchain_vectors PROPERTIES BUILD_RPATH "${CIPHERBIRD_C_LIBDIR};${CMAKE_CURRENT_BINARY_DIR}")
endif()

# -- Tests (zero-dependency runner, matching cipherbird's convention) ----------
enable_testing()

# One executable per test file; each links the core and is registered with ctest.
function(aviary_add_test name source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE aviary_core)
  target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  set_target_properties(${name} PROPERTIES BUILD_RPATH "${CIPHERBIRD_C_LIBDIR}")
  add_test(NAME ${name} COMMAND ${name})
endfunction()

aviary_add_test(test_smoke tests/test_smoke.cpp)
aviary_add_test(test_registry_threads tests/test_registry_threads.cpp)
aviary_add_test(test_signature_rejection tests/test_signature_rejection.cpp)
aviary_add_test(test_stored_data tests/test_stored_data.cpp)
aviary_add_test(test_consensus_limits tests/test_consensus_limits.cpp)
aviary_add_test(test_frame_buffer tests/test_frame_buffer.cpp)
target_include_directories(test_frame_buffer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
aviary_add_test(test_codec tests/test_codec.cpp)
aviary_add_test(test_merkle tests/test_merkle.cpp)
aviary_add_test(test_signature_cache tests/test_signature_cache.cpp)
aviary_add_test(test_types tests/test_types.cpp)
aviary_add_test(test_ledger tests/test_ledger.cpp)
aviary_add_test(test_utxo tests/test_utxo.cpp)
aviary_add_test(test_record_state tests/test_record_state.cpp)
# The C ABI itself, through the shared library every binding loads.
if(NOT AVIARY_STATIC)
  add_executable(test_c_abi_extras tests/test_c_abi_extras.cpp)
  target_link_libraries(test_c_abi_extras PRIVATE aviary_c)
  target_include_directories(test_c_abi_extras PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
  set_target_properties(test_c_abi_extras PROPERTIES BUILD_RPATH "${CIPHERBIRD_C_LIBDIR};${CMAKE_CURRENT_BINARY_DIR}")
  add_test(NAME test_c_abi_extras COMMAND test_c_abi_extras)
  function(aviary_add_c_abi_test name source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE aviary_c)
    target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    set_target_properties(${name} PROPERTIES BUILD_RPATH "${CIPHERBIRD_C_LIBDIR};${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME ${name} COMMAND ${name})
  endfunction()
  aviary_add_c_abi_test(test_c_abi_guards tests/test_c_abi_guards.cpp)
  aviary_add_c_abi_test(test_c_abi_errors tests/test_c_abi_errors.cpp)
  aviary_add_c_abi_test(test_c_abi_persistence tests/test_c_abi_persistence.cpp)
  aviary_add_c_abi_test(test_c_abi_dynamic tests/test_c_abi_dynamic.cpp)
  aviary_add_c_abi_test(test_subchain_vectors tests/test_subchain_vectors.cpp)
  target_compile_definitions(test_subchain_vectors PRIVATE AVIARY_VECTORS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/vectors")
endif()
aviary_add_test(test_codec_fuzz tests/test_codec_fuzz.cpp)
aviary_add_test(test_bls tests/test_bls.cpp)
aviary_add_test(test_consensus tests/test_consensus.cpp)
aviary_add_test(test_bft tests/test_bft.cpp)
aviary_add_test(test_mempool tests/test_mempool.cpp)
aviary_add_test(test_secure_session tests/test_secure_session.cpp)
aviary_add_test(test_noise_session tests/test_noise_session.cpp)
aviary_add_test(test_wire tests/test_wire.cpp)
aviary_add_test(test_p2p_integration tests/test_p2p_integration.cpp)
aviary_add_test(test_observability tests/test_observability.cpp)
aviary_add_test(test_observability_integration tests/test_observability_integration.cpp)
aviary_add_test(test_verification tests/test_verification.cpp)
aviary_add_test(test_interop_crypto tests/test_interop_crypto.cpp)
aviary_add_test(test_rlp tests/test_rlp.cpp)
aviary_add_test(test_evm tests/test_evm.cpp)
aviary_add_test(test_abi tests/test_abi.cpp)
aviary_add_test(test_eth_rpc tests/test_eth_rpc.cpp)
aviary_add_test(test_encoding tests/test_encoding.cpp)
aviary_add_test(test_solana tests/test_solana.cpp)
aviary_add_test(test_bitcoin tests/test_bitcoin.cpp)
aviary_add_test(test_bridge tests/test_bridge.cpp)
aviary_add_test(test_demo_node tests/test_demo_node.cpp)
aviary_add_test(test_hybrid_sig tests/test_hybrid_sig.cpp)
aviary_add_test(test_state_incremental tests/test_state_incremental.cpp)
aviary_add_test(test_committed_map tests/test_committed_map.cpp)
aviary_add_test(test_reused_work tests/test_reused_work.cpp)
aviary_add_test(test_consensus_hardening tests/test_consensus_hardening.cpp)
aviary_add_test(test_keyring tests/test_keyring.cpp)
aviary_add_test(test_round_state tests/test_round_state.cpp)
aviary_add_test(test_round_driver tests/test_round_driver.cpp)
aviary_add_test(test_genesis tests/test_genesis.cpp)
aviary_add_test(test_receipts tests/test_receipts.cpp)
aviary_add_test(test_snapshot tests/test_snapshot.cpp)
aviary_add_test(test_block_store tests/test_block_store.cpp)
aviary_add_test(test_utxo_multisig tests/test_utxo_multisig.cpp)
aviary_add_test(test_storage tests/test_storage.cpp)
aviary_add_test(test_pow tests/test_pow.cpp)
aviary_add_test(test_pos tests/test_pos.cpp)
aviary_add_test(test_fork_choice tests/test_fork_choice.cpp)
aviary_add_test(test_gossip tests/test_gossip.cpp)
aviary_add_test(test_kvstore tests/test_kvstore.cpp)
aviary_add_test(test_networked_node tests/test_networked_node.cpp)
aviary_add_test(test_tcp_transport tests/test_tcp_transport.cpp)
aviary_add_test(test_byzantine tests/test_byzantine.cpp)
aviary_add_test(test_peer_book tests/test_peer_book.cpp)
aviary_add_test(test_threshold tests/test_threshold.cpp)
aviary_add_test(test_vrf_pos tests/test_vrf_pos.cpp)
aviary_add_test(test_armored tests/test_armored.cpp)
aviary_add_test(test_portable tests/test_portable.cpp)
aviary_add_test(test_assurance tests/test_assurance.cpp)
aviary_add_test(test_sealed_mempool tests/test_sealed_mempool.cpp)
aviary_add_test(test_profiled_validator tests/test_profiled_validator.cpp)
aviary_add_test(test_chain_blueprint tests/test_chain_blueprint.cpp)
aviary_add_test(test_subchains tests/test_subchains.cpp)
aviary_add_test(test_validator_rotation tests/test_validator_rotation.cpp)
aviary_add_test(test_light_client_skip tests/test_light_client_skip.cpp)
aviary_add_test(test_chain_tree tests/test_chain_tree.cpp)
aviary_add_test(test_chain_snapshot tests/test_chain_snapshot.cpp)
aviary_add_test(test_archive_certificates tests/test_archive_certificates.cpp)
aviary_add_test(test_dynamic_subchains tests/test_dynamic_subchains.cpp)
aviary_add_test(test_subchain_scale tests/test_subchain_scale.cpp)
aviary_add_test(test_remote_guard tests/test_remote_guard.cpp)
aviary_add_test(test_bbs tests/test_bbs.cpp)
aviary_add_test(test_bbs_pseudonym tests/test_bbs_pseudonym.cpp)
aviary_add_test(test_credential_gate tests/test_credential_gate.cpp)
aviary_add_test(test_credential_gate_pseudonym tests/test_credential_gate_pseudonym.cpp)
aviary_add_test(test_admission tests/test_admission.cpp)
aviary_add_test(test_admission_socket tests/test_admission_socket.cpp)

option(AVIARY_FUZZER_STANDALONE "Build the fuzz targets with a file driver instead of libFuzzer" OFF)
if(AVIARY_BUILD_FUZZERS)
  function(aviary_add_fuzzer name source)
    if(AVIARY_FUZZER_STANDALONE)
      add_executable(${name} ${source} fuzz/standalone_main.cpp)
    else()
      add_executable(${name} ${source})
      target_compile_options(${name} PRIVATE -fsanitize=fuzzer)
      target_link_options(${name} PRIVATE -fsanitize=fuzzer)
    endif()
    target_link_libraries(${name} PRIVATE ${ARGN} aviary_core)
    target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/bridge")
    set_target_properties(${name} PROPERTIES BUILD_RPATH "${CIPHERBIRD_C_LIBDIR}")
  endfunction()
  aviary_add_fuzzer(fuzz_codec fuzz/fuzz_codec.cpp)
  aviary_add_fuzzer(fuzz_restore fuzz/fuzz_restore.cpp)
  aviary_add_fuzzer(fuzz_c_abi fuzz/fuzz_c_abi.cpp aviary_c)
  aviary_add_fuzzer(fuzz_peering fuzz/fuzz_peering.cpp aviary_c)
endif()
