#include <utility>

#include "blobs.hpp"
#include "chain_box.hpp"
#include "aviary/crypto.hpp"
#include "aviary/custody_signing.hpp"
#include "aviary/keyring.hpp"
#include "aviary/ledger.hpp"
#include "aviary/observability/events.hpp"
#include "aviary/proofs.hpp"
#include "aviary/record_state.hpp"
#include "aviary/secret.hpp"
#include "aviary/state.hpp"
#include "aviary/types.hpp"

using namespace aviary::abi;

namespace {
aviary::custody::KeyStore* as_ks(AviaryKeyStore k) {
  return object<aviary::custody::KeyStore>(k);
}
}  // namespace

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
}  // namespace

uint64_t aviary_chain_chain_id(AviaryChain c) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return c ? as_chain(c)->engine->ledger().spec().chain_id : 0;
  });
}

AviaryBufferResult aviary_chain_state_root(AviaryChain c) {
  return buffer_call([&] {
    require(c != nullptr, "null chain");
    const aviary::Hash r = as_chain(c)->engine->ledger().state().state_root();
    return bytes_result(aviary::Bytes(r.begin(), r.end()));
  });
}

AviaryBufferResult aviary_address_of(const uint8_t* public_key, size_t public_key_len) {
  return buffer_call([&] {
    if (!public_key || public_key_len == 0) return error_result("empty public key", AVIARY_ERR_BAD_INPUT);
    const aviary::Hash a = aviary::crypto::address_of(cbv(public_key, public_key_len));
    return bytes_result(aviary::Bytes(a.begin(), a.end()));
  });
}

AviaryBufferResult aviary_record_write_encode(uint64_t nonce, const uint8_t* key, uint8_t op,
                                              const uint8_t* value, size_t value_len) {
  return buffer_call([&] {
    require(key != nullptr, "null key");
    return bytes_result(aviary::RecordStateMachine::encode_write(record_write(nonce, key, op, value, value_len)));
  });
}

AviaryBufferResult aviary_record_tx_sign(uint64_t chain_id, uint64_t nonce, const uint8_t* key, uint8_t op,
                                         const uint8_t* value, size_t value_len, const uint8_t* secret,
                                         size_t secret_len) {
  return buffer_call([&] {
    require(key && secret, "null key or secret");
    if (secret_len != 64) return error_result("ed25519 secret must be 64 bytes (seed || public)", AVIARY_ERR_BAD_INPUT);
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
    require(c != nullptr, "null chain");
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
    require(c && key, "null chain or key");
    const auto* rs = as_records(c);
    if (!rs) return error_result("chain: not a record-model chain");
    const auto* rec = rs->record(to_hash32(key));
    if (!rec) return error_result("chain: no such record", AVIARY_ERR_NOT_FOUND);
    return bytes_result(record_bytes(nullptr, rec->owner, rec->version, rec->value));
  });
}

uint64_t aviary_chain_record_nonce(AviaryChain c, const uint8_t* address) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    require(c && address, "null argument");
    const auto* rs = as_records(c);
    if (!rs) return refuse(0, "chain: not a record-model chain");
    const auto* srs = as_box(c)->staged
        ? dynamic_cast<const aviary::RecordStateMachine*>(as_box(c)->staged.get()) : nullptr;
    return (srs ? srs : rs)->nonce(to_hash32(address));
  });
}

AviaryBufferResult aviary_chain_prove_record(AviaryChain c, const uint8_t* key) {
  return buffer_call([&] {
    require(c && key, "null chain or key");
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
    require(ks && from && key, "null key store, author or key");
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
    require(key && public_key && secret && public_len != 0 && secret_len != 0, "null key or hybrid key pair");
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
