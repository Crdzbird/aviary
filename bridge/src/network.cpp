#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "blobs.hpp"
#include "aviary/account_state.hpp"
#include "aviary/codec.hpp"
#include "aviary/crypto.hpp"
#include "aviary/genesis.hpp"
#include "aviary/networked_node.hpp"
#include "aviary/record_state.hpp"
#include "aviary/round_state.hpp"
#include "aviary/secure_session.hpp"
#include "aviary/types.hpp"

using namespace aviary::abi;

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
