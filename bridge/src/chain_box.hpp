#pragma once

#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "abi.hpp"
#include "aviary/block_store.hpp"
#include "aviary/chain_assembler.hpp"
#include "aviary/consensus.hpp"
#include "aviary/crypto.hpp"
#include "aviary/observability/event_bus.hpp"
#include "aviary/observability/event_log.hpp"
#include "aviary/observability/events.hpp"
#include "aviary/observability/metrics.hpp"
#include "aviary/state.hpp"
#include "aviary/types.hpp"

namespace aviary::abi {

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
inline ChainBox* as_box(AviaryChain c) { return object<ChainBox>(c); }
inline aviary::node::AssembledChain* as_chain(AviaryChain c) { return &as_box(c)->chain; }

}  // namespace aviary::abi
