#include <utility>
#include <vector>

#include "blobs.hpp"
#include "chain_box.hpp"
#include "aviary/account_state.hpp"
#include "aviary/bft_engine.hpp"
#include "aviary/consensus.hpp"
#include "aviary/dynamic_subchain.hpp"
#include "aviary/light_client.hpp"
#include "aviary/proofs.hpp"
#include "aviary/subchain.hpp"
#include "aviary/types.hpp"

using namespace aviary::abi;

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
    require(lc != nullptr, "null argument");
    return as_lc(lc)->accept(aviary::BlockHeader::decode_all(cbv(header, header_len)),
                             aviary::consensus::CommitCertificate::decode_all(cbv(certificate, certificate_len))).ok ? 1 : 0;
  });
}

int aviary_light_client_accept_skipping(AviaryLightClient lc, const uint8_t* header, size_t header_len,
                                              const uint8_t* certificate, size_t certificate_len,
                                              const uint8_t* validators, size_t validators_len) {
  return value_call<int>(0, [&]() -> int {
    require(lc != nullptr, "null argument");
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
    require(lc != nullptr, "null light client");
    return bytes_result(as_lc(lc)->tip().encode());
  });
}

AviaryBufferResult aviary_light_client_validators(AviaryLightClient lc) {
  return buffer_call([&] {
    require(lc != nullptr, "null light client");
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
    require(c && validator_pks && validator_powers && validator_count != 0, "null chain or empty validator set");
    auto* bft = dynamic_cast<aviary::consensus::BftEngine*>(as_chain(c)->engine.get());
    if (!bft) return refuse(0, "chain: engine is not BFT");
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
    require(c != nullptr, "null chain");
    auto* bft = dynamic_cast<aviary::consensus::BftEngine*>(as_chain(c)->engine.get());
    if (!bft) return error_result("chain: engine is not BFT");
    return bytes_result(bft->validators().encode());
  });
}

AviaryBufferResult aviary_chain_child_tip(AviaryChain c, uint64_t child_chain_id) {
  return buffer_call([&] {
    require(c != nullptr, "null chain");
    const aviary::SubchainRegistry* reg = as_chain(c)->engine->ledger().subchains();
    const aviary::DynamicSubchainRegistry* dyn = as_chain(c)->engine->ledger().dynamic_subchains();
    if (!reg && !dyn) return error_result("chain: not a parent (no subchain policy)");
    const aviary::BlockHeader* tip = reg ? reg->tip_of(child_chain_id) : dyn->tip_of(child_chain_id);
    if (!tip) return error_result("chain: child not registered", AVIARY_ERR_NOT_FOUND);
    return bytes_result(tip->encode());
  });
}

AviaryBufferResult aviary_chain_subchain_hop(AviaryChain c, uint64_t child_chain_id) {
  return buffer_call([&] {
    require(c != nullptr, "null chain");
    const aviary::SubchainRegistry* reg = as_chain(c)->engine->ledger().subchains();
    if (!reg && as_chain(c)->engine->ledger().dynamic_subchains())
      return error_result("chain: a dynamic parent proves a child with aviary_chain_child_proof");
    if (!reg) return error_result("chain: not a parent (no subchain policy)");
    return bytes_result(reg->hop(child_chain_id).encode());
  });
}

AviaryBufferResult aviary_chain_prove_account(AviaryChain c, const uint8_t* address) {
  return buffer_call([&] {
    require(c != nullptr, "null chain");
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
    require(parent_subchain_root && proof, "null argument");
    return aviary::verify_subchain_proof(to_hash32(parent_subchain_root),
                                               aviary::SubchainProof::decode_all(cbv(proof, proof_len))) ? 1 : 0;
  });
}
