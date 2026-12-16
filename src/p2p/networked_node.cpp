#include "aviary/networked_node.hpp"

#include "aviary/observability/events.hpp"

#include <deque>

#include "aviary/wire.hpp"

namespace aviary::p2p {

namespace {
codec::ByteView view(const Bytes& b) { return codec::ByteView(b.data(), b.size()); }
}  // namespace

NetworkedNode::Outbound NetworkedNode::emit(const consensus::RoundDriver::Output& out) {
  Outbound o;
  o.timeouts = out.timeouts;

  // The round driver expects to receive its OWN messages back (its vote counting
  // happens on delivery, not on broadcast). Over gossip we send to peers but
  // never to ourselves, so we self-deliver each of our broadcasts here - feeding
  // it to our own driver AND originating it to the mesh. Self-delivery can emit
  // further broadcasts (e.g. our own prevote lets us reach a precommit), so we
  // drain a work-list to a fixpoint.
  std::deque<wire::Message> pending(out.broadcasts.begin(), out.broadcasts.end());
  while (!pending.empty()) {
    wire::Message m = std::move(pending.front());
    pending.pop_front();
    const SharedBytes payload(m.encode());

    auto relays = gossip_.originate(payload);  // marks seen -> peers' echoes dedup
    o.relays.insert(o.relays.end(), relays.begin(), relays.end());
    remember(payload);  // catch-up log for links that (re)connect later

    consensus::RoundDriver::Output more = driver_.deliver_own(wire::as_consensus(m));
    for (auto& mm : more.broadcasts) pending.push_back(std::move(mm));
    for (const auto& t : more.timeouts) o.timeouts.push_back(t);
  }
  return o;
}

void NetworkedNode::report_progress() {
  const BlockHeader& tip = ledger_->tip();
  if (tip.height <= reported_height_) return;
  reported_height_ = tip.height;
  std::uint64_t txs = 0;
  if (driver_.certificate()) {
    if (const Block* b = driver_.committed_block()) txs = b->transactions.size();
  }
  bus_.publish(observe::BlockFinalized{tip.height, tip.hash(), tip.state_root, txs});
  metrics_.gauge("aviary_chain_height", "current finalized height").set(static_cast<std::int64_t>(tip.height));
  metrics_.counter("aviary_blocks_finalized_total", "blocks finalized").inc();
  metrics_.counter("aviary_transactions_total", "transactions applied").inc(txs);
}

std::string NetworkedNode::metrics_text() {
  metrics_.gauge("aviary_chain_height", "current finalized height").set(static_cast<std::int64_t>(ledger_->tip().height));
  log_.report(metrics_);
  return metrics_.prometheus_text();
}

NetworkedNode::Outbound NetworkedNode::start() {
  Outbound o = emit(driver_.start());
  report_progress();
  return o;
}

NetworkedNode::Outbound NetworkedNode::on_gossip(std::uint32_t from, const Bytes& payload) {
  metrics_.counter("aviary_gossip_received_total", "gossip payloads received").inc();
  // A banned peer is silenced, and a message that already came through here is
  // dropped: that bounds the traffic, and the driver sees each message once.
  const std::optional<SharedBytes> fresh = gossip_.accept(from, payload);
  if (!fresh) {
    metrics_.counter("aviary_gossip_dropped_total", "gossip payloads dropped (banned or seen)").inc();
    return {};
  }

  Outbound o;
  // Only a message that held up is relayed, so garbage stops at the first node.
  try {
    const wire::Message m = wire::Message::decode_all(view(payload));
    if (m.type != wire::MessageType::kConsensus) {
      o.relays = gossip_.relay(from, *fresh);
    } else {
      using Verdict = consensus::RoundDriver::Output::Verdict;
      const consensus::RoundDriver::Output result = driver_.deliver(wire::as_consensus(m));
      if (result.verdict != Verdict::kDropped) o.relays = gossip_.relay(from, *fresh);
      if (result.verdict == Verdict::kAccepted) remember(*fresh);
      Outbound produced = emit(result);
      o.relays.insert(o.relays.end(), produced.relays.begin(), produced.relays.end());
      o.timeouts = std::move(produced.timeouts);
    }
  } catch (...) {
    // Undecodable: a peer that keeps sending garbage crosses the ban threshold.
    o.relays.clear();
    if (gossip_.penalize(from)) metrics_.counter("aviary_peers_banned_total", "peers banned").inc();
  }
  metrics_.counter("aviary_gossip_relayed_total", "gossip relays sent").inc(o.relays.size());
  report_progress();
  return o;
}

void NetworkedNode::remember(const SharedBytes& payload) {
  replay_.push_back(payload);
  replay_bytes_ += payload.size();
  while (replay_bytes_ > kMaxReplayBytes && replay_.size() > 1) {
    replay_bytes_ -= replay_.front().size();
    replay_.pop_front();
  }
}

NetworkedNode::Outbound NetworkedNode::advance() {
  replay_.clear();
  replay_bytes_ = 0;
  Outbound o = emit(driver_.advance());
  report_progress();
  return o;
}
NetworkedNode::Outbound NetworkedNode::on_timeout(consensus::Step step, std::uint32_t round) {
  metrics_.counter("aviary_consensus_timeouts_total", "consensus timeouts fired").inc();
  Outbound o = emit(driver_.on_timeout(step, round));
  report_progress();
  return o;
}

}  // namespace aviary::p2p
