#include <string>
#include <utility>

#include "abi.hpp"
#include "aviary/crypto.hpp"
#include "aviary/custody_signing.hpp"
#include "aviary/keyring.hpp"
#include "aviary/node/demo_node.hpp"
#include "aviary/secret.hpp"
#include "aviary/types.hpp"

using namespace aviary::abi;

namespace {
aviary::node::DemoNode* as_node(AviaryNode n) {
  return object<aviary::node::DemoNode>(n);
}

aviary::custody::KeyStore* as_ks(AviaryKeyStore k) {
  return object<aviary::custody::KeyStore>(k);
}
}  // namespace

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
  void_call([&] { as_node(node)->credit(to_hash32(address), static_cast<aviary::codec::u128>(amount)); });
  return aviary_last_status();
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
    require(node && address, "null argument");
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
    require(node && tx, "null node or transaction");
    const aviary::crypto::Hash id = as_node(node)->submit_encoded(cbv(tx, tx_len));
    return bytes_result(id.data(), id.size());
  });
}
AviaryBufferResult aviary_node_submit_transfer_keystore(AviaryNode node, AviaryKeyStore ks,
                                                        const uint8_t* from, const uint8_t* to,
                                                        uint64_t amount, uint64_t nonce, uint64_t fee) {
  return buffer_call([&] {
    require(node && ks && from && to, "null node, keystore or address");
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
    require(blob != nullptr, "null argument");
    return aviary::node::DemoNode::restore(cbv(blob, len)).release();
  });
}
AviaryNode aviary_node_restore_replay(const uint8_t* blob, size_t len) {
  return value_call<AviaryNode>(nullptr, [&]() -> AviaryNode {
    require(blob != nullptr, "null argument");
    return aviary::node::DemoNode::restore(cbv(blob, len), true).release();
  });
}
AviaryBufferResult aviary_node_block_at(AviaryNode node, uint64_t height) {
  return buffer_call([&] {
    return bytes_result(as_node(node)->block_at(height).encode());
  });
}
uint64_t aviary_node_prune(AviaryNode node, uint64_t height) {
  return value_call<uint64_t>(0, [&]() -> uint64_t { return as_node(node)->prune(height); });
}
void aviary_node_set_event_hook(AviaryNode node, AviaryEventFn fn, void* ctx) {
  void_call([&] {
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
