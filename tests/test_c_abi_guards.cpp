#include <cstdint>
#include <string>

#include "c_abi_support.hpp"
#include "check.hpp"

using namespace cabi;

namespace {
const std::uint8_t* const kNone = nullptr;

AviaryChain record_chain() {
  const auto [pub, sec] = bls(0x61);
  const std::uint64_t power = 1;
  const Bytes genesis = take(aviary_genesis_build(41, 1, 1, 2, nullptr, nullptr, 0, pub.data(), &power, 1));
  const Bytes blueprint = take(aviary_blueprint_encode("bft", "record", "", nullptr, 0));
  const Bytes bound =
      take(aviary_genesis_commit_blueprint(genesis.data(), genesis.size(), blueprint.data(), blueprint.size()));
  return aviary_chain_assemble(bound.data(), bound.size(), 0, pub.data(), pub.size(), sec.data(), sec.size());
}

Bytes new_secret() {
  AviaryNode node = aviary_node_new(1);
  const Bytes secret = take(aviary_node_new_account(node));
  aviary_node_free(node);
  return secret;
}

Bytes record_tx(const Bytes& secret, std::uint64_t nonce) {
  const Bytes key(32, static_cast<std::uint8_t>(nonce + 1));
  const Bytes value(10, 7);
  return take(aviary_record_tx_sign(41, nonce, key.data(), 0, value.data(), value.size(), secret.data(), secret.size()));
}

bool submit(AviaryChain chain, const Bytes& block) {
  const Bytes certificate = take(aviary_chain_certify(chain, block.data(), block.size()));
  return aviary_chain_submit(chain, block.data(), block.size(), certificate.data(), certificate.size()) == 1;
}

bool refused(AviaryBufferResult r) { return !take_error(r).empty(); }
}  // namespace

int main() {
  CHECK(aviary_init() == AVIARY_OK);

  std::printf("== null handles and pointers are refused, never followed ==\n");
  {
    const Bytes some(64, 1);
    CHECK(refused(aviary_hash(kNone, 5)));
    CHECK(!refused(aviary_hash(kNone, 0)));
    CHECK(refused(aviary_header_hash(1, 1, 1, kNone, 1, kNone, kNone, kNone, 0)));
    CHECK(refused(aviary_tx_encode(1, 1, 1, 0, kNone, 4, kNone, 4, kNone, 4)));
    CHECK(refused(aviary_account_address(kNone, 32)));
    CHECK(refused(aviary_node_new_account(nullptr)));
    CHECK(aviary_node_credit(nullptr, some.data(), 1) != AVIARY_OK);
    CHECK(aviary_node_balance(nullptr, some.data()) == 0);
    CHECK(aviary_node_height(nullptr) == 0);
    CHECK(refused(aviary_node_state_root(nullptr)));
    CHECK(refused(aviary_node_snapshot(nullptr)));
    CHECK(refused(aviary_node_metrics(nullptr)));
    CHECK(aviary_keystore_unlocked(nullptr) == 0);
    CHECK(aviary_keystore_unlock(nullptr, "x") != 0);
    CHECK(refused(aviary_keystore_reveal(nullptr, some.data())));
    CHECK(refused(aviary_keystore_serialise(nullptr)));
    CHECK(aviary_keystore_load(kNone, 10) == nullptr);
    CHECK(refused(aviary_portable_seal_passphrase(kNone, 32, kNone, 64, nullptr, 1, 8192)));
    CHECK(refused(aviary_threshold_share_info(kNone, 10)));
    CHECK(aviary_threshold_ceremony_new(kNone, kNone, 0, kNone, 66) == nullptr);
    CHECK(refused(aviary_threshold_sign(nullptr, some.data(), some.size(), kNone)));
    CHECK(aviary_threshold_verify_share(nullptr, 1, kNone, kNone) == 0);
    CHECK(refused(aviary_threshold_aggregate(nullptr, nullptr, kNone, 2)));
    CHECK(aviary_sealed_mempool_size(nullptr) == 0);
    CHECK(aviary_sealed_mempool_add(nullptr, some.data(), some.size()) == 0);
    CHECK(refused(aviary_sealed_mempool_reveal(nullptr, some.data(), some.size(), 1)));
    CHECK(refused(aviary_genesis_build(1, 1, 1, 0, kNone, nullptr, 2, kNone, nullptr, 1)));
    CHECK(aviary_verify_state_proof(kNone, some.data(), some.size()) == 0);
    CHECK(aviary_verify_tx_inclusion(kNone, some.data(), some.size()) == 0);
    CHECK(refused(aviary_eth_address(kNone)));
    CHECK(refused(aviary_btc_address(kNone)));
    CHECK(refused(aviary_sol_address(kNone)));
    CHECK(refused(aviary_eth_erc20_transfer(kNone, 1)));
    CHECK(refused(aviary_eth_selector(nullptr)));
    CHECK(refused(aviary_eth_sign_legacy(0, 1, 21000, kNone, 1, 1, kNone, 0, 1, some.data())));
    aviary_node_free(nullptr);
    aviary_keystore_free(nullptr);
    aviary_chain_free(nullptr);
    aviary_net_node_free(nullptr);
    aviary_chain_tree_free(nullptr);
    aviary_buffer_free(nullptr);
    aviary_str_free(nullptr);
  }

  const Bytes secret = new_secret();

  std::printf("== a block from elsewhere only removes the transactions it settled ==\n");
  {
    AviaryChain ours = record_chain();
    AviaryChain theirs = record_chain();
    const Bytes first = record_tx(secret, 0);
    const Bytes second = record_tx(secret, 1);
    CHECK(!refused(aviary_chain_add_tx(theirs, first.data(), first.size())));
    CHECK(!refused(aviary_chain_add_tx(ours, first.data(), first.size())));
    CHECK(!refused(aviary_chain_add_tx(ours, second.data(), second.size())));
    const Bytes block = take(aviary_chain_propose(theirs, 2));
    CHECK(submit(ours, block));
    CHECK(aviary_chain_pending_count(ours) == 1);
    const std::string events = take_text(aviary_chain_drain_events(ours));
    CHECK(events.find("\"mempool_size\":1") != std::string::npos);
    CHECK(submit(ours, take(aviary_chain_propose(ours, 3))));
    CHECK(aviary_chain_pending_count(ours) == 0);
    CHECK(aviary_chain_height(ours) == 2);
    aviary_chain_free(ours);
    aviary_chain_free(theirs);
  }

  std::printf("== a refused proposal keeps the pending transactions ==\n");
  {
    AviaryChain chain = record_chain();
    const Bytes tx = record_tx(secret, 0);
    CHECK(!refused(aviary_chain_add_tx(chain, tx.data(), tx.size())));
    CHECK(submit(chain, take(aviary_chain_propose(chain, 50))));
    const Bytes next = record_tx(secret, 1);
    CHECK(!refused(aviary_chain_add_tx(chain, next.data(), next.size())));
    (void)take_error(aviary_chain_propose(chain, 0));
    CHECK(aviary_chain_pending_count(chain) == 1);
    aviary_chain_free(chain);
  }

  std::printf("== events nobody drains are bounded and the loss is counted ==\n");
  {
    AviaryChain chain = record_chain();
    const Bytes block = take(aviary_chain_propose(chain, 2));
    CHECK(submit(chain, block));
    for (int i = 0; i < 17000; ++i) (void)aviary_chain_submit(chain, block.data(), block.size(), nullptr, 0);
    const std::string metrics = take_text(aviary_chain_metrics(chain));
    CHECK(metrics.find("aviary_events_dropped_total 617") != std::string::npos);
    const std::string events = take_text(aviary_chain_drain_events(chain));
    CHECK(events.find("block_finalized") == std::string::npos);
    CHECK(events.size() > 2 && events.size() < 8u * 1024u * 1024u);
    CHECK(take_text(aviary_chain_drain_events(chain)) == "[]");
    aviary_chain_free(chain);
  }
  return bctest::summary();
}
