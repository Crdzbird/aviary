#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "aviary/consensus.hpp"
#include "aviary/gossip.hpp"
#include "aviary/observability/event_bus.hpp"
#include "aviary/observability/event_log.hpp"
#include "aviary/observability/metrics.hpp"
#include "aviary/ledger.hpp"
#include "aviary/round_driver.hpp"

/// A runnable validator node (ARCHITECTURE section 7/section 9): the assembly that ties the
/// consensus driver to the gossip overlay over its own ledger. It is the first
/// object that behaves like a whole validator - everything below (round state
/// machine, BLS votes, commit certificates, mesh flooding, dedup) is a component
/// it wires together.
///
/// It bridges two seams: a consensus [RoundDriver] that emits/consumes
/// `wire::ConsensusMsg`, and a [GossipOverlay] that floods opaque bytes across a
/// partial mesh. A consensus broadcast becomes a gossip origination; a gossip
/// delivery (deduped by content hash) feeds the driver AND relays onward. So
/// consensus runs over a realistic relayed network instead of magic broadcast - 
/// which is what lets it show relay tolerance (a validator reaches quorum via
/// hops) and partition tolerance (a connected >=quorum majority still finalizes).
///
/// Still a pure input/output object (no clock/socket): it returns the gossip
/// relays to send and the timeouts to arm; the caller wires them to a real
/// socket + timer or an in-memory harness. Swapping that transport for real TCP
/// + the mutually-authenticated secure session is then a mechanical change.
namespace aviary::p2p {

class NetworkedNode {
 public:
  /// What the node wants done after processing an input.
  struct Outbound {
    std::vector<GossipOverlay::Relay> relays;                     ///< gossip: (peer, bytes)
    std::vector<consensus::RoundDriver::TimeoutRequest> timeouts;  ///< timers to arm
  };

  NetworkedNode(std::uint64_t chain_id, consensus::ValidatorSet vset, std::uint32_t me,
                crypto::KeyPair bls_key, std::unique_ptr<Ledger> ledger,
                std::uint64_t timestamp)
      : ledger_(std::move(ledger)),
        driver_(chain_id, std::move(vset), me, std::move(bls_key), ledger_.get(), timestamp),
        gossip_(me) {}

  std::uint32_t id() const { return gossip_.self(); }
  /// Parent chains: anchors to include when this node proposes (see RoundDriver).
  void set_anchors(std::vector<Anchor> anchors) { driver_.set_anchors(std::move(anchors)); }
  /// The transactions this node proposes at the current height (see RoundDriver).
  void set_transactions(std::vector<Transaction> txs) { driver_.set_transactions(std::move(txs)); }
  /// Coordinated validator-set change (see RoundDriver::schedule_validator_set).
  void schedule_validator_set(consensus::ValidatorSet next) { driver_.schedule_validator_set(std::move(next)); }
  /// The validator set in force for the next height.
  const consensus::ValidatorSet& validators() const { return driver_.validators(); }
  void add_peer(std::uint32_t peer) { gossip_.add_peer(peer); }

  /// Begin consensus (StartRound(0)); consensus broadcasts are gossiped.
  Outbound start();

  /// Handle a gossip payload received from peer [from]. If new, feed the driver,
  /// relay it onward, and gossip any resulting consensus messages; if already
  /// seen, drop.
  Outbound on_gossip(std::uint32_t from, const Bytes& payload);

  /// Fire a previously-armed consensus timeout.
  Outbound on_timeout(consensus::Step step, std::uint32_t round);
  /// After committing, roll into the next height (see RoundDriver::advance):
  /// the catch-up log restarts and the new height's StartRound(0) actions are
  /// gossiped. Precondition: committed().
  Outbound advance();

  bool committed() const { return driver_.committed(); }
  std::uint64_t height() const { return driver_.height(); }
  const Ledger& ledger() const { return *ledger_; }

  /// Whether a peer has been banned for misbehavior (e.g. repeated garbage).
  bool peer_banned(std::uint32_t peer) const { return gossip_.banned(peer); }

  /// Every unique consensus payload this node has originated or accepted for the
  /// current height, in arrival order. A transport replays this to a peer whose
  /// link (re)establishes after consensus started - reconnect catch-up. Votes
  /// lost on a dead socket are never re-flooded by gossip (dedup), so without
  /// this a healed partition stays stalled: neither side can reach quorum, and
  /// Tendermint can't even change rounds without 2f+1 crossing the cut. The
  /// receiver's dedup makes replay idempotent. Holds one height's messages, and
  /// at most kMaxReplayBytes of them: past that the oldest are forgotten.
  const std::deque<SharedBytes>& replay_log() const { return replay_; }
  static constexpr std::size_t kMaxReplayBytes = 64u << 20;
  /// Chain events (block_finalized per committed height) as a JSON array,
  /// emptying the buffer.
  std::string drain_events_json() { return log_.drain_json(); }
  /// Receives each event synchronously as it happens; while set, nothing is
  /// buffered. An empty function restores buffering.
  void set_event_hook(observe::JsonEventLog::Hook hook) { log_.set_hook(std::move(hook)); }
  /// Prometheus text: chain height, blocks finalized, gossip received,
  /// relayed and dropped, timeouts fired, peers banned.
  std::string metrics_text();

 private:
  Outbound emit(const consensus::RoundDriver::Output& out);  // driver output -> gossip + timeouts

  std::unique_ptr<Ledger> ledger_;
  consensus::RoundDriver driver_;
  GossipOverlay gossip_;
  void remember(const SharedBytes& payload);
  std::deque<SharedBytes> replay_;  // unique consensus payloads this height (catch-up)
  std::size_t replay_bytes_ = 0;
  void report_progress();
  observe::EventBus bus_;
  observe::MetricsRegistry metrics_;
  observe::JsonEventLog log_{bus_};
  std::uint64_t reported_height_ = 0;
};

}  // namespace aviary::p2p
