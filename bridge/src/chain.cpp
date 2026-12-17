#include <string>
#include <utility>

#include "blobs.hpp"
#include "chain_box.hpp"
#include "aviary/assurance.hpp"
#include "aviary/chain_assembler.hpp"
#include "aviary/chain_blueprint.hpp"
#include "aviary/consensus.hpp"
#include "aviary/crypto.hpp"
#include "aviary/foreign_engine.hpp"
#include "aviary/genesis.hpp"
#include "aviary/pos_engine.hpp"
#include "aviary/pow_engine.hpp"
#include "aviary/secret.hpp"
#include "aviary/types.hpp"
#include "aviary/vrf_pos.hpp"

using namespace aviary::abi;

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
      default: return error_result("registry: unknown kind (0 engines, 1 states, 2 proposers)", AVIARY_ERR_BAD_INPUT);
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
    else return error_result("genesis: state_model must be 0 (account), 1 (utxo) or 2 (record)", AVIARY_ERR_BAD_INPUT);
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
      default: return error_result("genesis: assurance_level must be 1, 2 or 3", AVIARY_ERR_BAD_INPUT);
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
    require(c != nullptr, "null chain");
    return bytes_result(as_chain(c)->blueprint.encode());
  });
}

AviaryBufferResult aviary_chain_propose(AviaryChain c, uint64_t timestamp) {
  return buffer_call([&] {
    return bytes_result(as_chain(c)->engine->propose(as_box(c)->pending, timestamp).encode());
  });
}

AviaryBufferResult aviary_chain_seal(AviaryChain c, const uint8_t* block,
                                                 size_t block_len) {
  return buffer_call([&] {
    require(c != nullptr, "null chain");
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
    require(c != nullptr, "null chain");
    auto* pow = dynamic_cast<aviary::consensus::PowEngine*>(as_chain(c)->engine.get());
    if (!pow) return error_result("chain: engine is not proof-of-work");
    aviary::Block b = aviary::Block::decode_all(cbv(block, block_len));
    if (!pow->mine(b)) return error_result("chain: no solving nonce found within the bound");
    return bytes_result(b.encode());
  });
}

int aviary_chain_submit(AviaryChain c, const uint8_t* block, size_t block_len,
                              const uint8_t* justification, size_t justification_len) {
  return value_call<int>(0, [&]() -> int {
    const aviary::Block b = aviary::Block::decode_all(cbv(block, block_len));
    const aviary::crypto::ByteView proof = cbv(justification, justification_len);
    const aviary::BlockError verdict = as_chain(c)->engine->submit(b, proof);
    if (verdict.ok) as_box(c)->keep(b, proof);
    void_call([&] { as_box(c)->report(b, verdict.ok); });
    clear_failure();
    return verdict.ok ? 1 : refuse(0, verdict.error);
  });
}
AviaryBufferResult aviary_chain_drain_events(AviaryChain c) {
  return buffer_call([&] {
    require(c != nullptr, "null chain");
    return string_result(as_box(c)->log->drain_json());
  });
}
void aviary_chain_set_event_hook(AviaryChain c, AviaryEventFn fn, void* ctx) {
  void_call([&] {
    if (!fn) { as_box(c)->log->set_hook(nullptr); return; }
    as_box(c)->log->set_hook([fn, ctx](const std::string& json) { fn(ctx, json.data(), json.size()); });
  });
}
AviaryBufferResult aviary_chain_metrics(AviaryChain c) {
  return buffer_call([&] {
    require(c != nullptr, "null chain");
    as_box(c)->metrics.gauge("aviary_chain_height", "current finalized height")
        .set(static_cast<std::int64_t>(as_chain(c)->engine->height()));
    as_box(c)->log->report(as_box(c)->metrics);
    return string_result(as_box(c)->metrics.prometheus_text());
  });
}
