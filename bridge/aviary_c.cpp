#include "aviary_c.h"

#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "aviary/consensus.hpp"
#include "aviary/crypto.hpp"
#include "aviary/interop/bitcoin.hpp"
#include "aviary/interop/abi.hpp"
#include "aviary/interop/evm.hpp"
#include "aviary/interop/solana.hpp"
#include "aviary/keyring.hpp"
#include "aviary/assurance.hpp"
#include "aviary/chain_assembler.hpp"
#include "aviary/chain_blueprint.hpp"
#include "aviary/foreign_engine.hpp"
#include "aviary/account_state.hpp"
#include "aviary/record_state.hpp"
#include "aviary/admission.hpp"
#include "aviary/noise_session.hpp"
#include "aviary/peer_book.hpp"
#include "aviary/bft_engine.hpp"
#include "aviary/subchain.hpp"
#include "aviary/dynamic_subchain.hpp"
#include "aviary/subchain_relay.hpp"
#include "aviary/light_client.hpp"
#include "aviary/chain_tree.hpp"
#include "aviary/chain_snapshot.hpp"
#include "aviary/block_store.hpp"
#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#include "aviary/custody_signing.hpp"
#include "aviary/observability/event_log.hpp"
#include "aviary/observability/events.hpp"
#include "aviary/observability/metrics.hpp"
#include "aviary/networked_node.hpp"
#include "aviary/secret.hpp"
#include "aviary/secure_session.hpp"
#include "aviary/genesis.hpp"
#include "aviary/pos_engine.hpp"
#include "aviary/pow_engine.hpp"
#include "aviary/vrf_pos.hpp"
#include "aviary/credential_gate.hpp"
#include "aviary/node/demo_node.hpp"
#include "aviary/proofs.hpp"
#include "aviary/sealed_mempool.hpp"
#include "aviary/threshold.hpp"
#include "aviary/codec.hpp"
#include "aviary/types.hpp"
#include "aviary/version.hpp"

namespace {

/// Duplicates [text] into a malloc'd C string (the caller frees it with
/// aviary_str_free). Returns nullptr when out of memory.
char* dup_cstr(const char* text) noexcept {
  const std::size_t size = std::strlen(text) + 1;
  char* p = static_cast<char*>(std::malloc(size));
  if (p != nullptr) std::memcpy(p, text, size);
  return p;
}

AviaryBufferResult error_result(const char* message) noexcept {
  return AviaryBufferResult{{nullptr, 0}, dup_cstr(message)};
}
AviaryBufferResult error_result(const std::string& message) noexcept { return error_result(message.c_str()); }

/// Runs [body] and turns every exception into an error result: nothing may
/// unwind into a C caller.
template <class Body>
AviaryBufferResult buffer_call(Body&& body) noexcept {
  try {
    return body();
  } catch (const std::exception& e) {
    return error_result(e.what());
  } catch (...) {
    return error_result("unknown error");
  }
}

/// Runs [body] and returns [fallback] if it throws.
template <class T, class Body>
T value_call(T fallback, Body&& body) noexcept {
  try {
    return body();
  } catch (...) {
    return fallback;
  }
}

/// Runs [body] and swallows what it throws.
template <class Body>
void void_call(Body&& body) noexcept {
  try {
    body();
  } catch (...) {
  }
}

/// Copies raw bytes into a malloc'd buffer result.
AviaryBufferResult bytes_result(const std::uint8_t* data, std::size_t len) {
  auto* out = static_cast<std::uint8_t*>(std::malloc(len == 0 ? 1 : len));
  if (out == nullptr) return error_result("out of memory");
  if (len != 0) std::memcpy(out, data, len);
  return AviaryBufferResult{{out, len}, nullptr};
}
AviaryBufferResult bytes_result(const std::vector<std::uint8_t>& b) {
  return bytes_result(b.data(), b.size());
}
/// As bytes_result, wiping the source once copied.
AviaryBufferResult secret_result(std::vector<std::uint8_t> b) {
  const aviary::WipeGuard wipe(b);
  return bytes_result(b.data(), b.size());
}
AviaryBufferResult string_result(const std::string& s) {
  return bytes_result(reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
}

/// Throws when a pointer the call needs is missing.
void require(bool present, const char* what) {
  if (!present) throw std::invalid_argument(what);
}

/// The caller's 32 bytes at [p], which must not be null.
aviary::crypto::Hash to_hash32(const std::uint8_t* p) {
  require(p != nullptr, "null 32-byte value");
  aviary::crypto::Hash h{};
  std::memcpy(h.data(), p, 32);
  return h;
}

/// The caller's [n] bytes at [p] without copying; null only when [n] is 0.
aviary::crypto::ByteView cbv(const std::uint8_t* p, std::size_t n) {
  require(p != nullptr || n == 0, "null data");
  return aviary::crypto::ByteView(p, n);
}

/// A copy of the caller's [n] bytes at [p]; null only when [n] is 0.
aviary::crypto::Bytes owned(const std::uint8_t* p, std::size_t n) {
  const aviary::crypto::ByteView v = cbv(p, n);
  return aviary::crypto::Bytes(v.begin(), v.end());
}

std::vector<std::uint8_t> hash_bytes(const aviary::crypto::Hash& h) { return {h.begin(), h.end()}; }

/// The object behind [handle], which must not be null.
template <class T>
T* object(void* handle) {
  require(handle != nullptr, "null handle");
  return static_cast<T*>(handle);
}

/// The C ABI reports amounts in 64 bits: larger balances read as the maximum.
std::uint64_t saturated(aviary::codec::u128 amount) {
  constexpr std::uint64_t kMax = std::numeric_limits<std::uint64_t>::max();
  return amount > kMax ? kMax : static_cast<std::uint64_t>(amount);
}

aviary::node::DemoNode* as_node(AviaryNode n) {
  return object<aviary::node::DemoNode>(n);
}

aviary::custody::KeyStore* as_ks(AviaryKeyStore k) {
  return object<aviary::custody::KeyStore>(k);
}

// Pack a {public_key, secret} pair as the self-describing account blob
// [pub_len:4 BE][public][secret] - the same layout new_account_hybrid emits.
AviaryBufferResult account_blob(const aviary::crypto::Bytes& pub,
                                      const aviary::crypto::Bytes& sec) {
  std::vector<std::uint8_t> out;
  const std::uint32_t pl = static_cast<std::uint32_t>(pub.size());
  out.push_back(static_cast<std::uint8_t>((pl >> 24) & 0xFF));
  out.push_back(static_cast<std::uint8_t>((pl >> 16) & 0xFF));
  out.push_back(static_cast<std::uint8_t>((pl >> 8) & 0xFF));
  out.push_back(static_cast<std::uint8_t>(pl & 0xFF));
  out.insert(out.end(), pub.begin(), pub.end());
  out.insert(out.end(), sec.begin(), sec.end());
  return secret_result(std::move(out));
}

namespace cg = aviary::consensus;

cg::CredentialGate* as_gate(AviaryCredentialGate g) {
  return object<cg::CredentialGate>(g);
}

// Credential blob = [sig_len:4][sig]([attr_count:4]([attr_len:4][attr])x).
// Holder-secret (carries member_secret + hidden attributes).
std::vector<std::uint8_t> encode_credential(const cg::Credential& c) {
  aviary::codec::CodecWriter w;
  w.write_bytes(cbv(c.signature.data(), c.signature.size()));
  w.write_list(c.attrs,
               [](aviary::codec::CodecWriter& ww, const aviary::crypto::Bytes& a) {
                 ww.write_bytes(cbv(a.data(), a.size()));
               });
  return w.take();
}
cg::Credential decode_credential(const std::uint8_t* p, std::size_t n) {
  aviary::codec::CodecReader r(cbv(p, n));
  cg::Credential c;
  c.signature = r.read_bytes();
  c.attrs = r.read_list<aviary::crypto::Bytes>(
      [](aviary::codec::CodecReader& rr) { return rr.read_bytes(); });
  r.assert_fully_consumed();
  return c;
}

// -- Option B blob (de)serialisers ------------------------------------------
using CW = aviary::codec::CodecWriter;
using CR = aviary::codec::CodecReader;

// membership-commit = [commitment][nym_seed][secret_prover_blind]
std::vector<std::uint8_t> encode_membership_commit(const cg::MembershipCommitment& m) {
  CW w;
  w.write_bytes(cbv(m.commitment.data(), m.commitment.size()));
  w.write_bytes(cbv(m.nym_seed.data(), m.nym_seed.size()));
  w.write_bytes(cbv(m.secret_prover_blind.data(), m.secret_prover_blind.size()));
  return w.take();
}
cg::MembershipCommitment decode_membership_commit(const std::uint8_t* p, std::size_t n) {
  CR r(cbv(p, n));
  cg::MembershipCommitment m;
  m.commitment = r.read_bytes();
  m.nym_seed = r.read_bytes();
  m.secret_prover_blind = r.read_bytes();
  r.assert_fully_consumed();
  return m;
}

// blind-issuance = [sig][entropy][tier u8][not_after u64][issuer_epoch u32]
std::vector<std::uint8_t> encode_blind_issuance(const cg::BlindIssuance& b) {
  CW w;
  w.write_bytes(cbv(b.signature.data(), b.signature.size()));
  w.write_bytes(cbv(b.entropy.data(), b.entropy.size()));
  w.write_u8(b.tier);
  w.write_u64(b.not_after);
  w.write_u32(b.issuer_epoch);
  return w.take();
}
cg::BlindIssuance decode_blind_issuance(const std::uint8_t* p, std::size_t n) {
  CR r(cbv(p, n));
  cg::BlindIssuance b;
  b.signature = r.read_bytes();
  b.entropy = r.read_bytes();
  b.tier = r.read_u8();
  b.not_after = r.read_u64();
  b.issuer_epoch = r.read_u32();
  r.assert_fully_consumed();
  return b;
}

// pseudonymous credential = [sig][tier u8][not_after u64][issuer_epoch u32][nym_secrets...][spb]
std::vector<std::uint8_t> encode_pseudonymous_credential(const cg::PseudonymousCredential& c) {
  CW w;
  w.write_bytes(cbv(c.signature.data(), c.signature.size()));
  w.write_u8(c.tier);
  w.write_u64(c.not_after);
  w.write_u32(c.issuer_epoch);
  w.write_list(c.nym_secrets, [](CW& ww, const aviary::crypto::Bytes& s) {
    ww.write_bytes(cbv(s.data(), s.size()));
  });
  w.write_bytes(cbv(c.secret_prover_blind.data(), c.secret_prover_blind.size()));
  return w.take();
}
cg::PseudonymousCredential decode_pseudonymous_credential(const std::uint8_t* p, std::size_t n) {
  CR r(cbv(p, n));
  cg::PseudonymousCredential c;
  c.signature = r.read_bytes();
  c.tier = r.read_u8();
  c.not_after = r.read_u64();
  c.issuer_epoch = r.read_u32();
  c.nym_secrets = r.read_list<aviary::crypto::Bytes>([](CR& rr) { return rr.read_bytes(); });
  c.secret_prover_blind = r.read_bytes();
  r.assert_fully_consumed();
  return c;
}


// The chain handle: the assembled chain plus what this validator needs to
// certify its own BFT blocks (its index + BLS key).
struct ChainBox {
  aviary::node::AssembledChain chain;
  std::uint32_t me;
  aviary::crypto::KeyPair key;
  aviary::observe::EventBus bus;
  aviary::observe::MetricsRegistry metrics;
  std::unique_ptr<aviary::observe::JsonEventLog> log;
  std::vector<aviary::Transaction> pending;
  std::unique_ptr<aviary::StateMachine> staged;
  aviary::crypto::Hash genesis_hash{};
  std::optional<aviary::BlockStore> archive;
  ChainBox(aviary::node::AssembledChain c, std::uint32_t m, aviary::crypto::KeyPair k, aviary::crypto::Hash g)
      : chain(std::move(c)), me(m), key(std::move(k)), log(std::make_unique<aviary::observe::JsonEventLog>(bus)),
        genesis_hash(g) {}
  aviary::StateMachine& staged_state() {
    if (!staged) staged = chain.engine->ledger().state().clone();
    return *staged;
  }
  /// Adds [tx] to the pending queue if it is valid on top of it; otherwise
  /// returns why it is not.
  aviary::ValidationResult stage(aviary::Transaction tx) {
    aviary::StateMachine& next = staged_state();
    const aviary::ValidationResult verdict = next.validate(tx);
    if (!verdict.ok) return verdict;
    next.apply(tx);
    pending.push_back(std::move(tx));
    return verdict;
  }
  /// After [b]: keeps the pending transactions that are still valid, in order,
  /// and drops those the block settled or made impossible.
  void restage(const aviary::Block& b) {
    std::set<aviary::crypto::Hash> settled;
    if (chain.engine->tip().hash() == b.header.hash())
      for (const aviary::Transaction& tx : b.transactions) settled.insert(tx.txid());
    std::vector<aviary::Transaction> waiting = std::exchange(pending, {});
    staged.reset();
    std::uint64_t left = waiting.size();
    for (aviary::Transaction& tx : waiting) {
      const aviary::crypto::Hash id = tx.txid();
      if (settled.contains(id) || !stage(std::move(tx)).ok) bus.publish(aviary::observe::TxRemoved{id, --left});
    }
    metrics.gauge("aviary_mempool_size", "pending transactions").set(static_cast<std::int64_t>(pending.size()));
  }
  /// Stores a finalized block for later lookups. The block stands even when
  /// this fails, so a failure is counted instead of reported as a rejection.
  void keep(const aviary::Block& b, aviary::crypto::ByteView justification) {
    if (!archive) return;
    try {
      archive->put(b, aviary::consensus::CommitCertificate::decode_all(justification));
    } catch (...) {
      metrics.counter("aviary_archive_failures_total", "finalized blocks the archive could not store").inc();
    }
  }
  void report(const aviary::Block& b, bool applied) {
    if (applied) {
      restage(b);
      bus.publish(aviary::observe::BlockFinalized{b.header.height, b.header.hash(), b.header.state_root, b.transactions.size()});
      metrics.gauge("aviary_chain_height", "current finalized height").set(static_cast<std::int64_t>(b.header.height));
      metrics.counter("aviary_blocks_finalized_total", "blocks finalized").inc();
      metrics.counter("aviary_transactions_total", "transactions applied").inc(b.transactions.size());
      return;
    }
    bus.publish(aviary::observe::BlockRejected{b.header.height, b.header.hash()});
    metrics.counter("aviary_blocks_rejected_total", "blocks refused").inc();
  }
};
ChainBox* as_box(AviaryChain c) { return object<ChainBox>(c); }
aviary::node::AssembledChain* as_chain(AviaryChain c) { return &as_box(c)->chain; }
// [count u32]([len u32][bytes])x -> the items.
std::vector<aviary::crypto::Bytes> decode_blob_list(aviary::codec::ByteView v) {
  aviary::codec::CodecReader r(v);
  auto items = r.read_list<aviary::crypto::Bytes>([](aviary::codec::CodecReader& rr) { return rr.read_bytes(); });
  r.assert_fully_consumed();
  return items;
}
std::vector<aviary::Anchor> decode_anchors(aviary::codec::ByteView v) {
  std::vector<aviary::Anchor> out;
  for (const auto& b : decode_blob_list(v)) out.push_back(aviary::Anchor::decode_all(cbv(b.data(), b.size())));
  return out;
}
// [count u32]([len u32][id])x
std::vector<std::uint8_t> encode_ids(const std::vector<std::string>& ids) {
  aviary::codec::CodecWriter w;
  w.write_list(ids, [](aviary::codec::CodecWriter& ww, const std::string& id) {
    ww.write_bytes(cbv(reinterpret_cast<const std::uint8_t*>(id.data()), id.size()));
  });
  return w.take();
}
}  // namespace

extern "C" {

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

// -- Demo node -----------------------------------------------------------------

AviaryNode aviary_node_new(uint64_t chain_id) {
  return value_call<AviaryNode>(nullptr, [&]() -> AviaryNode {
    return new aviary::node::DemoNode(chain_id);
  });
}

void aviary_node_free(AviaryNode node) { delete static_cast<aviary::node::DemoNode*>(node); }

AviaryBufferResult aviary_node_new_account(AviaryNode node) {
  return buffer_call([&] {
    auto kp = as_node(node)->new_account();  // secret 64, public 32
    return secret_result(std::move(kp.secret_key));
  });
}

AviaryBufferResult aviary_account_address(const uint8_t* public_key, size_t pk_len) {
  return buffer_call([&] {
    auto h = aviary::crypto::address_of(cbv(public_key, pk_len));
    return bytes_result(h.data(), h.size());
  });
}

int aviary_node_credit(AviaryNode node, const uint8_t* address, uint64_t amount) {
  try {
    as_node(node)->credit(to_hash32(address), static_cast<aviary::codec::u128>(amount));
    return AVIARY_OK;
  } catch (const aviary::node::GenesisSealedError&) {
    return AVIARY_ERR_GENESIS_SEALED;
  } catch (...) {
    return AVIARY_ERR;
  }
}

AviaryBufferResult aviary_node_submit_transfer(
    AviaryNode node, const uint8_t* secret, size_t sk_len,
    const uint8_t* to_address, uint64_t amount, uint64_t nonce) {
  return buffer_call([&] {
    auto txid = as_node(node)->submit_transfer(
        cbv(secret, sk_len), to_hash32(to_address),
        static_cast<aviary::codec::u128>(amount), nonce);
    return bytes_result(txid.data(), txid.size());
  });
}

AviaryBufferResult aviary_node_submit_transfer_fee(
    AviaryNode node, const uint8_t* secret, size_t sk_len,
    const uint8_t* to_address, uint64_t amount, uint64_t nonce, uint64_t fee) {
  return buffer_call([&] {
    auto txid = as_node(node)->submit_transfer_fee(
        cbv(secret, sk_len), to_hash32(to_address),
        static_cast<aviary::codec::u128>(amount), nonce,
        static_cast<aviary::codec::u128>(fee));
    return bytes_result(txid.data(), txid.size());
  });
}

AviaryBufferResult aviary_node_new_account_hybrid(AviaryNode node) {
  return buffer_call([&] {
    auto kp = as_node(node)->new_account_hybrid();
    const aviary::WipeGuard wipe_secret(kp.secret_key);
    return account_blob(kp.public_key, kp.secret_key);
  });
}

AviaryBufferResult aviary_node_submit_transfer_hybrid(
    AviaryNode node, const uint8_t* secret, size_t sk_len,
    const uint8_t* public_key, size_t pk_len,
    const uint8_t* to_address, uint64_t amount, uint64_t nonce) {
  return buffer_call([&] {
    auto txid = as_node(node)->submit_transfer_hybrid(
        cbv(secret, sk_len),
        cbv(public_key, pk_len), to_hash32(to_address),
        static_cast<aviary::codec::u128>(amount), nonce);
    return bytes_result(txid.data(), txid.size());
  });
}

int aviary_node_produce_block(AviaryNode node, uint64_t timestamp, uint64_t* out_height) {
  return value_call<int>(1, [&]() -> int {
    uint64_t h = as_node(node)->produce_block(timestamp);
    if (out_height) *out_height = h;
    return 0;
  });
}

uint64_t aviary_node_height(AviaryNode node) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return as_node(node)->height();
  });
}
uint64_t aviary_node_balance(AviaryNode node, const uint8_t* address) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return saturated(as_node(node)->balance(to_hash32(address)));
  });
}
uint64_t aviary_node_nonce(AviaryNode node, const uint8_t* address) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return as_node(node)->nonce(to_hash32(address));
  });
}
uint64_t aviary_node_next_nonce(AviaryNode node, const uint8_t* address) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    if (!node || !address) return 0;
    return as_node(node)->next_nonce(to_hash32(address));
  });
}
uint64_t aviary_node_mempool_size(AviaryNode node) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return as_node(node)->mempool_size();
  });
}

AviaryBufferResult aviary_node_state_root(AviaryNode node) {
  return buffer_call([&] {
    auto h = as_node(node)->state_root();
    return bytes_result(h.data(), h.size());
  });
}
AviaryBufferResult aviary_node_drain_events(AviaryNode node) {
  return buffer_call([&] {
    return string_result(as_node(node)->drain_events_json());
  });
}
AviaryBufferResult aviary_node_submit_tx(AviaryNode node, const uint8_t* tx, size_t tx_len) {
  return buffer_call([&] {
    if (!node || !tx) return error_result("null node or transaction");
    const aviary::crypto::Hash id = as_node(node)->submit_encoded(cbv(tx, tx_len));
    return bytes_result(id.data(), id.size());
  });
}
AviaryBufferResult aviary_node_submit_transfer_keystore(AviaryNode node, AviaryKeyStore ks,
                                                        const uint8_t* from, const uint8_t* to,
                                                        uint64_t amount, uint64_t nonce, uint64_t fee) {
  return buffer_call([&] {
    if (!node || !ks || !from || !to) return error_result("null node, keystore or address");
    aviary::Transaction tx = aviary::custody::sign_transfer(
        *as_ks(ks), to_hash32(from), to_hash32(to), static_cast<aviary::codec::u128>(amount), nonce,
        static_cast<aviary::codec::u128>(fee), as_node(node)->chain_id());
    const aviary::crypto::Hash id = as_node(node)->submit(tx);
    return bytes_result(id.data(), id.size());
  });
}
AviaryBufferResult aviary_node_snapshot(AviaryNode node) {
  return buffer_call([&] {
    return bytes_result(as_node(node)->snapshot());
  });
}
AviaryNode aviary_node_restore(const uint8_t* blob, size_t len) {
  return value_call<AviaryNode>(nullptr, [&]() -> AviaryNode {
    if (!blob) return nullptr;
    return aviary::node::DemoNode::restore(cbv(blob, len)).release();
  });
}
AviaryNode aviary_node_restore_replay(const uint8_t* blob, size_t len) {
  return value_call<AviaryNode>(nullptr, [&]() -> AviaryNode {
    if (!blob) return nullptr;
    return aviary::node::DemoNode::restore(cbv(blob, len), true).release();
  });
}
AviaryBufferResult aviary_node_block_at(AviaryNode node, uint64_t height) {
  return buffer_call([&] {
    return bytes_result(as_node(node)->block_at(height).encode());
  });
}
void aviary_node_set_event_hook(AviaryNode node, AviaryEventFn fn, void* ctx) {
  void_call([&] {
    if (!node) return;
    if (!fn) {
      as_node(node)->set_event_hook(nullptr);
      return;
    }
    as_node(node)->set_event_hook(
        [fn, ctx](const std::string& json) { fn(ctx, json.data(), json.size()); });
  });
}
AviaryBufferResult aviary_node_metrics(AviaryNode node) {
  return buffer_call([&] {
    return string_result(as_node(node)->metrics_text());
  });
}
AviaryBufferResult aviary_node_prove_account(AviaryNode node, const uint8_t* address) {
  return buffer_call([&] {
    return bytes_result(as_node(node)->prove_account(to_hash32(address)).encode());
  });
}

// -- Custodial key store -------------------------------------------------------

AviaryKeyStore aviary_keystore_new(const char* passphrase) {
  return value_call<AviaryKeyStore>(nullptr, [&]() -> AviaryKeyStore {
    return new aviary::custody::KeyStore(
        aviary::custody::KeyStore::create_with_passphrase(passphrase ? passphrase : ""));
  });
}

int aviary_keystore_add_account(AviaryKeyStore ks, const uint8_t* public_key,
                                      size_t pk_len, const uint8_t* secret, size_t sk_len,
                                      uint8_t* out_address) {
  return value_call<int>(1, [&]() -> int {
    aviary::crypto::Hash addr = as_ks(ks)->add_account(
        cbv(public_key, pk_len),
        cbv(secret, sk_len));
    if (out_address != nullptr) std::memcpy(out_address, addr.data(), 32);
    return 0;
  });
}

AviaryBufferResult aviary_keystore_reveal(AviaryKeyStore ks,
                                                      const uint8_t* address) {
  return buffer_call([&] {
    return secret_result(as_ks(ks)->reveal_secret(to_hash32(address)));
  });
}

AviaryBufferResult aviary_keystore_public_key(AviaryKeyStore ks, const uint8_t* address) {
  return buffer_call([&] {
    if (!ks || !address) return error_result("null keystore or address");
    const aviary::Bytes pk = as_ks(ks)->public_key(to_hash32(address));
    if (pk.empty()) return error_result("keystore: unknown account");
    return bytes_result(pk);
  });
}
int aviary_keystore_has(AviaryKeyStore ks, const uint8_t* address) {
  return value_call<int>(0, [&]() -> int {
    return ks && address && as_ks(ks)->has(to_hash32(address)) ? 1 : 0;
  });
}
AviaryBufferResult aviary_keystore_addresses(AviaryKeyStore ks) {
  return buffer_call([&] {
    if (!ks) return error_result("null keystore");
    aviary::codec::CodecWriter w;
    w.write_list(as_ks(ks)->addresses(), [](aviary::codec::CodecWriter& ww, const aviary::crypto::Hash& h) {
      ww.write_bytes(cbv(h.data(), h.size()));
    });
    return bytes_result(w.take());
  });
}
void aviary_keystore_lock(AviaryKeyStore ks) {
  void_call([&] {
    if (ks) as_ks(ks)->lock();
  });
}
AviaryBufferResult aviary_keystore_sign_transfer(AviaryKeyStore ks, uint64_t chain_id,
                                                 const uint8_t* from, const uint8_t* to,
                                                 uint64_t amount, uint64_t nonce, uint64_t fee) {
  return buffer_call([&] {
    if (!ks || !from || !to) return error_result("null keystore or address");
    return bytes_result(aviary::custody::sign_transfer(*as_ks(ks), to_hash32(from), to_hash32(to),
                                                       static_cast<aviary::codec::u128>(amount), nonce,
                                                       static_cast<aviary::codec::u128>(fee), chain_id).encode());
  });
}

AviaryBufferResult aviary_keystore_serialise(AviaryKeyStore ks) {
  return buffer_call([&] {
    return bytes_result(as_ks(ks)->serialise());
  });
}

AviaryKeyStore aviary_keystore_load(const uint8_t* blob, size_t len) {
  return value_call<AviaryKeyStore>(nullptr, [&]() -> AviaryKeyStore {
    return new aviary::custody::KeyStore(
        aviary::custody::KeyStore::load(cbv(blob, len)));
  });
}

int aviary_keystore_unlock(AviaryKeyStore ks, const char* passphrase) {
  return value_call<int>(1, [&]() -> int {
    as_ks(ks)->unlock_with_passphrase(passphrase ? passphrase : "");
    return 0;
  });
}

int aviary_keystore_unlocked(AviaryKeyStore ks) {
  return value_call<int>(0, [&]() -> int {
    return as_ks(ks)->unlocked() ? 1 : 0;
  });
}

void aviary_keystore_free(AviaryKeyStore ks) { delete static_cast<aviary::custody::KeyStore*>(ks); }

// -- Portable account export (tiered encrypted backup) -------------------------

AviaryBufferResult aviary_hybrid_kem_keygen(void) {
  return buffer_call([&] {
    auto kp = aviary::crypto::hybrid_kem_keygen();
    const aviary::WipeGuard wipe_secret(kp.secret_key);
    return account_blob(kp.public_key, kp.secret_key);
  });
}

AviaryBufferResult aviary_portable_seal_passphrase(
    const uint8_t* public_key, size_t pk_len, const uint8_t* secret, size_t sk_len,
    const char* passphrase, uint64_t ops, size_t mem) {
  return buffer_call([&] {
    aviary::custody::PortableAccount acct{
        owned(public_key, pk_len),
        owned(secret, sk_len)};
    const aviary::WipeGuard wipe_secret(acct.secret);
    return bytes_result(acct.seal_passphrase(passphrase ? passphrase : "", ops, mem));
  });
}

AviaryBufferResult aviary_portable_open_passphrase(
    const uint8_t* envelope, size_t env_len, const char* passphrase) {
  return buffer_call([&] {
    auto a = aviary::custody::PortableAccount::open_passphrase(cbv(envelope, env_len),
                                                                    passphrase ? passphrase : "");
    const aviary::WipeGuard wipe_secret(a.secret);
    return account_blob(a.public_key, a.secret);
  });
}

AviaryBufferResult aviary_portable_seal_to(
    const uint8_t* public_key, size_t pk_len, const uint8_t* secret, size_t sk_len,
    const uint8_t* recipient_kem_public, size_t rk_len) {
  return buffer_call([&] {
    aviary::custody::PortableAccount acct{
        owned(public_key, pk_len),
        owned(secret, sk_len)};
    const aviary::WipeGuard wipe_secret(acct.secret);
    return bytes_result(acct.seal_to(cbv(recipient_kem_public, rk_len)));
  });
}

AviaryBufferResult aviary_portable_open_to(
    const uint8_t* envelope, size_t env_len, const uint8_t* recipient_kem_secret, size_t rk_len) {
  return buffer_call([&] {
    auto a = aviary::custody::PortableAccount::open_to(cbv(envelope, env_len),
                                                            cbv(recipient_kem_secret, rk_len));
    const aviary::WipeGuard wipe_secret(a.secret);
    return account_blob(a.public_key, a.secret);
  });
}

AviaryBufferResult aviary_portable_seal_signed_to(
    const uint8_t* public_key, size_t pk_len, const uint8_t* secret, size_t sk_len,
    const uint8_t* recipient_kem_public, size_t rk_len,
    const uint8_t* sender_sig_secret, size_t ss_len) {
  return buffer_call([&] {
    aviary::custody::PortableAccount acct{
        owned(public_key, pk_len),
        owned(secret, sk_len)};
    const aviary::WipeGuard wipe_secret(acct.secret);
    return bytes_result(acct.seal_signed_to(cbv(recipient_kem_public, rk_len),
                                            cbv(sender_sig_secret, ss_len)));
  });
}

AviaryBufferResult aviary_portable_open_signed_from(
    const uint8_t* envelope, size_t env_len, const uint8_t* recipient_kem_secret, size_t rk_len,
    const uint8_t* sender_sig_public, size_t sp_len) {
  return buffer_call([&] {
    auto a = aviary::custody::PortableAccount::open_signed_from(
        cbv(envelope, env_len), cbv(recipient_kem_secret, rk_len), cbv(sender_sig_public, sp_len));
    const aviary::WipeGuard wipe_secret(a.secret);
    return account_blob(a.public_key, a.secret);
  });
}

// -- Threshold accounts (FROST t-of-n) -----------------------------------------

namespace {
namespace th = aviary::custody;

void put_u16(std::vector<std::uint8_t>& v, std::uint16_t x) {
  v.push_back(static_cast<std::uint8_t>(x >> 8));
  v.push_back(static_cast<std::uint8_t>(x & 0xFF));
}
void put_u32(std::vector<std::uint8_t>& v, std::uint32_t x) {
  v.push_back(static_cast<std::uint8_t>((x >> 24) & 0xFF));
  v.push_back(static_cast<std::uint8_t>((x >> 16) & 0xFF));
  v.push_back(static_cast<std::uint8_t>((x >> 8) & 0xFF));
  v.push_back(static_cast<std::uint8_t>(x & 0xFF));
}
std::uint16_t rd_u16(const std::uint8_t* p) {
  return static_cast<std::uint16_t>((p[0] << 8) | p[1]);
}

th::SigningCeremony* as_ceremony(AviaryCeremony c) {
  return object<th::SigningCeremony>(c);
}
}  // namespace

AviaryBufferResult aviary_threshold_create(uint16_t n, uint16_t t) {
  return buffer_call([&] {
    std::vector<th::ShareCard> cards = th::ThresholdAccount::create(n, t);
    std::vector<std::uint8_t> out;
    put_u16(out, static_cast<std::uint16_t>(cards.size()));
    for (auto& card : cards) {
      aviary::crypto::Bytes enc = card.encode();
      const aviary::WipeGuard wipe_card(card.secret_share);
      const aviary::WipeGuard wipe_encoded(enc);
      put_u32(out, static_cast<std::uint32_t>(enc.size()));
      out.insert(out.end(), enc.begin(), enc.end());
    }
    return bytes_result(out);
  });
}

AviaryBufferResult aviary_threshold_share_info(const uint8_t* card, size_t card_len) {
  return buffer_call([&] {
    th::ShareCard c = th::ShareCard::decode(cbv(card, card_len));
    const aviary::WipeGuard wipe_share(c.secret_share);
    std::vector<std::uint8_t> out;
    put_u16(out, c.index);
    out.insert(out.end(), c.group_public_key.begin(), c.group_public_key.end());
    out.insert(out.end(), c.public_share.begin(), c.public_share.end());
    return bytes_result(out);
  });
}

AviaryBufferResult aviary_threshold_share_seal(const uint8_t* card, size_t card_len,
                                                           const char* passphrase, uint64_t ops,
                                                           size_t mem) {
  return buffer_call([&] {
    th::ShareCard c = th::ShareCard::decode(cbv(card, card_len));
    const aviary::WipeGuard wipe_share(c.secret_share);
    return bytes_result(c.seal(passphrase ? passphrase : "", ops, mem));
  });
}

AviaryBufferResult aviary_threshold_share_unseal(const uint8_t* envelope, size_t env_len,
                                                             const char* passphrase) {
  return buffer_call([&] {
    th::ShareCard c = th::ShareCard::unseal(cbv(envelope, env_len), passphrase ? passphrase : "");
    const aviary::WipeGuard wipe_share(c.secret_share);
    return secret_result(c.encode());
  });
}

AviaryBufferResult aviary_threshold_commit(const uint8_t* card, size_t card_len) {
  return buffer_call([&] {
    th::ShareCard c = th::ShareCard::decode(cbv(card, card_len));
    const aviary::WipeGuard wipe_share(c.secret_share);
    auto [nonces, commitment] = th::SigningCeremony::commit(c);
    const aviary::WipeGuard wipe_hiding(nonces.hiding);
    const aviary::WipeGuard wipe_binding(nonces.binding);
    std::vector<std::uint8_t> out;
    out.insert(out.end(), nonces.hiding.begin(), nonces.hiding.end());   // [0..32)
    out.insert(out.end(), nonces.binding.begin(), nonces.binding.end()); // [32..64)
    put_u16(out, commitment.id);                                         // commitment: [64..66)
    out.insert(out.end(), commitment.hiding.begin(), commitment.hiding.end());
    out.insert(out.end(), commitment.binding.begin(), commitment.binding.end());
    return secret_result(std::move(out));
  });
}

AviaryCeremony aviary_threshold_ceremony_new(const uint8_t* group_pk32,
                                                         const uint8_t* message, size_t msg_len,
                                                         const uint8_t* commitments,
                                                         size_t commits_len) {
  return value_call<AviaryCeremony>(nullptr, [&]() -> AviaryCeremony {
    require(commitments != nullptr || commits_len == 0, "null commitments");
    if (commits_len % 66 != 0) return nullptr;  // each commitment is id(2)+32+32
    std::vector<th::SigningCeremony::Commitment> roster;
    for (size_t off = 0; off + 66 <= commits_len; off += 66) {
      th::SigningCeremony::Commitment cm;
      cm.id = rd_u16(commitments + off);
      cm.hiding = owned(commitments + off + 2, 32);
      cm.binding = owned(commitments + off + 34, 32);
      roster.push_back(std::move(cm));
    }
    return new th::SigningCeremony(owned(group_pk32, 32),
                                   owned(message, msg_len),
                                   std::move(roster));
  });
}

void aviary_threshold_ceremony_free(AviaryCeremony c) { delete static_cast<th::SigningCeremony*>(c); }

AviaryBufferResult aviary_threshold_sign(AviaryCeremony c, const uint8_t* card,
                                                     size_t card_len, const uint8_t* nonces64) {
  return buffer_call([&] {
    th::ShareCard share = th::ShareCard::decode(cbv(card, card_len));
    const aviary::WipeGuard wipe_share(share.secret_share);
    require(nonces64 != nullptr, "null nonces");
    th::SigningCeremony::Nonces nonces{owned(nonces64, 32),
                                       owned(nonces64 + 32, 32)};
    const aviary::WipeGuard wipe_hiding(nonces.hiding);
    const aviary::WipeGuard wipe_binding(nonces.binding);
    return bytes_result(as_ceremony(c)->sign(share, nonces));
  });
}

int aviary_threshold_verify_share(AviaryCeremony c, uint16_t id, const uint8_t* public32,
                                        const uint8_t* sig_share32) {
  return value_call<int>(0, [&]() -> int {
    return as_ceremony(c)->verify_share(id, owned(public32, 32),
                                        owned(sig_share32, 32))
               ? 1
               : 0;
  });
}

AviaryBufferResult aviary_threshold_aggregate(AviaryCeremony c,
                                                          const uint16_t* ids,
                                                          const uint8_t* sig_shares, size_t count) {
  return buffer_call([&] {
    require((ids != nullptr && sig_shares != nullptr) || count == 0, "null signature shares");
    th::SigningCeremony* cer = as_ceremony(c);
    // Reorder the caller's (id -> share) pairs into the ceremony's roster order,
    // which is what SigningCeremony::aggregate expects.
    std::vector<aviary::crypto::Bytes> ordered;
    for (const auto& cm : cer->roster()) {
      bool found = false;
      for (size_t i = 0; i < count; ++i) {
        if (ids[i] == cm.id) {
          ordered.emplace_back(sig_shares + i * 32, sig_shares + i * 32 + 32);
          found = true;
          break;
        }
      }
      if (!found) return error_result("threshold: missing signature share for a roster participant");
    }
    return bytes_result(cer->aggregate(ordered));
  });
}

// -- AssuranceProfile ----------------------------------------------------------

AviaryBufferResult aviary_assurance_describe(uint16_t level) {
  return buffer_call([&] {
    aviary::AssuranceProfile p = [level]() {
      switch (level) {
        case 1: return aviary::AssuranceProfile::standard();
        case 2: return aviary::AssuranceProfile::hardened();
        case 3: return aviary::AssuranceProfile::fortress();
        default: throw std::runtime_error("assurance: unknown profile level");
      }
    }();
    std::vector<std::uint8_t> out;
    out.push_back(p.transport() == aviary::AssuranceProfile::Transport::kRatcheted ? 1 : 0);
    out.push_back(p.consensus() == aviary::AssuranceProfile::Consensus::kVrf ? 1 : 0);
    out.push_back(p.threshold_custody() ? 1 : 0);
    out.push_back(p.sealed_mempool() ? 1 : 0);
    const auto algos = p.required_sig_algos();
    out.push_back(static_cast<std::uint8_t>(algos.size()));
    out.insert(out.end(), algos.begin(), algos.end());
    return bytes_result(out);
  });
}

// -- Transaction encoding ------------------------------------------------------

AviaryBufferResult aviary_tx_encode(uint8_t version, uint64_t chain_id, uint8_t sig_algo,
                                                uint64_t fee, const uint8_t* body, size_t body_len,
                                                const uint8_t* author, size_t author_len,
                                                const uint8_t* signature, size_t sig_len) {
  return buffer_call([&] {
    aviary::Transaction tx;
    tx.version = version;
    tx.chain_id = chain_id;
    tx.sig_algo = sig_algo;
    tx.fee = static_cast<aviary::codec::u128>(fee);
    tx.body = owned(body, body_len);
    tx.author = owned(author, author_len);
    tx.signature = owned(signature, sig_len);
    return bytes_result(tx.encode());
  });
}

// -- SealedMempool -------------------------------------------------------------

namespace {
aviary::p2p::SealedMempool* as_pool(AviarySealedMempool m) {
  return object<aviary::p2p::SealedMempool>(m);
}
}  // namespace

AviaryBufferResult aviary_sealed_tx_seal(const uint8_t* tx_encoded, size_t tx_len,
                                                     const uint8_t* proposer_kem_public,
                                                     size_t pk_len) {
  return buffer_call([&] {
    aviary::Transaction tx = aviary::Transaction::decode_all(cbv(tx_encoded, tx_len));
    aviary::p2p::SealedTx sealed =
        aviary::p2p::SealedTx::seal(tx, cbv(proposer_kem_public, pk_len));
    return bytes_result(sealed.encode());
  });
}

AviarySealedMempool aviary_sealed_mempool_new(size_t capacity) {
  return value_call<AviarySealedMempool>(nullptr, [&]() -> AviarySealedMempool {
    return new aviary::p2p::SealedMempool(capacity);
  });
}

int aviary_sealed_mempool_add(AviarySealedMempool m, const uint8_t* sealed_tx,
                                    size_t len) {
  return value_call<int>(0, [&]() -> int {
    return as_pool(m)->add(aviary::p2p::SealedTx::decode(cbv(sealed_tx, len))) ? 1 : 0;
  });
}

size_t aviary_sealed_mempool_size(AviarySealedMempool m) {
  return value_call<size_t>(0, [&]() -> size_t {
    return as_pool(m)->size();
  });
}

AviaryBufferResult aviary_sealed_mempool_reveal(AviarySealedMempool m,
                                                            const uint8_t* proposer_kem_secret,
                                                            size_t sk_len, size_t max) {
  return buffer_call([&] {
    std::vector<aviary::Transaction> txs =
        as_pool(m)->reveal(cbv(proposer_kem_secret, sk_len), max);
    std::vector<std::uint8_t> out;
    put_u32(out, static_cast<std::uint32_t>(txs.size()));
    for (const auto& tx : txs) {
      const aviary::crypto::Bytes enc = tx.encode();
      put_u32(out, static_cast<std::uint32_t>(enc.size()));
      out.insert(out.end(), enc.begin(), enc.end());
    }
    return bytes_result(out);
  });
}

void aviary_sealed_mempool_free(AviarySealedMempool m) { delete static_cast<aviary::p2p::SealedMempool*>(m); }

// -- CredentialGate (anonymous membership admission, Option A) ------------------

AviaryBufferResult aviary_bbs_keygen(const uint8_t* key_material, size_t km_len) {
  return buffer_call([&] {
    aviary::crypto::KeyPair kp = aviary::crypto::bbs_keygen(cbv(key_material, km_len));
    const aviary::WipeGuard wipe_secret(kp.secret_key);
    return account_blob(kp.public_key, kp.secret_key);
  });
}

AviaryBufferResult aviary_credential_policy_encode(uint64_t chain_id,
                                                               const uint8_t* issuer_pk,
                                                               size_t pk_len, const uint8_t* header,
                                                               size_t header_len,
                                                               uint32_t attribute_count,
                                                               uint8_t min_tier) {
  return buffer_call([&] {
    cg::CredentialPolicy p;
    p.chain_id = chain_id;
    p.issuer_public_key = owned(issuer_pk, pk_len);
    p.header = owned(header, header_len);
    p.attribute_count = attribute_count;
    p.min_tier = min_tier;
    return bytes_result(p.encode());
  });
}

AviaryBufferResult aviary_credential_policy_hash(const uint8_t* policy,
                                                             size_t policy_len) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    aviary::crypto::Hash h = p.hash();
    return bytes_result(h.data(), h.size());
  });
}

AviaryBufferResult aviary_credential_issue(const uint8_t* policy, size_t policy_len,
                                                       const uint8_t* issuer_sk, size_t sk_len,
                                                       const uint8_t* member_secret, size_t ms_len,
                                                       uint8_t tier, uint64_t not_after,
                                                       uint32_t issuer_epoch) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    cg::Credential c = cg::issue_credential(p, cbv(issuer_sk, sk_len), cbv(member_secret, ms_len),
                                            tier, not_after, issuer_epoch);
    return bytes_result(encode_credential(c));
  });
}

AviaryBufferResult aviary_credential_present(const uint8_t* policy, size_t policy_len,
                                                         const uint8_t* credential, size_t cred_len,
                                                         uint32_t epoch, const char* scope,
                                                         const uint8_t* challenge,
                                                         size_t challenge_len) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    cg::Credential c = decode_credential(credential, cred_len);
    std::vector<std::uint8_t> pres = cg::CredentialGate::present(
        p, c, epoch, scope ? scope : "", cbv(challenge, challenge_len));
    return bytes_result(pres);
  });
}

AviaryCredentialGate aviary_credential_gate_new(const uint8_t* policy,
                                                            size_t policy_len) {
  return value_call<AviaryCredentialGate>(nullptr, [&]() -> AviaryCredentialGate {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    return new cg::CredentialGate(std::move(p));
  });
}

void aviary_credential_gate_revoke_epoch(AviaryCredentialGate g, uint32_t epoch) {
  void_call([&] {
    if (g) as_gate(g)->revoke_issuer_epoch(epoch);
  });
}

int aviary_credential_gate_admit(AviaryCredentialGate g, uint32_t epoch,
                                       const char* scope, const uint8_t* challenge,
                                       size_t challenge_len, const uint8_t* presentation,
                                       size_t presentation_len, uint64_t now) {
  return value_call<int>(0, [&]() -> int {
    if (g == nullptr) return 0;
    return as_gate(g)->admit(epoch, scope ? scope : "", cbv(challenge, challenge_len),
                             cbv(presentation, presentation_len), now)
               ? 1
               : 0;
  });
}

void aviary_credential_gate_free(AviaryCredentialGate g) { delete static_cast<cg::CredentialGate*>(g); }

// -- CredentialGate Option B - pseudonymous ------------------------------------

AviaryBufferResult aviary_credential_policy_encode_ex(uint64_t chain_id,
                                                                  const uint8_t* issuer_pk,
                                                                  size_t pk_len,
                                                                  const uint8_t* header,
                                                                  size_t header_len,
                                                                  uint32_t attribute_count,
                                                                  uint8_t min_tier, uint8_t mode) {
  return buffer_call([&] {
    cg::CredentialPolicy p;
    p.chain_id = chain_id;
    p.issuer_public_key = owned(issuer_pk, pk_len);
    p.header = owned(header, header_len);
    p.attribute_count = attribute_count;
    p.min_tier = min_tier;
    p.mode = static_cast<cg::CredentialMode>(mode);
    return bytes_result(p.encode());
  });
}

AviaryBufferResult aviary_membership_commit(const uint8_t* policy, size_t policy_len,
                                                        const uint8_t* member_secret,
                                                        size_t ms_len) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    return bytes_result(encode_membership_commit(cg::membership_commit(p, cbv(member_secret, ms_len))));
  });
}

AviaryBufferResult aviary_blind_issue(const uint8_t* policy, size_t policy_len,
                                                  const uint8_t* issuer_sk, size_t sk_len,
                                                  const uint8_t* commitment, size_t commitment_len,
                                                  uint8_t tier, uint64_t not_after,
                                                  uint32_t issuer_epoch) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    cg::BlindIssuance b = cg::blind_issue(p, cbv(issuer_sk, sk_len), cbv(commitment, commitment_len),
                                          tier, not_after, issuer_epoch);
    return bytes_result(encode_blind_issuance(b));
  });
}

AviaryBufferResult aviary_finalize_membership(const uint8_t* membership_commit,
                                                          size_t mc_len,
                                                          const uint8_t* blind_issuance,
                                                          size_t bi_len) {
  return buffer_call([&] {
    cg::MembershipCommitment m = decode_membership_commit(membership_commit, mc_len);
    cg::BlindIssuance b = decode_blind_issuance(blind_issuance, bi_len);
    return bytes_result(encode_pseudonymous_credential(cg::finalize_membership(m, b)));
  });
}

AviaryBufferResult aviary_credential_present_pseudonymous(
    const uint8_t* policy, size_t policy_len, const uint8_t* credential, size_t cred_len,
    uint32_t epoch, const char* scope, const uint8_t* challenge, size_t challenge_len) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    cg::PseudonymousCredential c = decode_pseudonymous_credential(credential, cred_len);
    std::vector<std::uint8_t> pres = cg::CredentialGate::present_pseudonymous(
        p, c, epoch, scope ? scope : "", cbv(challenge, challenge_len));
    return bytes_result(pres);
  });
}

AviaryBufferResult aviary_credential_gate_admit_pseudonymous(
    AviaryCredentialGate g, uint32_t epoch, const char* scope, const uint8_t* challenge,
    size_t challenge_len, const uint8_t* presentation, size_t presentation_len, uint64_t now) {
  return buffer_call([&] {
    if (g == nullptr) return error_result("null gate");
    std::optional<aviary::crypto::Bytes> nym =
        as_gate(g)->admit_pseudonymous(epoch, scope ? scope : "", cbv(challenge, challenge_len),
                                       cbv(presentation, presentation_len), now);
    if (!nym) {
        return bytes_result(nullptr, 0);  // reject -> empty buffer (len 0), no error
    }
    return bytes_result(*nym);
  });
}

void aviary_credential_gate_revoke_nym(AviaryCredentialGate g, const uint8_t* nym,
                                             size_t nym_len) {
  void_call([&] {
    if (g) as_gate(g)->revoke_nym(cbv(nym, nym_len));
  });
}

int aviary_credential_gate_note_admission(AviaryCredentialGate g, uint32_t epoch,
                                                const char* scope, const uint8_t* nym,
                                                size_t nym_len) {
  return value_call<int>(0, [&]() -> int {
    if (g == nullptr) return 0;
    return as_gate(g)->note_admission(epoch, scope ? scope : "", cbv(nym, nym_len)) ? 1 : 0;
  });
}


// -- ChainBlueprint + ChainAssembler (composable chains) -----------------------

AviaryBufferResult aviary_bls_keygen(const uint8_t* ikm, size_t ikm_len) {
  return buffer_call([&] {
    aviary::crypto::KeyPair kp = aviary::crypto::bls_keygen_from_ikm(cbv(ikm, ikm_len));
    const aviary::WipeGuard wipe_secret(kp.secret_key);
    return account_blob(kp.public_key, kp.secret_key);
  });
}

AviaryBufferResult aviary_blueprint_encode(const char* consensus_id,
                                                       const char* state_model_id,
                                                       const char* proposer_id,
                                                       const uint8_t* params, size_t params_len) {
  return buffer_call([&] {
    aviary::ChainBlueprint b;
    b.consensus_id = consensus_id ? consensus_id : "";
    b.state_model_id = state_model_id ? state_model_id : "";
    b.proposer_id = proposer_id ? proposer_id : "";
    if (params && params_len) b.component_params = owned(params, params_len);
    return bytes_result(b.encode());
  });
}

AviaryBufferResult aviary_blueprint_hash(const uint8_t* blueprint, size_t blueprint_len) {
  return buffer_call([&] {
    aviary::crypto::Hash h = aviary::ChainBlueprint::decode_all(cbv(blueprint, blueprint_len)).hash();
    return bytes_result(h.data(), h.size());
  });
}

AviaryBufferResult aviary_registry_ids(uint8_t kind) {
  return buffer_call([&] {
    using R = aviary::node::ComponentRegistry;
    switch (kind) {
      case 0: return bytes_result(encode_ids(R::engine_ids()));
      case 1: return bytes_result(encode_ids(R::state_ids()));
      case 2: return bytes_result(encode_ids(R::proposer_ids()));
      default: return error_result("registry: unknown kind (0 engines, 1 states, 2 proposers)");
    }
  });
}

AviaryBufferResult aviary_genesis_build(uint64_t chain_id, uint64_t timestamp,
                                                    uint16_t assurance_level, uint8_t state_model,
                                                    const uint8_t* account_addrs,
                                                    const uint64_t* account_balances,
                                                    size_t account_count,
                                                    const uint8_t* validator_pks,
                                                    const uint64_t* validator_powers,
                                                    size_t validator_count) {
  return buffer_call([&] {
    require((account_addrs != nullptr && account_balances != nullptr) || account_count == 0, "genesis: null accounts");
    require((validator_pks != nullptr && validator_powers != nullptr) || validator_count == 0, "genesis: null validators");
    aviary::GenesisSpec g;
    g.chain_id = chain_id;
    g.timestamp = timestamp;
    if (state_model == 0) g.state_model = aviary::StateModel::kAccount;
    else if (state_model == 1) g.state_model = aviary::StateModel::kUtxo;
    else if (state_model == 2) g.state_model = aviary::StateModel::kRecord;
    else return error_result("genesis: state_model must be 0 (account), 1 (utxo) or 2 (record)");
    for (size_t i = 0; i < account_count; ++i) {
      aviary::crypto::Hash a = to_hash32(account_addrs + 32 * i);
      if (state_model == 0) g.accounts.push_back({a, account_balances[i]});
      else g.utxos.push_back({a, account_balances[i]});
    }
    for (size_t i = 0; i < validator_count; ++i) {
      g.validators.push_back(aviary::consensus::Validator{
          owned(validator_pks + 48 * i, 48),
          validator_powers[i]});
    }
    switch (assurance_level) {
      case 1: aviary::AssuranceProfile::standard().apply_to(g); break;
      case 2: aviary::AssuranceProfile::hardened().apply_to(g); break;
      case 3: aviary::AssuranceProfile::fortress().apply_to(g); break;
      default: return error_result("genesis: assurance_level must be 1, 2 or 3");
    }
    return bytes_result(g.encode());
  });
}

AviaryBufferResult aviary_genesis_commit_blueprint(const uint8_t* genesis,
                                                               size_t genesis_len,
                                                               const uint8_t* blueprint,
                                                               size_t blueprint_len) {
  return buffer_call([&] {
    aviary::GenesisSpec g = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len));
    aviary::ChainBlueprint::decode_all(cbv(blueprint, blueprint_len)).commit_to(g);
    return bytes_result(g.encode());
  });
}

AviaryBufferResult aviary_genesis_hash(const uint8_t* genesis, size_t genesis_len) {
  return buffer_call([&] {
    aviary::crypto::Hash h = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len)).hash();
    return bytes_result(h.data(), h.size());
  });
}

AviaryChain aviary_chain_assemble(const uint8_t* genesis, size_t genesis_len, uint32_t me,
                                              const uint8_t* bls_pub, size_t pub_len,
                                              const uint8_t* bls_sec, size_t sec_len) {
  return value_call<AviaryChain>(nullptr, [&]() -> AviaryChain {
    aviary::GenesisSpec g = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len));
    aviary::crypto::KeyPair key{owned(bls_pub, pub_len),
                                      owned(bls_sec, sec_len)};
    auto chain = aviary::node::ChainAssembler::assemble(g, me, key);
    return new ChainBox(std::move(chain), me, std::move(key), g.hash());
  });
}

uint64_t aviary_chain_height(AviaryChain c) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return c ? as_chain(c)->engine->height() : 0;
  });
}

AviaryBufferResult aviary_chain_blueprint(AviaryChain c) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    return bytes_result(as_chain(c)->blueprint.encode());
  });
}

AviaryBufferResult aviary_chain_propose(AviaryChain c, uint64_t timestamp) {
  if (!c) return error_result("null chain");
  return buffer_call([&] {
    return bytes_result(as_chain(c)->engine->propose(as_box(c)->pending, timestamp).encode());
  });
}

AviaryBufferResult aviary_chain_seal(AviaryChain c, const uint8_t* block,
                                                 size_t block_len) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    aviary::Block b = aviary::Block::decode_all(cbv(block, block_len));
    auto* e = as_chain(c)->engine.get();
    if (auto* pos = dynamic_cast<aviary::consensus::PosEngine*>(e)) return bytes_result(pos->seal(b));
    if (auto* vrf = dynamic_cast<aviary::consensus::VrfPosEngine*>(e)) return bytes_result(vrf->seal(b));
    if (auto* fe = dynamic_cast<aviary::node::ForeignEngine*>(e)) return bytes_result(fe->justify(b));
    return bytes_result(nullptr, 0);  // this engine does not seal
  });
}

AviaryBufferResult aviary_chain_mine(AviaryChain c, const uint8_t* block,
                                                 size_t block_len) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    auto* pow = dynamic_cast<aviary::consensus::PowEngine*>(as_chain(c)->engine.get());
    if (!pow) return error_result("chain: engine is not proof-of-work");
    aviary::Block b = aviary::Block::decode_all(cbv(block, block_len));
    if (!pow->mine(b)) return error_result("chain: no solving nonce found within the bound");
    return bytes_result(b.encode());
  });
}

int aviary_chain_submit(AviaryChain c, const uint8_t* block, size_t block_len,
                              const uint8_t* justification, size_t justification_len) {
  if (!c) return 0;
  return value_call<int>(0, [&]() -> int {
    const aviary::Block b = aviary::Block::decode_all(cbv(block, block_len));
    const aviary::crypto::ByteView proof = cbv(justification, justification_len);
    const bool ok = as_chain(c)->engine->submit(b, proof).ok;
    if (ok) as_box(c)->keep(b, proof);
    void_call([&] { as_box(c)->report(b, ok); });
    return ok ? 1 : 0;
  });
}
AviaryBufferResult aviary_chain_drain_events(AviaryChain c) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    return string_result(as_box(c)->log->drain_json());
  });
}
void aviary_chain_set_event_hook(AviaryChain c, AviaryEventFn fn, void* ctx) {
  void_call([&] {
    if (!c) return;
    if (!fn) { as_box(c)->log->set_hook(nullptr); return; }
    as_box(c)->log->set_hook([fn, ctx](const std::string& json) { fn(ctx, json.data(), json.size()); });
  });
}
AviaryBufferResult aviary_chain_metrics(AviaryChain c) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    as_box(c)->metrics.gauge("aviary_chain_height", "current finalized height")
        .set(static_cast<std::int64_t>(as_chain(c)->engine->height()));
    as_box(c)->log->report(as_box(c)->metrics);
    return string_result(as_box(c)->metrics.prometheus_text());
  });
}

// -- Record model ---------------------------------------------------------------

namespace {
aviary::RecordStateMachine::Write record_write(uint64_t nonce, const uint8_t* key, uint8_t op,
                                               const uint8_t* value, size_t value_len) {
  aviary::RecordStateMachine::Write w;
  w.nonce = nonce;
  w.key = to_hash32(key);
  w.op = op;
  if (value_len) w.value = owned(value, value_len);
  return w;
}
const aviary::RecordStateMachine* as_records(AviaryChain c) {
  return dynamic_cast<const aviary::RecordStateMachine*>(&as_chain(c)->engine->ledger().state());
}
aviary::Bytes record_bytes(const aviary::Hash* key, const aviary::Hash& owner, std::uint64_t version,
                           const aviary::Bytes& value) {
  aviary::codec::CodecWriter w;
  if (key) w.write_fixed_bytes(aviary::codec::ByteView(key->data(), key->size()), 32);
  w.write_fixed_bytes(aviary::codec::ByteView(owner.data(), owner.size()), 32);
  w.write_u64(version);
  w.write_bytes(aviary::codec::ByteView(value.data(), value.size()));
  return w.take();
}
}  // namespace

uint64_t aviary_chain_chain_id(AviaryChain c) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return c ? as_chain(c)->engine->ledger().spec().chain_id : 0;
  });
}

AviaryBufferResult aviary_chain_state_root(AviaryChain c) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    const aviary::Hash r = as_chain(c)->engine->ledger().state().state_root();
    return bytes_result(aviary::Bytes(r.begin(), r.end()));
  });
}

AviaryBufferResult aviary_address_of(const uint8_t* public_key, size_t public_key_len) {
  return buffer_call([&] {
    if (!public_key || public_key_len == 0) return error_result("empty public key");
    const aviary::Hash a = aviary::crypto::address_of(cbv(public_key, public_key_len));
    return bytes_result(aviary::Bytes(a.begin(), a.end()));
  });
}

AviaryBufferResult aviary_record_write_encode(uint64_t nonce, const uint8_t* key, uint8_t op,
                                              const uint8_t* value, size_t value_len) {
  return buffer_call([&] {
    if (!key) return error_result("null key");
    return bytes_result(aviary::RecordStateMachine::encode_write(record_write(nonce, key, op, value, value_len)));
  });
}

AviaryBufferResult aviary_record_tx_sign(uint64_t chain_id, uint64_t nonce, const uint8_t* key, uint8_t op,
                                         const uint8_t* value, size_t value_len, const uint8_t* secret,
                                         size_t secret_len) {
  return buffer_call([&] {
    if (!key || !secret) return error_result("null key or secret");
    if (secret_len != 64) return error_result("ed25519 secret must be 64 bytes (seed || public)");
    aviary::crypto::KeyPair kp;
    kp.secret_key = owned(secret, 64);
    const aviary::WipeGuard wipe_secret(kp.secret_key);
    kp.public_key = owned(secret + 32, 32);
    aviary::Transaction tx;
    tx.version = 1;
    tx.chain_id = chain_id;
    tx.body = aviary::RecordStateMachine::encode_write(record_write(nonce, key, op, value, value_len));
    aviary::sign_transaction(tx, kp);
    return bytes_result(tx.encode());
  });
}

AviaryBufferResult aviary_chain_add_tx(AviaryChain c, const uint8_t* tx, size_t tx_len) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    aviary::Transaction t = aviary::Transaction::decode_all(cbv(tx, tx_len));
    const aviary::Ledger& ledger = as_chain(c)->engine->ledger();
    if (t.chain_id != ledger.spec().chain_id) return error_result("chain: transaction is for another chain");
    if (!ledger.spec().accepts(t.algo())) return error_result("chain: signature scheme not accepted");
    if (!aviary::verify_transaction_signature(t)) return error_result("chain: bad signature");
    const aviary::Hash id = t.txid();
    ChainBox* box = as_box(c);
    const aviary::ValidationResult vr = box->stage(std::move(t));
    if (!vr.ok) return error_result("chain: invalid transaction: " + vr.error);
    box->metrics.gauge("aviary_mempool_size", "pending transactions").set(static_cast<std::int64_t>(box->pending.size()));
    box->bus.publish(aviary::observe::TxAdmitted{id, box->pending.size()});
    return bytes_result(aviary::Bytes(id.begin(), id.end()));
  });
}

uint64_t aviary_chain_pending_count(AviaryChain c) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return c ? static_cast<uint64_t>(as_box(c)->pending.size()) : 0;
  });
}

AviaryBufferResult aviary_chain_record(AviaryChain c, const uint8_t* key) {
  return buffer_call([&] {
    if (!c || !key) return error_result("null chain or key");
    const auto* rs = as_records(c);
    if (!rs) return error_result("chain: not a record-model chain");
    const auto* rec = rs->record(to_hash32(key));
    if (!rec) return error_result("chain: no such record");
    return bytes_result(record_bytes(nullptr, rec->owner, rec->version, rec->value));
  });
}

uint64_t aviary_chain_record_nonce(AviaryChain c, const uint8_t* address) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    if (!c || !address) return 0;
    const auto* rs = as_records(c);
    if (!rs) return 0;
    const auto* srs = as_box(c)->staged
        ? dynamic_cast<const aviary::RecordStateMachine*>(as_box(c)->staged.get()) : nullptr;
    return (srs ? srs : rs)->nonce(to_hash32(address));
  });
}

AviaryBufferResult aviary_chain_prove_record(AviaryChain c, const uint8_t* key) {
  return buffer_call([&] {
    if (!c || !key) return error_result("null chain or key");
    const auto* rs = as_records(c);
    if (!rs) return error_result("chain: not a record-model chain");
    return bytes_result(rs->prove_record(to_hash32(key)).encode());
  });
}

AviaryBufferResult aviary_record_from_proof(const uint8_t* proof, size_t proof_len) {
  return buffer_call([&] {
    const aviary::StateProof p = aviary::StateProof::decode_all(cbv(proof, proof_len));
    if (!p.present) return error_result("proof: absence proof carries no record");
    const auto leaf = aviary::RecordStateMachine::decode_record_leaf(p.leaf_preimage);
    return bytes_result(record_bytes(&leaf.key, leaf.owner, leaf.version, leaf.value));
  });
}

AviaryBufferResult aviary_keystore_sign_record(AviaryKeyStore ks, uint64_t chain_id, const uint8_t* from,
                                               uint64_t nonce, const uint8_t* key, uint8_t op,
                                               const uint8_t* value, size_t value_len) {
  return buffer_call([&] {
    if (!ks || !from || !key) return error_result("null key store, author or key");
    aviary::Bytes v = value_len ? owned(value, value_len) : aviary::Bytes{};
    return bytes_result(aviary::custody::sign_record(*as_ks(ks), to_hash32(from), chain_id, nonce,
                                                     to_hash32(key), op, v).encode());
  });
}

AviaryBufferResult aviary_record_tx_sign_hybrid(uint64_t chain_id, uint64_t nonce, const uint8_t* key,
                                                uint8_t op, const uint8_t* value, size_t value_len,
                                                const uint8_t* public_key, size_t public_len,
                                                const uint8_t* secret, size_t secret_len) {
  return buffer_call([&] {
    if (!key || !public_key || !secret || public_len == 0 || secret_len == 0) return error_result("null key or hybrid key pair");
    aviary::crypto::KeyPair kp{owned(public_key, public_len), owned(secret, secret_len)};
    const aviary::WipeGuard wipe_secret(kp.secret_key);
    aviary::Transaction tx;
    tx.version = 2;
    tx.chain_id = chain_id;
    tx.sig_algo = static_cast<std::uint8_t>(aviary::SigAlgo::kHybridEd25519MlDsa);
    tx.body = aviary::RecordStateMachine::encode_write(record_write(nonce, key, op, value, value_len));
    aviary::sign_transaction(tx, kp);
    return bytes_result(tx.encode());
  });
}

void aviary_chain_free(AviaryChain c) { delete static_cast<ChainBox*>(c); }

// -- Subchains -----------------------------------------------------------------

AviaryBufferResult aviary_genesis_header(const uint8_t* genesis, size_t genesis_len) {
  return buffer_call([&] {
    aviary::GenesisSpec g = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len));
    return bytes_result(aviary::ledger_from_genesis(g)->tip().encode());
  });
}

AviaryBufferResult aviary_child_registration_encode(
    uint64_t chain_id, const uint8_t* genesis_header, size_t header_len, const uint8_t* validator_pks,
    const uint64_t* validator_powers, size_t validator_count, uint8_t child_max_depth) {
  return buffer_call([&] {
    if (validator_count > 0 && (!validator_pks || !validator_powers)) return error_result("registration: null validators");
    aviary::ChildRegistration c;
    c.chain_id = chain_id;
    c.genesis_header = aviary::BlockHeader::decode_all(cbv(genesis_header, header_len));
    for (size_t i = 0; i < validator_count; ++i)
      c.validators.push_back(aviary::consensus::Validator{
          owned(validator_pks + 48 * i, 48), validator_powers[i]});
    c.child_max_depth = child_max_depth;
    return bytes_result(c.encode());
  });
}

AviaryBufferResult aviary_subchain_policy_encode(
    uint16_t max_children, uint8_t max_depth, uint16_t max_anchors_per_block, uint16_t max_headers_per_anchor,
    const uint8_t* registrations, size_t registrations_len) {
  return buffer_call([&] {
    aviary::SubchainPolicy p;
    p.max_children = max_children; p.max_depth = max_depth;
    p.max_anchors_per_block = max_anchors_per_block; p.max_headers_per_anchor = max_headers_per_anchor;
    for (const auto& b : decode_blob_list(cbv(registrations, registrations_len))) {
      aviary::codec::CodecReader r(cbv(b.data(), b.size()));
      p.children.push_back(aviary::ChildRegistration::decode(r));
      r.assert_fully_consumed();
    }
    return bytes_result(p.encode());
  });
}

AviaryBufferResult aviary_genesis_commit_subchain_policy(const uint8_t* genesis, size_t genesis_len,
                                                                     const uint8_t* policy, size_t policy_len) {
  return buffer_call([&] {
    aviary::GenesisSpec g = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len));
    if (aviary::subchain_policy_format(cbv(policy, policy_len)) >= 2) {
      aviary::DynamicSubchainPolicy d = aviary::DynamicSubchainPolicy::decode_all(cbv(policy, policy_len));
      if (std::string e = d.validate(g.chain_id); !e.empty()) return error_result(e.c_str());
      d.commit_to(g);
      return bytes_result(g.encode());
    }
    aviary::SubchainPolicy p = aviary::SubchainPolicy::decode_all(cbv(policy, policy_len));
    if (std::string e = p.validate(g.chain_id); !e.empty()) return error_result(e.c_str());
    p.commit_to(g);
    return bytes_result(g.encode());
  });
}

AviaryBufferResult aviary_genesis_commit_parent_binding(const uint8_t* genesis, size_t genesis_len,
                                                                    uint64_t parent_chain_id,
                                                                    const uint8_t* parent_genesis_hash) {
  return buffer_call([&] {
    if (!parent_genesis_hash) return error_result("binding: null parent genesis hash");
    aviary::GenesisSpec g = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len));
    aviary::ParentBinding{parent_chain_id, to_hash32(parent_genesis_hash)}.commit_to(g);
    return bytes_result(g.encode());
  });
}

AviaryBufferResult aviary_block_header(const uint8_t* block, size_t block_len) {
  return buffer_call([&] {
    return bytes_result(aviary::Block::decode_all(cbv(block, block_len)).header.encode());
  });
}

AviaryBufferResult aviary_header_subchain_root(const uint8_t* header, size_t header_len) {
  return buffer_call([&] {
    aviary::BlockHeader h = aviary::BlockHeader::decode_all(cbv(header, header_len));
    return bytes_result(h.subchain_root.data(), h.subchain_root.size());
  });
}

AviaryBufferResult aviary_certified_header_encode(const uint8_t* header, size_t header_len,
                                                              const uint8_t* certificate, size_t certificate_len) {
  return buffer_call([&] {
    aviary::CertifiedHeader c{aviary::BlockHeader::decode_all(cbv(header, header_len)),
                                    owned(certificate, certificate_len)};
    return bytes_result(c.encode());
  });
}

AviaryBufferResult aviary_anchor_encode(uint64_t child_chain_id, const uint8_t* certified_headers,
                                                    size_t certified_headers_len) {
  return buffer_call([&] {
    aviary::Anchor a;
    a.child_chain_id = child_chain_id;
    for (const auto& b : decode_blob_list(cbv(certified_headers, certified_headers_len)))
      a.headers.push_back(aviary::CertifiedHeader::decode_all(cbv(b.data(), b.size())));
    return bytes_result(a.encode());
  });
}

AviaryBufferResult aviary_chain_propose_anchored(AviaryChain c, uint64_t timestamp,
                                                             const uint8_t* anchors, size_t anchors_len) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    return bytes_result(as_chain(c)->engine->propose_anchored(as_box(c)->pending, timestamp, decode_anchors(cbv(anchors, anchors_len))).encode());
  });
}

AviaryBufferResult aviary_chain_certify(AviaryChain c, const uint8_t* block, size_t block_len) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    auto* bft = dynamic_cast<aviary::consensus::BftEngine*>(as_chain(c)->engine.get());
    if (!bft) return error_result("chain: engine is not BFT (only BFT blocks carry commit certificates)");
    aviary::Block b = aviary::Block::decode_all(cbv(block, block_len));
    ChainBox* box = as_box(c);
    // Our index follows rotations (and we may have left the set).
    auto idx = bft->validators().index_of(box->key.public_key);
    if (!idx) return error_result("chain: this node is not in the current validator set");
    aviary::consensus::Vote vote = bft->precommit(b, *idx, box->key);
    auto cert = bft->try_commit(b, {vote});
    if (!cert) return error_result("chain: this validator alone does not reach quorum; gather the other precommits");
    return bytes_result(cert->encode());
  });
}

// -- Light client --------------------------------------------------------------

namespace {
aviary::client::LightClient* as_lc(AviaryLightClient lc) {
  return object<aviary::client::LightClient>(lc);
}
}  // namespace

AviaryLightClient aviary_light_client_new(uint64_t chain_id, const uint8_t* validators,
                                                      size_t validators_len, const uint8_t* trusted_header,
                                                      size_t header_len) {
  return value_call<AviaryLightClient>(nullptr, [&]() -> AviaryLightClient {
    return new aviary::client::LightClient(
        chain_id, aviary::consensus::ValidatorSet::decode_all(cbv(validators, validators_len)),
        aviary::BlockHeader::decode_all(cbv(trusted_header, header_len)));
  });
}

int aviary_light_client_accept(AviaryLightClient lc, const uint8_t* header, size_t header_len,
                                     const uint8_t* certificate, size_t certificate_len) {
  return value_call<int>(0, [&]() -> int {
    if (!lc) return 0;
    return as_lc(lc)->accept(aviary::BlockHeader::decode_all(cbv(header, header_len)),
                             aviary::consensus::CommitCertificate::decode_all(cbv(certificate, certificate_len))).ok ? 1 : 0;
  });
}

int aviary_light_client_accept_skipping(AviaryLightClient lc, const uint8_t* header, size_t header_len,
                                              const uint8_t* certificate, size_t certificate_len,
                                              const uint8_t* validators, size_t validators_len) {
  return value_call<int>(0, [&]() -> int {
    if (!lc) return 0;
    aviary::client::LightClient::Result r = as_lc(lc)->accept_skipping(
        aviary::BlockHeader::decode_all(cbv(header, header_len)),
        aviary::consensus::CommitCertificate::decode_all(cbv(certificate, certificate_len)),
        aviary::consensus::ValidatorSet::decode_all(cbv(validators, validators_len)));
    if (r.ok) return 1;
    return r.insufficient_overlap ? 2 : 0;
  });
}

uint64_t aviary_light_client_height(AviaryLightClient lc) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return lc ? as_lc(lc)->height() : 0;
  });
}

AviaryBufferResult aviary_light_client_tip(AviaryLightClient lc) {
  return buffer_call([&] {
    if (!lc) return error_result("null light client");
    return bytes_result(as_lc(lc)->tip().encode());
  });
}

AviaryBufferResult aviary_light_client_validators(AviaryLightClient lc) {
  return buffer_call([&] {
    if (!lc) return error_result("null light client");
    return bytes_result(as_lc(lc)->validators().encode());
  });
}

void aviary_light_client_set_trust_level(AviaryLightClient lc, uint32_t numerator, uint32_t denominator) {
  void_call([&] {
    if (lc) as_lc(lc)->set_trust_level(numerator, denominator);
  });
}
void aviary_light_client_set_max_skip(AviaryLightClient lc, uint64_t blocks) {
  void_call([&] {
    if (lc) as_lc(lc)->set_max_skip(blocks);
  });
}
void aviary_light_client_free(AviaryLightClient lc) { delete static_cast<aviary::client::LightClient*>(lc); }

int aviary_chain_schedule_validators(AviaryChain c, const uint8_t* validator_pks,
                                           const uint64_t* validator_powers, size_t validator_count) {
  return value_call<int>(0, [&]() -> int {
    if (!c || !validator_pks || !validator_powers || validator_count == 0) return 0;
    auto* bft = dynamic_cast<aviary::consensus::BftEngine*>(as_chain(c)->engine.get());
    if (!bft) return 0;
    std::vector<aviary::consensus::Validator> vs;
    for (size_t i = 0; i < validator_count; ++i)
      vs.push_back(aviary::consensus::Validator{
          owned(validator_pks + 48 * i, 48), validator_powers[i]});
    bft->schedule_validator_set(aviary::consensus::ValidatorSet(std::move(vs)));  // throws if malformed
    return 1;
  });
}

AviaryBufferResult aviary_chain_validators(AviaryChain c) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    auto* bft = dynamic_cast<aviary::consensus::BftEngine*>(as_chain(c)->engine.get());
    if (!bft) return error_result("chain: engine is not BFT");
    return bytes_result(bft->validators().encode());
  });
}

AviaryBufferResult aviary_chain_child_tip(AviaryChain c, uint64_t child_chain_id) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    const aviary::SubchainRegistry* reg = as_chain(c)->engine->ledger().subchains();
    const aviary::DynamicSubchainRegistry* dyn = as_chain(c)->engine->ledger().dynamic_subchains();
    if (!reg && !dyn) return error_result("chain: not a parent (no subchain policy)");
    const aviary::BlockHeader* tip = reg ? reg->tip_of(child_chain_id) : dyn->tip_of(child_chain_id);
    if (!tip) return error_result("chain: child not registered");
    return bytes_result(tip->encode());
  });
}

AviaryBufferResult aviary_chain_subchain_hop(AviaryChain c, uint64_t child_chain_id) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    const aviary::SubchainRegistry* reg = as_chain(c)->engine->ledger().subchains();
    if (!reg && as_chain(c)->engine->ledger().dynamic_subchains())
      return error_result("chain: a dynamic parent proves a child with aviary_chain_child_proof");
    if (!reg) return error_result("chain: not a parent (no subchain policy)");
    return bytes_result(reg->hop(child_chain_id).encode());
  });
}

AviaryBufferResult aviary_chain_prove_account(AviaryChain c, const uint8_t* address) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    auto* acc = dynamic_cast<const aviary::AccountStateMachine*>(&as_chain(c)->engine->ledger().state());
    if (!acc) return error_result("chain: not an account-model chain");
    return bytes_result(acc->prove_account(to_hash32(address)).encode());
  });
}

AviaryBufferResult aviary_subchain_proof_encode(const uint8_t* hops, size_t hops_len,
                                                            const uint8_t* state_proof, size_t state_proof_len) {
  return buffer_call([&] {
    aviary::SubchainProof p;
    for (const auto& b : decode_blob_list(cbv(hops, hops_len)))
      p.hops.push_back(aviary::SubchainProof::Hop::decode_all(cbv(b.data(), b.size())));
    p.state_proof = aviary::StateProof::decode_all(cbv(state_proof, state_proof_len));
    return bytes_result(p.encode());
  });
}

int aviary_subchain_proof_verify(const uint8_t* parent_subchain_root, const uint8_t* proof, size_t proof_len) {
  return value_call<int>(0, [&]() -> int {
    if (!parent_subchain_root || !proof) return 0;
    return aviary::verify_subchain_proof(to_hash32(parent_subchain_root),
                                               aviary::SubchainProof::decode_all(cbv(proof, proof_len))) ? 1 : 0;
  });
}

// -- Chain tree ----------------------------------------------------------------

namespace {
// The tree as seen from the C ABI: the hooks are C callbacks with a ctx.
class CallbackTree : public aviary::node::ChainTree {
 public:
  static std::unique_ptr<CallbackTree> build(const aviary::node::ChainTreeSpec& spec) {
    auto base = aviary::node::ChainTree::build(spec);
    auto t = std::unique_ptr<CallbackTree>(new CallbackTree());
    static_cast<aviary::node::ChainTree&>(*t) = std::move(*base);
    return t;
  }
  static std::unique_ptr<CallbackTree> restore(const aviary::node::ChainTreeSpec& spec,
                                               aviary::crypto::ByteView snapshot) {
    auto base = aviary::node::ChainTree::restore(spec, snapshot);
    auto t = std::unique_ptr<CallbackTree>(new CallbackTree());
    static_cast<aviary::node::ChainTree&>(*t) = std::move(*base);
    return t;
  }
  AviaryTxSourceFn tx_fn = nullptr; void* tx_ctx = nullptr;
  AviaryFinalizedFn fin_fn = nullptr; void* fin_ctx = nullptr;

 protected:
  std::vector<aviary::Transaction> select_txs(const Built& n, std::uint64_t ts) override {
    if (!tx_fn) return {};
    const std::unique_ptr<std::uint8_t, decltype(&std::free)> buf(
        static_cast<std::uint8_t*>(std::calloc(AVIARY_MAX_TX_LIST, 1)), &std::free);
    if (!buf) throw std::bad_alloc();
    size_t len = 0;
    if (tx_fn(tx_ctx, n.chain_id, ts, buf.get(), AVIARY_MAX_TX_LIST, &len) != 1) return {};
    if (len > AVIARY_MAX_TX_LIST) throw std::runtime_error("tx source overflowed its buffer");
    std::vector<aviary::Transaction> out;
    for (const auto& b : decode_blob_list(cbv(buf.get(), len)))
      out.push_back(aviary::Transaction::decode_all(cbv(b.data(), b.size())));
    return out;
  }
  void on_finalized(const Built& n, const aviary::Block& b) override {
    if (!fin_fn) return;
    aviary::crypto::Bytes e = b.encode();
    fin_fn(fin_ctx, n.chain_id, e.data(), e.size());
  }
 private:
  CallbackTree() = default;
};
CallbackTree* as_tree(AviaryChainTree t) { return object<CallbackTree>(t); }
}  // namespace

AviaryBufferResult aviary_chain_tree_node_encode(
    uint64_t chain_id, const uint8_t* blueprint, size_t blueprint_len, uint16_t assurance_level,
    const uint8_t* account_addrs, const uint64_t* account_balances, size_t account_count,
    const uint8_t* validator_pks, const uint8_t* validator_secrets, const uint64_t* validator_powers,
    size_t validator_count, uint16_t max_anchors_per_block, uint16_t max_headers_per_anchor,
    const uint8_t* children, size_t children_len) {
  return buffer_call([&] {
    aviary::node::ChainTreeSpec::Node n;
    n.chain_id = chain_id;
    n.blueprint = aviary::ChainBlueprint::decode_all(cbv(blueprint, blueprint_len));
    n.assurance_level = assurance_level;
    if (account_count > 0 && (!account_addrs || !account_balances)) return error_result("tree node: null accounts");
    for (size_t i = 0; i < account_count; ++i)
      n.accounts.push_back(aviary::GenesisAccount{to_hash32(account_addrs + 32 * i),
                                                        static_cast<aviary::codec::u128>(account_balances[i])});
    if (validator_count > 0 && (!validator_pks || !validator_powers)) return error_result("tree node: null validators");
    for (size_t i = 0; i < validator_count; ++i) {
      aviary::node::ChainTreeSpec::Validator v;
      v.bls_public = owned(validator_pks + 48 * i, 48);
      if (validator_secrets) {
        aviary::crypto::Bytes s(validator_secrets + 32 * i, validator_secrets + 32 * (i + 1));
        bool zero = true; for (auto b : s) zero &= (b == 0);
        if (!zero) v.bls_secret = std::move(s);
      }
      v.power = validator_powers[i];
      n.validators.push_back(std::move(v));
    }
    n.max_anchors_per_block = max_anchors_per_block;
    n.max_headers_per_anchor = max_headers_per_anchor;
    if (children_len > 0) {
      for (const auto& b : decode_blob_list(cbv(children, children_len))) {
        aviary::codec::CodecReader r(cbv(b.data(), b.size()));
        n.children.push_back(aviary::node::ChainTreeSpec::Node::decode(r));
        r.assert_fully_consumed();
      }
    }
    return bytes_result(n.encode());
  });
}

AviaryBufferResult aviary_chain_tree_spec_error(const uint8_t* spec, size_t spec_len) {
  try {
    std::string e = aviary::node::ChainTreeSpec::decode_all(cbv(spec, spec_len)).validate();
    return bytes_result(reinterpret_cast<const std::uint8_t*>(e.data()), e.size());
  } catch (const std::exception& e) {
    std::string m = std::string("malformed spec: ") + e.what();
    return bytes_result(reinterpret_cast<const std::uint8_t*>(m.data()), m.size());
  }
}

AviaryChainTree aviary_chain_tree_build(const uint8_t* spec, size_t spec_len) {
  return value_call<AviaryChainTree>(nullptr, [&]() -> AviaryChainTree {
    return CallbackTree::build(aviary::node::ChainTreeSpec::decode_all(cbv(spec, spec_len))).release();
  });
}

AviaryBufferResult aviary_chain_tree_chain_ids(AviaryChainTree t) {
  return buffer_call([&] {
    if (!t) return error_result("null tree");
    aviary::codec::CodecWriter w;
    w.write_list(as_tree(t)->chain_ids(), [](aviary::codec::CodecWriter& ww, std::uint64_t id) { ww.write_u64(id); });
    return bytes_result(w.take());
  });
}
uint64_t aviary_chain_tree_height(AviaryChainTree t, uint64_t chain_id) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    if (!t || !as_tree(t)->has(chain_id)) return 0;
    return as_tree(t)->height(chain_id);
  });
}
AviaryBufferResult aviary_chain_tree_genesis(AviaryChainTree t, uint64_t chain_id) {
  return buffer_call([&] {
    if (!t) return error_result("null tree");
    return bytes_result(as_tree(t)->node(chain_id).genesis.encode());
  });
}
AviaryBufferResult aviary_chain_tree_tip(AviaryChainTree t, uint64_t chain_id) {
  return buffer_call([&] {
    if (!t) return error_result("null tree");
    return bytes_result(as_tree(t)->node(chain_id).chain.engine->tip().encode());
  });
}
uint32_t aviary_chain_tree_pending_anchors(AviaryChainTree t, uint64_t chain_id) {
  return value_call<uint32_t>(0, [&]() -> uint32_t {
    if (!t || !as_tree(t)->has(chain_id)) return 0;
    return static_cast<uint32_t>(as_tree(t)->pending_anchors_for(chain_id).size());
  });
}
AviaryBufferResult aviary_chain_tree_produce(AviaryChainTree t, uint64_t chain_id, uint64_t timestamp) {
  return buffer_call([&] {
    if (!t) return error_result("null tree");
    return bytes_result(as_tree(t)->produce(chain_id, timestamp).encode());
  });
}
AviaryBufferResult aviary_chain_tree_prove_account(AviaryChainTree t, uint64_t chain_id, const uint8_t* address) {
  return buffer_call([&] {
    if (!t) return error_result("null tree");
    if (!address) return error_result("null address");
    return bytes_result(as_tree(t)->prove_account(chain_id, to_hash32(address)).encode());
  });
}
int aviary_chain_tree_verify(AviaryChainTree t, const uint8_t* proof, size_t proof_len) {
  return value_call<int>(0, [&]() -> int {
    if (!t || !proof) return 0;
    return as_tree(t)->verify(aviary::SubchainProof::decode_all(cbv(proof, proof_len))) ? 1 : 0;
  });
}
void aviary_chain_tree_set_tx_source(AviaryChainTree t, AviaryTxSourceFn fn, void* ctx) {
  void_call([&] {
    if (t) { as_tree(t)->tx_fn = fn; as_tree(t)->tx_ctx = ctx; }
  });
}
void aviary_chain_tree_set_finalized_hook(AviaryChainTree t, AviaryFinalizedFn fn, void* ctx) {
  void_call([&] {
    if (t) { as_tree(t)->fin_fn = fn; as_tree(t)->fin_ctx = ctx; }
  });
}
void aviary_chain_tree_free(AviaryChainTree t) { delete static_cast<CallbackTree*>(t); }

// -- Subchains version 2 -------------------------------------------------------

namespace {
std::vector<aviary::crypto::Bytes> optional_list(const uint8_t* p, size_t n) {
  if (n == 0) return {};
  if (!p) throw std::invalid_argument("null list");
  return decode_blob_list(cbv(p, n));
}

aviary::RegistrarSet registrar_set(uint8_t threshold, const uint8_t* registrars, size_t registrars_len) {
  aviary::RegistrarSet set;
  set.threshold = threshold;
  for (const auto& b : optional_list(registrars, registrars_len)) {
    aviary::codec::CodecReader r(cbv(b.data(), b.size()));
    aviary::Registrar one;
    one.sig_algo = r.read_u8();
    one.public_key = r.read_bytes();
    r.assert_fully_consumed();
    set.registrars.push_back(std::move(one));
  }
  return set;
}

aviary::ChildRegistration registration_of(const aviary::crypto::Bytes& b) {
  aviary::codec::CodecReader r(cbv(b.data(), b.size()));
  aviary::ChildRegistration c = aviary::ChildRegistration::decode(r);
  r.assert_fully_consumed();
  return c;
}

const aviary::DynamicSubchainRegistry* dynamic_registry(AviaryChain c) {
  return as_chain(c)->engine->ledger().dynamic_subchains();
}
}  // namespace

AviaryBufferResult aviary_encoded_header_hash(const uint8_t* header, size_t header_len) {
  return buffer_call([&] {
    if (!header) return error_result("null header");
    const aviary::Hash h = aviary::BlockHeader::decode_all(cbv(header, header_len)).hash();
    return bytes_result(h.data(), h.size());
  });
}

AviaryBufferResult aviary_registrar_encode(uint8_t sig_algo, const uint8_t* public_key, size_t public_key_len) {
  return buffer_call([&] {
    if (!public_key || public_key_len == 0) return error_result("registrar: empty public key");
    aviary::codec::CodecWriter w;
    w.write_u8(sig_algo);
    w.write_bytes(cbv(public_key, public_key_len));
    return bytes_result(w.take());
  });
}

AviaryBufferResult aviary_dynamic_subchain_policy_encode(
    uint8_t max_depth, uint32_t max_children, uint16_t max_anchors_per_block, uint16_t max_headers_per_anchor,
    uint16_t max_ops_per_block, uint8_t registrar_threshold, const uint8_t* registrars, size_t registrars_len,
    const uint8_t* registrations, size_t registrations_len) {
  return buffer_call([&] {
    aviary::DynamicSubchainPolicy p;
    p.max_depth = max_depth;
    p.max_children = max_children;
    p.max_anchors_per_block = max_anchors_per_block;
    p.max_headers_per_anchor = max_headers_per_anchor;
    p.max_ops_per_block = max_ops_per_block;
    p.authority = registrar_set(registrar_threshold, registrars, registrars_len);
    for (const auto& b : optional_list(registrations, registrations_len)) p.children.push_back(registration_of(b));
    return bytes_result(p.encode());
  });
}

AviaryBufferResult aviary_subchain_op_register(uint32_t authority_epoch, uint64_t valid_until,
                                               const uint8_t* registration, size_t registration_len) {
  return buffer_call([&] {
    if (!registration) return error_result("operation: null registration");
    const aviary::crypto::Bytes b(registration, registration + registration_len);
    return bytes_result(aviary::make_register_op(authority_epoch, valid_until, registration_of(b)).encode());
  });
}

AviaryBufferResult aviary_subchain_op_close(uint32_t authority_epoch, uint64_t valid_until, uint64_t chain_id,
                                            uint64_t final_height, const uint8_t* final_tip_hash) {
  return buffer_call([&] {
    if (!final_tip_hash) return error_result("operation: null final tip hash");
    return bytes_result(aviary::make_close_op(authority_epoch, valid_until,
                                              aviary::CloseChild{chain_id, final_height, to_hash32(final_tip_hash)})
                            .encode());
  });
}

AviaryBufferResult aviary_subchain_op_set_registrars(uint32_t authority_epoch, uint64_t valid_until,
                                                     uint8_t registrar_threshold, const uint8_t* registrars,
                                                     size_t registrars_len) {
  return buffer_call([&] {
    return bytes_result(aviary::make_set_registrars_op(
                            authority_epoch, valid_until, registrar_set(registrar_threshold, registrars, registrars_len))
                            .encode());
  });
}

AviaryBufferResult aviary_subchain_op_digest(const uint8_t* op, size_t op_len, uint64_t parent_chain_id,
                                             const uint8_t* parent_genesis_hash) {
  return buffer_call([&] {
    if (!op || !parent_genesis_hash) return error_result("operation: null argument");
    const aviary::Hash d = aviary::SubchainOp::decode_all(cbv(op, op_len))
                               .auth_digest(parent_chain_id, to_hash32(parent_genesis_hash));
    return bytes_result(d.data(), d.size());
  });
}

AviaryBufferResult aviary_subchain_op_sign(const uint8_t* op, size_t op_len, uint64_t parent_chain_id,
                                           const uint8_t* parent_genesis_hash, uint16_t registrar_index,
                                           uint8_t sig_algo, const uint8_t* secret, size_t secret_len) {
  return buffer_call([&] {
    if (!op || !parent_genesis_hash || !secret) return error_result("operation: null argument");
    const aviary::SigAlgo algo = static_cast<aviary::SigAlgo>(sig_algo);
    if (algo == aviary::SigAlgo::kEd25519 && secret_len != 64)
      return error_result("operation: ed25519 secret must be 64 bytes (seed || public)");
    aviary::SubchainOp o = aviary::SubchainOp::decode_all(cbv(op, op_len));
    aviary::approve_op(o, parent_chain_id, to_hash32(parent_genesis_hash), registrar_index, algo,
                       cbv(secret, secret_len));
    return bytes_result(o.encode());
  });
}

AviaryBufferResult aviary_subchain_op_add_approval(const uint8_t* op, size_t op_len, uint16_t registrar_index,
                                                   const uint8_t* signature, size_t signature_len) {
  return buffer_call([&] {
    if (!op || !signature) return error_result("operation: null argument");
    aviary::SubchainOp o = aviary::SubchainOp::decode_all(cbv(op, op_len));
    aviary::add_op_approval(o, registrar_index, owned(signature, signature_len));
    return bytes_result(o.encode());
  });
}

AviaryBufferResult aviary_chain_propose_subchain(AviaryChain c, uint64_t timestamp, const uint8_t* anchors,
                                                 size_t anchors_len, const uint8_t* ops, size_t ops_len) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    std::vector<aviary::Anchor> as;
    for (const auto& b : optional_list(anchors, anchors_len)) as.push_back(aviary::Anchor::decode_all(cbv(b.data(), b.size())));
    std::vector<aviary::SubchainOp> os;
    for (const auto& b : optional_list(ops, ops_len)) os.push_back(aviary::SubchainOp::decode_all(cbv(b.data(), b.size())));
    return bytes_result(as_chain(c)->engine->propose_subchain(as_box(c)->pending, timestamp, std::move(as), std::move(os)).encode());
  });
}

int aviary_chain_registry_counts(AviaryChain c, uint32_t* records, uint32_t* open, uint32_t* authority_epoch) {
  return value_call<int>(0, [&]() -> int {
    if (!c) return 0;
    const aviary::DynamicSubchainRegistry* reg = dynamic_registry(c);
    if (!reg) return 0;
    if (records) *records = reg->record_count();
    if (open) *open = reg->open_count();
    if (authority_epoch) *authority_epoch = reg->authority_epoch();
    return 1;
  });
}

AviaryBufferResult aviary_chain_child_record(AviaryChain c, uint64_t child_chain_id) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    const aviary::DynamicSubchainRegistry* reg = dynamic_registry(c);
    if (!reg) return error_result("chain: no dynamic subchain policy");
    const aviary::DynamicSubchainRegistry::Child* child = reg->child(child_chain_id);
    if (!child) return error_result("chain: child not registered");
    return bytes_result(child->record.encode());
  });
}

AviaryBufferResult aviary_chain_child_proof(AviaryChain c, uint64_t child_chain_id) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    const aviary::DynamicSubchainRegistry* reg = dynamic_registry(c);
    if (!reg) return error_result("chain: no dynamic subchain policy");
    return bytes_result(reg->prove(child_chain_id).encode());
  });
}

AviaryBufferResult aviary_child_proof_verify(const uint8_t* subchain_root, const uint8_t* proof, size_t proof_len) {
  if (!subchain_root || !proof) return error_result("child proof: null argument");
  try {
    const std::optional<aviary::ChildRecord> rec = aviary::verify_child_proof(
        to_hash32(subchain_root), aviary::ChildProof::decode_all(cbv(proof, proof_len)));
    if (!rec) return error_result("child proof: not committed by this subchain_root");
    return bytes_result(rec->encode());
  } catch (const std::exception& e) { return error_result(std::string("child proof: ") + e.what()); }
}

AviaryBufferResult aviary_chain_pending_anchor(AviaryChain parent, AviaryChain child, uint16_t limit) {
  return buffer_call([&] {
    if (!parent || !child) return error_result("null chain");
    const std::optional<aviary::BlockStore>& archive = as_box(child)->archive;
    if (!archive) return error_result("chain: the child's archive is not enabled");
    const aviary::Ledger& ledger = as_chain(parent)->engine->ledger();
    const std::uint64_t id = as_chain(child)->engine->ledger().spec().chain_id;
    std::optional<aviary::Anchor> anchor;
    if (ledger.dynamic_subchains()) anchor = aviary::node::pending_anchor(*ledger.dynamic_subchains(), id, *archive, limit);
    if (ledger.subchains()) anchor = aviary::node::pending_anchor(*ledger.subchains(), id, *archive, limit);
    if (!ledger.dynamic_subchains() && !ledger.subchains()) return error_result("chain: not a parent (no subchain policy)");
    if (!anchor) return bytes_result(nullptr, 0);
    return bytes_result(anchor->encode());
  });
}

AviaryBufferResult aviary_chain_subchain_hop_v2(AviaryChain c, uint64_t child_chain_id) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    const aviary::Ledger& ledger = as_chain(c)->engine->ledger();
    std::vector<std::uint8_t> out;
    if (ledger.dynamic_subchains()) {
      out.push_back(aviary::SubchainProofV2::kRecordHop);
      const aviary::crypto::Bytes body = ledger.dynamic_subchains()->prove(child_chain_id).encode();
      out.insert(out.end(), body.begin(), body.end());
      return bytes_result(out);
    }
    if (!ledger.subchains()) return error_result("chain: not a parent (no subchain policy)");
    out.push_back(aviary::SubchainProofV2::kFlatHop);
    const aviary::crypto::Bytes body = ledger.subchains()->hop(child_chain_id).encode();
    out.insert(out.end(), body.begin(), body.end());
    return bytes_result(out);
  });
}

AviaryBufferResult aviary_subchain_proof_v2_encode(const uint8_t* hops, size_t hops_len, const uint8_t* state_proof,
                                                   size_t state_proof_len) {
  return buffer_call([&] {
    if (!state_proof) return error_result("subchain proof: null state proof");
    aviary::SubchainProofV2 p;
    for (const auto& b : optional_list(hops, hops_len)) {
      if (b.empty()) return error_result("subchain proof: empty hop");
      p.hops.push_back(aviary::SubchainProofV2::Hop{b[0], aviary::crypto::Bytes(b.begin() + 1, b.end())});
    }
    p.state_proof = aviary::StateProof::decode_all(cbv(state_proof, state_proof_len));
    const aviary::crypto::Bytes encoded = p.encode();
    return bytes_result(aviary::SubchainProofV2::decode_all(cbv(encoded.data(), encoded.size())).encode());
  });
}

int aviary_subchain_proof_v2_verify(const uint8_t* parent_subchain_root, const uint8_t* proof, size_t proof_len) {
  return value_call<int>(0, [&]() -> int {
    if (!parent_subchain_root || !proof) return 0;
    return aviary::verify_subchain_proof_v2(to_hash32(parent_subchain_root),
                                            aviary::SubchainProofV2::decode_all(cbv(proof, proof_len))) ? 1 : 0;
  });
}

// -- Persistence ---------------------------------------------------------------

AviaryBufferResult aviary_chain_tip(AviaryChain c) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    return bytes_result(as_chain(c)->engine->tip().encode());
  });
}

AviaryBufferResult aviary_chain_snapshot(AviaryChain c) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    ChainBox* box = as_box(c);
    return bytes_result(aviary::node::snapshot_chain(box->genesis_hash, box->chain, box->archive ? &*box->archive : nullptr));
  });
}

AviaryChain aviary_chain_restore(const uint8_t* genesis, size_t genesis_len, uint32_t me,
                                 const uint8_t* bls_pub, size_t pub_len, const uint8_t* bls_sec, size_t sec_len,
                                 const uint8_t* snapshot, size_t snapshot_len) {
  return value_call<AviaryChain>(nullptr, [&]() -> AviaryChain {
    if (!genesis || !snapshot) return nullptr;
    aviary::GenesisSpec g = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len));
    aviary::crypto::KeyPair key{owned(bls_pub, pub_len),
                                owned(bls_sec, sec_len)};
    aviary::node::RestoredChain restored = aviary::node::restore_chain(g, me, key, cbv(snapshot, snapshot_len));
    auto box = std::make_unique<ChainBox>(std::move(restored.chain), me, std::move(key), g.hash());
    box->archive = std::move(restored.archive);
    return box.release();
  });
}

AviaryBufferResult aviary_chain_snapshot_error(const uint8_t* genesis, size_t genesis_len,
                                               const uint8_t* snapshot, size_t snapshot_len) {
  std::string reason;
  try {
    if (!genesis || !snapshot) throw std::invalid_argument("null genesis or snapshot");
    aviary::GenesisSpec g = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len));
    (void)aviary::node::restore_chain(g, 0, aviary::crypto::KeyPair{}, cbv(snapshot, snapshot_len));
  } catch (const std::exception& e) {
    reason = e.what();
    if (reason.empty()) reason = "rejected";
  } catch (...) {
    reason = "rejected";
  }
  return bytes_result(reinterpret_cast<const std::uint8_t*>(reason.data()), reason.size());
}

int aviary_chain_archive_enable(AviaryChain c) {
  return value_call<int>(0, [&]() -> int {
    if (!c) return 0;
    if (!dynamic_cast<aviary::consensus::BftEngine*>(as_chain(c)->engine.get())) return 0;
    if (!as_box(c)->archive) as_box(c)->archive.emplace();
    return 1;
  });
}

int aviary_chain_archive_range(AviaryChain c, uint64_t* first, uint64_t* last) {
  return value_call<int>(0, [&]() -> int {
    if (!c || !first || !last) return 0;
    const std::optional<aviary::BlockStore>& archive = as_box(c)->archive;
    if (!archive || archive->empty()) return 0;
    *first = archive->first_height();
    *last = archive->tip_height();
    return 1;
  });
}

AviaryBufferResult aviary_chain_archived_block(AviaryChain c, uint64_t height) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    const std::optional<aviary::BlockStore>& archive = as_box(c)->archive;
    if (!archive) return error_result("chain: the archive is not enabled");
    return bytes_result(archive->by_height(height).block.encode());
  });
}

AviaryBufferResult aviary_chain_archived_certificate(AviaryChain c, uint64_t height) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    const std::optional<aviary::BlockStore>& archive = as_box(c)->archive;
    if (!archive) return error_result("chain: the archive is not enabled");
    return bytes_result(archive->by_height(height).commit.encode());
  });
}

uint64_t aviary_chain_archive_prune(AviaryChain c, uint64_t height) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    if (!c || !as_box(c)->archive) return 0;
    return static_cast<uint64_t>(as_box(c)->archive->prune_below(height));
  });
}

AviaryBufferResult aviary_chain_tree_snapshot(AviaryChainTree t) {
  return buffer_call([&] {
    if (!t) return error_result("null tree");
    return bytes_result(as_tree(t)->snapshot());
  });
}

AviaryChainTree aviary_chain_tree_restore(const uint8_t* spec, size_t spec_len,
                                          const uint8_t* snapshot, size_t snapshot_len) {
  return value_call<AviaryChainTree>(nullptr, [&]() -> AviaryChainTree {
    if (!spec || !snapshot) return nullptr;
    return CallbackTree::restore(aviary::node::ChainTreeSpec::decode_all(cbv(spec, spec_len)),
                                 cbv(snapshot, snapshot_len)).release();
  });
}

// -- Networking: NetworkedNode and SecureSession over the C ABI ---------------

namespace {
aviary::p2p::NetworkedNode* as_net(AviaryNetNode n) { return object<aviary::p2p::NetworkedNode>(n); }

std::vector<std::uint8_t> encode_outbound(const aviary::p2p::NetworkedNode::Outbound& o) {
  aviary::codec::CodecWriter w;
  w.write_u32(static_cast<std::uint32_t>(o.relays.size()));
  for (const auto& r : o.relays) {
    w.write_u32(r.to);
    w.write_bytes(cbv(r.message.data(), r.message.size()));
  }
  w.write_u32(static_cast<std::uint32_t>(o.timeouts.size()));
  for (const auto& t : o.timeouts) {
    w.write_u8(static_cast<std::uint8_t>(t.step));
    w.write_u32(t.round);
  }
  return w.take();
}

AviaryBufferResult outbound_result(AviaryNetNode n, const std::function<aviary::p2p::NetworkedNode::Outbound()>& f) {
  if (!n) return error_result("null net node");
  return bytes_result(encode_outbound(f()));
}

const aviary::AccountStateMachine* net_accounts(AviaryNetNode n) {
  return dynamic_cast<const aviary::AccountStateMachine*>(&as_net(n)->ledger().state());
}

struct SecureBox {
  aviary::p2p::SecureSession session;
  aviary::Bytes handshake;
};
SecureBox* as_secure(AviarySecureSession s) { return object<SecureBox>(s); }
}  // namespace

AviaryNetNode aviary_net_node_new(const uint8_t* genesis, size_t genesis_len, uint32_t me,
                                  const uint8_t* bls_public, size_t bls_public_len,
                                  const uint8_t* bls_secret, size_t bls_secret_len,
                                  uint64_t timestamp) {
  return value_call<AviaryNetNode>(nullptr, [&]() -> AviaryNetNode {
    if (!genesis) return nullptr;
    aviary::GenesisSpec g = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len));
    aviary::crypto::KeyPair key;
    if (bls_public && bls_public_len) key.public_key = owned(bls_public, bls_public_len);
    if (bls_secret && bls_secret_len) key.secret_key = owned(bls_secret, bls_secret_len);
    return new aviary::p2p::NetworkedNode(g.chain_id, g.validator_set(), me, std::move(key),
                                          aviary::ledger_from_genesis(g), timestamp);
  });
}
void aviary_net_node_add_peer(AviaryNetNode n, uint32_t peer) {
  void_call([&] {
    if (n) as_net(n)->add_peer(peer);
  });
}
int aviary_net_node_set_transactions(AviaryNetNode n, const uint8_t* txs, size_t txs_len) {
  return value_call<int>(0, [&]() -> int {
    if (!n) return 0;
    std::vector<aviary::Transaction> out;
    for (const auto& b : decode_blob_list(cbv(txs, txs_len))) out.push_back(aviary::Transaction::decode_all(cbv(b.data(), b.size())));
    as_net(n)->set_transactions(std::move(out));
    return 1;
  });
}
AviaryBufferResult aviary_net_node_start(AviaryNetNode n) {
  return buffer_call([&] {
    return outbound_result(n, [n] { return as_net(n)->start(); });
  });
}
AviaryBufferResult aviary_net_node_on_gossip(AviaryNetNode n, uint32_t from, const uint8_t* payload, size_t payload_len) {
  return buffer_call([&] {
    return outbound_result(n, [=] {
      return as_net(n)->on_gossip(from, owned(payload, payload_len));
    });
  });
}
AviaryBufferResult aviary_net_node_on_timeout(AviaryNetNode n, uint8_t step, uint32_t round) {
  return buffer_call([&] {
    if (step > 2) return error_result("net node: step must be 0 propose, 1 prevote or 2 precommit");
    return outbound_result(n, [=] { return as_net(n)->on_timeout(static_cast<aviary::consensus::Step>(step), round); });
  });
}
AviaryBufferResult aviary_net_node_advance(AviaryNetNode n) {
  return buffer_call([&] {
    if (n && !as_net(n)->committed()) return error_result("net node: not committed yet");
    return outbound_result(n, [n] { return as_net(n)->advance(); });
  });
}
int aviary_net_node_committed(AviaryNetNode n) {
  return value_call<int>(0, [&]() -> int {
    return n && as_net(n)->committed() ? 1 : 0;
  });
}
uint64_t aviary_net_node_height(AviaryNetNode n) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return n ? as_net(n)->ledger().tip().height : 0;
  });
}
int aviary_net_node_peer_banned(AviaryNetNode n, uint32_t peer) {
  return value_call<int>(0, [&]() -> int {
    return n && as_net(n)->peer_banned(peer) ? 1 : 0;
  });
}
AviaryBufferResult aviary_net_node_replay_log(AviaryNetNode n) {
  return buffer_call([&] {
    if (!n) return error_result("null net node");
    aviary::codec::CodecWriter w;
    w.write_list(as_net(n)->replay_log(), [](aviary::codec::CodecWriter& ww, const aviary::Bytes& b) {
      ww.write_bytes(cbv(b.data(), b.size()));
    });
    return bytes_result(w.take());
  });
}
AviaryBufferResult aviary_net_node_tip(AviaryNetNode n) {
  return buffer_call([&] {
    if (!n) return error_result("null net node");
    return bytes_result(as_net(n)->ledger().tip().encode());
  });
}
AviaryBufferResult aviary_net_node_state_root(AviaryNetNode n) {
  return buffer_call([&] {
    if (!n) return error_result("null net node");
    const aviary::crypto::Hash h = as_net(n)->ledger().state().state_root();
    return bytes_result(h.data(), h.size());
  });
}
uint64_t aviary_net_node_balance(AviaryNetNode n, const uint8_t* address) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    if (!n || !address) return 0;
    const auto* acc = net_accounts(n);
    return acc ? saturated(acc->account(to_hash32(address)).balance) : 0;
  });
}
AviaryBufferResult aviary_net_node_prove_account(AviaryNetNode n, const uint8_t* address) {
  return buffer_call([&] {
    if (!n || !address) return error_result("null net node or address");
    const auto* acc = net_accounts(n);
    if (!acc) return error_result("net node: not an account-model chain");
    return bytes_result(acc->prove_account(to_hash32(address)).encode());
  });
}
namespace {
const aviary::RecordStateMachine* net_records(AviaryNetNode n) {
  return dynamic_cast<const aviary::RecordStateMachine*>(&as_net(n)->ledger().state());
}
}  // namespace

AviaryBufferResult aviary_net_node_record(AviaryNetNode n, const uint8_t* key) {
  return buffer_call([&] {
    if (!n || !key) return error_result("null net node or key");
    const auto* rs = net_records(n);
    if (!rs) return error_result("net node: not a record-model chain");
    const auto* rec = rs->record(to_hash32(key));
    if (!rec) return error_result("net node: no such record");
    return bytes_result(record_bytes(nullptr, rec->owner, rec->version, rec->value));
  });
}

uint64_t aviary_net_node_record_nonce(AviaryNetNode n, const uint8_t* address) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    if (!n || !address) return 0;
    const auto* rs = net_records(n);
    return rs ? rs->nonce(to_hash32(address)) : 0;
  });
}

AviaryBufferResult aviary_net_node_prove_record(AviaryNetNode n, const uint8_t* key) {
  return buffer_call([&] {
    if (!n || !key) return error_result("null net node or key");
    const auto* rs = net_records(n);
    if (!rs) return error_result("net node: not a record-model chain");
    return bytes_result(rs->prove_record(to_hash32(key)).encode());
  });
}

AviaryBufferResult aviary_net_node_drain_events(AviaryNetNode n) {
  return buffer_call([&] {
    if (!n) return error_result("null net node");
    return string_result(as_net(n)->drain_events_json());
  });
}
void aviary_net_node_set_event_hook(AviaryNetNode n, AviaryEventFn fn, void* ctx) {
  void_call([&] {
    if (!n) return;
    if (!fn) { as_net(n)->set_event_hook(nullptr); return; }
    as_net(n)->set_event_hook([fn, ctx](const std::string& json) { fn(ctx, json.data(), json.size()); });
  });
}
AviaryBufferResult aviary_net_node_metrics(AviaryNetNode n) {
  return buffer_call([&] {
    if (!n) return error_result("null net node");
    return string_result(as_net(n)->metrics_text());
  });
}
void aviary_net_node_free(AviaryNetNode n) { delete static_cast<aviary::p2p::NetworkedNode*>(n); }

AviaryBufferResult aviary_secure_identity_generate(void) {
  return buffer_call([&] {
    aviary::p2p::SecureSession::Identity id = aviary::p2p::SecureSession::generate_identity();
    aviary::codec::CodecWriter w;
    const std::vector<aviary::Bytes> parts{id.kem.public_key, id.kem.secret_key, id.sig.public_key, id.sig.secret_key};
    w.write_list(parts, [](aviary::codec::CodecWriter& ww, const aviary::Bytes& b) { ww.write_bytes(cbv(b.data(), b.size())); });
    return bytes_result(w.take());
  });
}
AviarySecureSession aviary_secure_initiate(const uint8_t* responder_kem_public, size_t rk_len,
                                           const uint8_t* sig_public, size_t sp_len,
                                           const uint8_t* sig_secret, size_t ss_len) {
  return value_call<AviarySecureSession>(nullptr, [&]() -> AviarySecureSession {
    if (!responder_kem_public || !sig_public || !sig_secret) return nullptr;
    aviary::crypto::KeyPair sig{owned(sig_public, sp_len), owned(sig_secret, ss_len)};
    auto [session, msg1] = aviary::p2p::SecureSession::begin_initiator(
        owned(responder_kem_public, rk_len), sig);
    return new SecureBox{std::move(session), std::move(msg1)};
  });
}
AviarySecureSession aviary_secure_accept(const uint8_t* kem_public, size_t kp_len,
                                         const uint8_t* kem_secret, size_t ks_len,
                                         const uint8_t* sig_public, size_t sp_len,
                                         const uint8_t* sig_secret, size_t ss_len,
                                         const uint8_t* first_message, size_t fm_len) {
  return value_call<AviarySecureSession>(nullptr, [&]() -> AviarySecureSession {
    if (!kem_public || !kem_secret || !sig_public || !sig_secret || !first_message) return nullptr;
    aviary::p2p::SecureSession::Identity me{
        {owned(kem_public, kp_len), owned(kem_secret, ks_len)},
        {owned(sig_public, sp_len), owned(sig_secret, ss_len)}};
    auto [session, msg2] = aviary::p2p::SecureSession::accept_responder(
        me, owned(first_message, fm_len));
    return new SecureBox{std::move(session), std::move(msg2)};
  });
}
AviaryBufferResult aviary_secure_handshake_message(AviarySecureSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null session");
    return bytes_result(as_secure(s)->handshake);
  });
}
int aviary_secure_complete(AviarySecureSession s, const uint8_t* second_message, size_t sm_len) {
  return value_call<int>(0, [&]() -> int {
    if (!s || !second_message) return 0;
    as_secure(s)->session.complete_initiator(owned(second_message, sm_len));
    return 1;
  });
}
int aviary_secure_open(AviarySecureSession s) {
  return value_call<int>(0, [&]() -> int {
    return s && as_secure(s)->session.open() ? 1 : 0;
  });
}
AviaryBufferResult aviary_secure_peer_identity(AviarySecureSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null session");
    return bytes_result(as_secure(s)->session.peer_identity());
  });
}
AviaryBufferResult aviary_secure_encrypt(AviarySecureSession s, const uint8_t* plaintext, size_t len) {
  return buffer_call([&] {
    if (!s) return error_result("null session");
    return bytes_result(as_secure(s)->session.encrypt(owned(plaintext, len)));
  });
}
AviaryBufferResult aviary_secure_decrypt(AviarySecureSession s, const uint8_t* frame, size_t len) {
  return buffer_call([&] {
    if (!s) return error_result("null session");
    return bytes_result(as_secure(s)->session.decrypt(owned(frame, len)));
  });
}
void aviary_secure_free(AviarySecureSession s) { delete static_cast<SecureBox*>(s); }

// -- Address book, Noise session, admission handshake ----------------------------

namespace {
aviary::p2p::AddressBook* as_book(AviaryAddressBook b) { return object<aviary::p2p::AddressBook>(b); }

struct NoiseBox {
  aviary::p2p::NoiseSession session;
  aviary::Bytes handshake;
};
NoiseBox* as_noise(AviaryNoiseSession s) { return object<NoiseBox>(s); }

aviary::Bytes encode_blobs(const std::vector<aviary::Bytes>& parts) {
  aviary::codec::CodecWriter w;
  w.write_list(parts, [](aviary::codec::CodecWriter& ww, const aviary::Bytes& b) { ww.write_bytes(cbv(b.data(), b.size())); });
  return w.take();
}

aviary::p2p::NoiseSession::Identity noise_identity(const uint8_t* blob, size_t len) {
  const auto parts = decode_blob_list(cbv(blob, len));
  if (parts.size() != 4) throw std::runtime_error("noise: identity must hold four keys");
  return aviary::p2p::NoiseSession::Identity{{parts[0], parts[1]}, {parts[2], parts[3]}};
}

aviary::Bytes be(std::uint64_t v, int width) {
  aviary::Bytes out(static_cast<std::size_t>(width));
  for (int i = width - 1; i >= 0; --i) { out[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(v & 0xff); v >>= 8; }
  return out;
}
}  // namespace

AviaryBufferResult aviary_peer_record_sign(uint32_t id, const char* host, uint16_t port,
                                           const uint8_t* kem_pk, size_t kem_len,
                                           const uint8_t* sig_pk, size_t sig_len,
                                           const uint8_t* prekey, size_t prekey_len,
                                           const uint8_t* sig_secret, size_t secret_len) {
  return buffer_call([&] {
    if (!host || !kem_pk || !sig_pk || !sig_secret) return error_result("null host or key");
    aviary::p2p::PeerRecord r;
    r.id = id;
    r.host = host;
    r.port = port;
    r.kem_pk = owned(kem_pk, kem_len);
    r.sig_pk = owned(sig_pk, sig_len);
    if (prekey && prekey_len) r.prekey = owned(prekey, prekey_len);
    r.sign(owned(sig_secret, secret_len));
    if (!r.verify()) return error_result("peer record: the secret does not match sig_pk");
    return bytes_result(r.encode());
  });
}

int aviary_peer_record_verify(const uint8_t* record, size_t len) {
  return value_call<int>(0, [&]() -> int {
    if (!record) return 0;
    return aviary::p2p::PeerRecord::decode_all(cbv(record, len)).verify() ? 1 : 0;
  });
}

AviaryBufferResult aviary_peer_record_fields(const uint8_t* record, size_t len) {
  return buffer_call([&] {
    if (!record) return error_result("null record");
    const auto r = aviary::p2p::PeerRecord::decode_all(cbv(record, len));
    return bytes_result(encode_blobs({be(r.id, 4), aviary::Bytes(r.host.begin(), r.host.end()), be(r.port, 2),
                                      r.kem_pk, r.sig_pk, r.prekey, r.signature}));
  });
}

AviaryAddressBook aviary_address_book_new(void) {
  return value_call<AviaryAddressBook>(nullptr, [&]() -> AviaryAddressBook {
    return new aviary::p2p::AddressBook();
  });
}

AviaryAddressBook aviary_address_book_decode(const uint8_t* book, size_t len) {
  return value_call<AviaryAddressBook>(nullptr, [&]() -> AviaryAddressBook {
    if (!book && len) return nullptr;
    return new aviary::p2p::AddressBook(aviary::p2p::AddressBook::decode(cbv(book, len)));
  });
}

AviaryBufferResult aviary_address_book_encode(AviaryAddressBook b) {
  return buffer_call([&] {
    if (!b) return error_result("null address book");
    return bytes_result(as_book(b)->encode());
  });
}

int aviary_address_book_add(AviaryAddressBook b, const uint8_t* record, size_t len) {
  return value_call<int>(AVIARY_ERR_BAD_INPUT, [&]() -> int {
    if (!b || !record) return AVIARY_ERR_BAD_INPUT;
    as_book(b)->add(aviary::p2p::PeerRecord::decode_all(cbv(record, len))); return AVIARY_OK;
  });
}

int64_t aviary_address_book_merge(AviaryAddressBook b, const uint8_t* book, size_t len) {
  return value_call<int64_t>(-1, [&]() -> int64_t {
    if (!b) return -1;
    return static_cast<int64_t>(as_book(b)->merge(aviary::p2p::AddressBook::decode(cbv(book, len))));
  });
}

AviaryBufferResult aviary_address_book_get(AviaryAddressBook b, uint32_t id) {
  return buffer_call([&] {
    if (!b) return error_result("null address book");
    const auto* r = as_book(b)->get(id);
    if (!r) return error_result("address book: unknown peer");
    return bytes_result(r->encode());
  });
}

int aviary_address_book_contains(AviaryAddressBook b, uint32_t id) {
  return value_call<int>(0, [&]() -> int {
    return b && as_book(b)->contains(id) ? 1 : 0;
  });
}

uint64_t aviary_address_book_size(AviaryAddressBook b) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return b ? static_cast<uint64_t>(as_book(b)->size()) : 0;
  });
}

AviaryBufferResult aviary_address_book_records(AviaryAddressBook b) {
  return buffer_call([&] {
    if (!b) return error_result("null address book");
    std::vector<aviary::Bytes> parts;
    for (const auto& r : as_book(b)->all()) parts.push_back(r.encode());
    return bytes_result(encode_blobs(parts));
  });
}

void aviary_address_book_free(AviaryAddressBook b) { delete static_cast<aviary::p2p::AddressBook*>(b); }

AviaryBufferResult aviary_noise_identity_generate(void) {
  return buffer_call([&] {
    const auto id = aviary::p2p::NoiseSession::generate_identity();
    return bytes_result(encode_blobs({id.noise_static.public_key, id.noise_static.secret_key,
                                      id.sig.public_key, id.sig.secret_key}));
  });
}

AviaryNoiseSession aviary_noise_initiate(const uint8_t* identity, size_t identity_len,
                                         const uint8_t* prologue, size_t prologue_len) {
  return value_call<AviaryNoiseSession>(nullptr, [&]() -> AviaryNoiseSession {
    if (!identity) return nullptr;
    auto [session, msg0] = aviary::p2p::NoiseSession::begin_initiator(
        noise_identity(identity, identity_len), prologue_len ? owned(prologue, prologue_len) : aviary::Bytes{});
    return new NoiseBox{std::move(session), std::move(msg0)};
  });
}

AviaryNoiseSession aviary_noise_accept(const uint8_t* identity, size_t identity_len,
                                       const uint8_t* msg0, size_t msg0_len,
                                       const uint8_t* prologue, size_t prologue_len) {
  return value_call<AviaryNoiseSession>(nullptr, [&]() -> AviaryNoiseSession {
    if (!identity || !msg0) return nullptr;
    auto [session, msg1] = aviary::p2p::NoiseSession::accept_responder(
        noise_identity(identity, identity_len), owned(msg0, msg0_len),
        prologue_len ? owned(prologue, prologue_len) : aviary::Bytes{});
    return new NoiseBox{std::move(session), std::move(msg1)};
  });
}

AviaryBufferResult aviary_noise_handshake_message(AviaryNoiseSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null noise session");
    return bytes_result(as_noise(s)->handshake);
  });
}

AviaryBufferResult aviary_noise_complete_initiator(AviaryNoiseSession s, const uint8_t* msg1, size_t len) {
  return buffer_call([&] {
    if (!s || !msg1) return error_result("null noise session or message");
    return bytes_result(as_noise(s)->session.complete_initiator(owned(msg1, len)));
  });
}

int aviary_noise_complete_responder(AviaryNoiseSession s, const uint8_t* msg2, size_t len) {
  return value_call<int>(AVIARY_ERR, [&]() -> int {
    if (!s || !msg2) return AVIARY_ERR_BAD_INPUT;
    as_noise(s)->session.complete_responder(owned(msg2, len)); return AVIARY_OK;
  });
}

AviaryBufferResult aviary_noise_identity_proof(AviaryNoiseSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null noise session");
    return bytes_result(as_noise(s)->session.identity_proof());
  });
}

int aviary_noise_verify_identity_proof(AviaryNoiseSession s, const uint8_t* proof, size_t len) {
  return value_call<int>(AVIARY_ERR, [&]() -> int {
    if (!s || !proof) return AVIARY_ERR_BAD_INPUT;
    as_noise(s)->session.verify_identity_proof(owned(proof, len)); return AVIARY_OK;
  });
}

int aviary_noise_open(AviaryNoiseSession s) {
  return value_call<int>(0, [&]() -> int {
    return s && as_noise(s)->session.open() ? 1 : 0;
  });
}

AviaryBufferResult aviary_noise_peer_identity(AviaryNoiseSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null noise session");
    return bytes_result(as_noise(s)->session.peer_identity());
  });
}

AviaryBufferResult aviary_noise_peer_static(AviaryNoiseSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null noise session");
    return bytes_result(as_noise(s)->session.peer_static());
  });
}

AviaryBufferResult aviary_noise_handshake_hash(AviaryNoiseSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null noise session");
    const auto h = as_noise(s)->session.handshake_hash(); return bytes_result(aviary::Bytes(h.begin(), h.end()));
  });
}

AviaryBufferResult aviary_noise_encrypt(AviaryNoiseSession s, const uint8_t* plaintext, size_t len) {
  return buffer_call([&] {
    if (!s || (!plaintext && len)) return error_result("null noise session or plaintext");
    return bytes_result(as_noise(s)->session.encrypt(len ? owned(plaintext, len) : aviary::Bytes{}));
  });
}

AviaryBufferResult aviary_noise_decrypt(AviaryNoiseSession s, const uint8_t* record, size_t len) {
  return buffer_call([&] {
    if (!s || !record) return error_result("null noise session or record");
    return bytes_result(as_noise(s)->session.decrypt(owned(record, len)));
  });
}

void aviary_noise_free(AviaryNoiseSession s) { delete static_cast<NoiseBox*>(s); }

AviaryBufferResult aviary_admission_challenge(uint32_t epoch) {
  return buffer_call([&] {
    const auto c = aviary::p2p::make_admission_challenge(epoch);
    aviary::Bytes out = c.nonce;
    out.insert(out.end(), c.wire.begin(), c.wire.end());
    return bytes_result(out);
  });
}

AviaryBufferResult aviary_admission_answer(const uint8_t* policy, size_t policy_len,
                                           const uint8_t* credential, size_t credential_len,
                                           const uint8_t* challenge, size_t challenge_len) {
  return buffer_call([&] {
    if (!policy || !credential || !challenge) return error_result("null policy, credential or challenge");
    const auto p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    const auto cred = decode_credential(credential, credential_len);
    return bytes_result(aviary::p2p::answer_admission_challenge(p, cred, cbv(challenge, challenge_len)));
  });
}

int aviary_admission_granted(AviaryCredentialGate gate, uint32_t epoch, const uint8_t* nonce, size_t nonce_len,
                             const uint8_t* presentation, size_t presentation_len, uint64_t now) {
  return value_call<int>(0, [&]() -> int {
    if (!gate || !nonce || !presentation) return 0;
    return aviary::p2p::admission_granted(*as_gate(gate), epoch, cbv(nonce, nonce_len),
                                          cbv(presentation, presentation_len), now) ? 1 : 0;
  });
}

// -- Foreign components (C callbacks -> registry) -------------------------------

int aviary_registry_add_engine(const char* id, AviaryJustifyFn justify,
                                     AviaryVerifyFn verify, void* ctx, int grind_proof) {
  return value_call<int>(0, [&]() -> int {
    if (!id || !*id || !justify || !verify) return 0;
    aviary::node::register_foreign_engine(
        id,
        [justify, ctx](const aviary::Block& b) -> aviary::crypto::Bytes {
          const aviary::crypto::Bytes enc = b.encode();
          std::vector<std::uint8_t> out(AVIARY_MAX_JUSTIFICATION);
          size_t n = 0;
          if (justify(ctx, enc.data(), enc.size(), out.data(), out.size(), &n) != 1 || n > out.size())
            throw std::runtime_error("foreign justify refused");
          out.resize(n);
          return out;
        },
        [verify, ctx](const aviary::Block& b, aviary::crypto::ByteView j) -> bool {
          const aviary::crypto::Bytes enc = b.encode();
          return verify(ctx, enc.data(), enc.size(), j.data(), j.size()) == 1;
        },
        grind_proof != 0);
    return 1;
  });
}

int aviary_registry_add_proposer(const char* id, AviaryProposerFn fn, void* ctx) {
  return value_call<int>(0, [&]() -> int {
    if (!id || !*id || !fn) return 0;
    aviary::node::register_foreign_proposer(
        id, [fn, ctx](std::uint64_t height, std::uint32_t n) { return fn(ctx, height, n); });
    return 1;
  });
}

// -- Interop addresses ---------------------------------------------------------

AviaryBufferResult aviary_eth_address(const uint8_t* secret32) {
  return buffer_call([&] {
    auto a = aviary::interop::evm::address_from_secret(cbv(secret32, 32));
    return string_result(aviary::interop::evm::to_checksum_address(a));
  });
}
AviaryBufferResult aviary_btc_address(const uint8_t* secret32) {
  return buffer_call([&] {
    return string_result(aviary::interop::bitcoin::p2wpkh_address_from_secret(
        cbv(secret32, 32)));
  });
}
AviaryBufferResult aviary_sol_address(const uint8_t* ed_secret64) {
  return buffer_call([&] {
    require(ed_secret64 != nullptr, "null secret");
    aviary::interop::solana::Pubkey pk{};
    std::memcpy(pk.data(), ed_secret64 + 32, 32);  // libsodium sk = seed||pub
    return string_result(aviary::interop::solana::to_address(pk));
  });
}

// -- EVM smart-contract interaction --------------------------------------------

namespace {
aviary::interop::evm::Address evm_address(const uint8_t* p) {
  require(p != nullptr, "null address");
  aviary::interop::evm::Address a{};
  std::memcpy(a.data(), p, a.size());
  return a;
}
}  // namespace

AviaryBufferResult aviary_eth_erc20_transfer(const uint8_t* to20, uint64_t amount) {
  return buffer_call([&] {
    namespace abi = aviary::interop::abi;
    const aviary::interop::evm::Address to = evm_address(to20);
    auto data = abi::encode_call("transfer(address,uint256)",
                                 {abi::encode_address(to),
                                  abi::encode_uint(static_cast<aviary::codec::u128>(amount))});
    return bytes_result(data);
  });
}

AviaryBufferResult aviary_eth_selector(const char* signature) {
  return buffer_call([&] {
    require(signature != nullptr, "null signature");
    return bytes_result(aviary::interop::abi::selector(signature));
  });
}

AviaryBufferResult aviary_eth_sign_legacy(
    uint64_t nonce, uint64_t gas_price, uint64_t gas_limit, const uint8_t* to20,
    int has_to, uint64_t value, const uint8_t* data, size_t data_len,
    uint64_t chain_id, const uint8_t* secret32) {
  return buffer_call([&] {
    aviary::interop::evm::LegacyTx tx;
    tx.nonce = nonce;
    tx.gas_price = static_cast<aviary::codec::u128>(gas_price);
    tx.gas_limit = gas_limit;
    if (has_to) {
      tx.to = evm_address(to20);
    }
    tx.value = static_cast<aviary::codec::u128>(value);
    if (data != nullptr && data_len > 0) tx.data = owned(data, data_len);
    tx.chain_id = chain_id;
    auto st = aviary::interop::evm::sign(tx, cbv(secret32, 32));
    return bytes_result(st.raw);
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

}  // extern "C"
