#include <cstdlib>
#include <cstring>
#include <exception>
#include <new>
#include <stdexcept>
#include <string>

#include "abi.hpp"
#include "aviary/consensus.hpp"
#include "aviary/crypto.hpp"
#include "aviary/node/demo_node.hpp"
#include "aviary/proofs.hpp"
#include "aviary/secret.hpp"
#include "aviary/types.hpp"
#include "aviary/version.hpp"

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

using namespace aviary::abi;

namespace {

/// Plain memory, so a thread needs no cleanup for it when it ends.
struct Failure {
  AviaryStatus status = AVIARY_OK;
  char message[256] = "";
};
thread_local Failure last_failure;

}  // namespace

namespace aviary::abi {

void clear_failure() noexcept {
  last_failure.status = AVIARY_OK;
  last_failure.message[0] = '\0';
}

void record_failure(AviaryStatus status, const char* message) noexcept {
  last_failure.status = status;
  std::strncpy(last_failure.message, message, sizeof last_failure.message - 1);
}

void record_exception() noexcept {
  try {
    throw;
  } catch (const node::GenesisSealedError& e) {
    record_failure(AVIARY_ERR_GENESIS_SEALED, e.what());
  } catch (const codec::CodecError& e) {
    record_failure(AVIARY_ERR_BAD_INPUT, e.what());
  } catch (const std::invalid_argument& e) {
    record_failure(AVIARY_ERR_BAD_INPUT, e.what());
  } catch (const std::out_of_range& e) {
    record_failure(AVIARY_ERR_NOT_FOUND, e.what());
  } catch (const std::bad_alloc&) {
    record_failure(AVIARY_ERR_NO_MEMORY, "out of memory");
  } catch (const std::exception& e) {
    record_failure(AVIARY_ERR, e.what());
  } catch (...) {
    record_failure(AVIARY_ERR, "unknown error");
  }
}

}  // namespace aviary::abi

AviaryStatus aviary_last_status(void) { return last_failure.status; }
const char* aviary_last_error(void) { return last_failure.message; }

int aviary_init(void) {
  return value_call<int>(1, [&]() -> int {
    aviary::init();
    return 0;
  });
}

const char* aviary_version(void) {
  return value_call<const char*>("", [&]() -> const char* {
    // Static storage so the returned pointer outlives the call.
    static const std::string v = aviary::version();
    return v.c_str();
  });
}

const char* aviary_crypto_backend_version(void) {
  return value_call<const char*>("", [&]() -> const char* {
    static const std::string v = aviary::crypto_backend_version();
    return v.c_str();
  });
}

size_t aviary_library_path(char* out, size_t cap) {
  if (!out || cap == 0) return 0;
#if defined(_WIN32)
  HMODULE mod = nullptr;
  if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCSTR>(&aviary_library_path), &mod)) {
    return 0;
  }
  const DWORD n = GetModuleFileNameA(mod, out, static_cast<DWORD>(cap));
  if (n == 0 || n >= cap) return 0;
  return n;
#else
  Dl_info info{};
  if (!dladdr(reinterpret_cast<void*>(&aviary_library_path), &info) || !info.dli_fname) return 0;
  const size_t n = std::strlen(info.dli_fname);
  if (n >= cap) return 0;
  std::memcpy(out, info.dli_fname, n);
  return n;
#endif
}

AviaryBufferResult aviary_hash(const uint8_t* msg, size_t len) {
  return buffer_call([&] {
    const aviary::crypto::ByteView v = cbv(msg, len);
    return bytes_result(hash_bytes(aviary::crypto::blake3_256(v.data(), v.size())));
  });
}

AviaryBufferResult aviary_txid(uint8_t version, uint64_t chain_id,
                                           const uint8_t* body, size_t body_len,
                                           const uint8_t* author, size_t author_len,
                                           const uint8_t* signature, size_t sig_len) {
  return buffer_call([&] {
    aviary::Transaction tx;
    tx.version = version;
    tx.chain_id = chain_id;
    tx.body = owned(body, body_len);
    tx.author = owned(author, author_len);
    tx.signature = owned(signature, sig_len);
    return bytes_result(hash_bytes(tx.txid()));
  });
}

AviaryBufferResult aviary_header_hash(
    uint8_t version, uint64_t chain_id, uint64_t height,
    const uint8_t* parent_hash, uint64_t timestamp,
    const uint8_t* tx_root, const uint8_t* state_root,
    const uint8_t* consensus_data, size_t consensus_len) {
  return buffer_call([&] {
    aviary::BlockHeader h;
    h.version = version;
    h.chain_id = chain_id;
    h.height = height;
    h.timestamp = timestamp;
    h.parent_hash = to_hash32(parent_hash);
    h.tx_root = to_hash32(tx_root);
    h.state_root = to_hash32(state_root);
    h.consensus_data = owned(consensus_data, consensus_len);
    return bytes_result(hash_bytes(h.hash()));
  });
}

int aviary_verify_state_proof(const uint8_t* state_root, const uint8_t* proof,
                                    size_t proof_len) {
  return value_call<int>(0, [&]() -> int {
    auto p = aviary::StateProof::decode_all(cbv(proof, proof_len));
    return aviary::verify_state_proof(to_hash32(state_root), p) ? 1 : 0;
  });
}

int aviary_verify_tx_inclusion(const uint8_t* tx_root, const uint8_t* proof,
                                     size_t proof_len) {
  return value_call<int>(0, [&]() -> int {
    auto p = aviary::TxInclusionProof::decode_all(cbv(proof, proof_len));
    return aviary::verify_tx_inclusion(to_hash32(tx_root), p) ? 1 : 0;
  });
}

int aviary_verify_commit(uint64_t chain_id, const uint8_t* validator_set,
                               size_t vset_len, const uint8_t* cert, size_t cert_len) {
  return value_call<int>(0, [&]() -> int {
    auto vset = aviary::consensus::ValidatorSet::decode_all(cbv(validator_set, vset_len));
    auto c = aviary::consensus::CommitCertificate::decode_all(cbv(cert, cert_len));
    return aviary::consensus::verify_commit(chain_id, vset, c).ok ? 1 : 0;
  });
}

void aviary_buffer_free(AviaryBuffer* buf) {
  if (buf != nullptr && buf->data != nullptr) {
    aviary::wipe_memory(buf->data, buf->len);
    std::free(buf->data);
    buf->data = nullptr;
    buf->len = 0;
  }
}

void aviary_str_free(char* str) { std::free(str); }
