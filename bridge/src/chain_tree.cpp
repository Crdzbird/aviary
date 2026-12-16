#include <cstdlib>
#include <exception>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "blobs.hpp"
#include "aviary/chain_blueprint.hpp"
#include "aviary/chain_tree.hpp"
#include "aviary/codec.hpp"
#include "aviary/consensus.hpp"
#include "aviary/genesis.hpp"
#include "aviary/subchain.hpp"
#include "aviary/types.hpp"

using namespace aviary::abi;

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
