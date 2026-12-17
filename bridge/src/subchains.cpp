#include <string>

#include "blobs.hpp"
#include "chain_box.hpp"
#include "aviary/bft_engine.hpp"
#include "aviary/codec.hpp"
#include "aviary/consensus.hpp"
#include "aviary/dynamic_subchain.hpp"
#include "aviary/genesis.hpp"
#include "aviary/subchain.hpp"
#include "aviary/types.hpp"

using namespace aviary::abi;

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
    if (validator_count > 0 && (!validator_pks || !validator_powers)) return error_result("registration: null validators", AVIARY_ERR_BAD_INPUT);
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
    if (!parent_genesis_hash) return error_result("binding: null parent genesis hash", AVIARY_ERR_BAD_INPUT);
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
    require(c != nullptr, "null chain");
    return bytes_result(as_chain(c)->engine->propose_anchored(as_box(c)->pending, timestamp, decode_anchors(cbv(anchors, anchors_len))).encode());
  });
}

AviaryBufferResult aviary_chain_certify(AviaryChain c, const uint8_t* block, size_t block_len) {
  return buffer_call([&] {
    require(c != nullptr, "null chain");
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
