#include <memory>
#include <optional>
#include <vector>

#include "aviary/account_state.hpp"
#include "aviary/networked_node.hpp"
#include "aviary/round_driver.hpp"
#include "aviary/version.hpp"
#include "check.hpp"

using namespace aviary;
using namespace aviary::consensus;
using Verdict = RoundDriver::Output::Verdict;

namespace {
constexpr std::uint64_t kChain = 42;
constexpr std::uint32_t kValidators = 4;

crypto::ByteView view(const Bytes& b) { return {b.data(), b.size()}; }

crypto::KeyPair key_of(std::uint32_t i) {
  const Bytes ikm(32, static_cast<std::uint8_t>(0x50 + i));
  return crypto::bls_keygen_from_ikm(view(ikm));
}

ValidatorSet validators() {
  std::vector<Validator> set;
  for (std::uint32_t i = 0; i < kValidators; ++i) set.push_back(Validator{key_of(i).public_key, 1});
  return ValidatorSet(std::move(set));
}

std::unique_ptr<Ledger> fresh_ledger() {
  auto genesis = std::make_unique<AccountStateMachine>();
  genesis->credit_genesis(Hash{}, 1000);
  return std::make_unique<Ledger>(ChainSpec{kChain, StateModel::kAccount}, std::move(genesis));
}

/// One validator with a ledger of its own.
struct Peer {
  explicit Peer(std::uint32_t index, std::uint64_t timestamp = 1)
      : ledger(fresh_ledger()), driver(kChain, validators(), index, key_of(index), ledger.get(), timestamp) {}
  std::unique_ptr<Ledger> ledger;
  RoundDriver driver;
};

/// The first message of [kind] among [out]'s broadcasts.
std::optional<wire::ConsensusMsg> first(const RoundDriver::Output& out, std::uint8_t kind) {
  for (const wire::Message& m : out.broadcasts) {
    const wire::ConsensusMsg msg = wire::as_consensus(m);
    if (msg.kind == kind) return msg;
  }
  return std::nullopt;
}

wire::ConsensusMsg proposal_at(std::uint64_t timestamp) {
  Peer proposer(0, timestamp);
  return *first(proposer.driver.start(), 0);
}
}  // namespace

int main() {
  init();

  std::printf("== a proposal without its block does not poison that block ==\n");
  {
    const wire::ConsensusMsg proposal = proposal_at(1);
    wire::ConsensusMsg bare = proposal;
    bare.block.clear();
    Peer peer(1);
    (void)peer.driver.start();
    CHECK(peer.driver.deliver(bare).verdict == Verdict::kDropped);
    const RoundDriver::Output out = peer.driver.deliver(proposal);
    CHECK(out.verdict == Verdict::kAccepted);
    const std::optional<wire::ConsensusMsg> prevote = first(out, 1);
    CHECK(prevote.has_value() && prevote->has_value != 0 && prevote->block_id == proposal.block_id);
  }

  std::printf("== only the round's proposer proposes ==\n");
  {
    wire::ConsensusMsg forged = proposal_at(1);
    forged.sender = 2;
    Peer peer(1);
    (void)peer.driver.start();
    CHECK(peer.driver.deliver(forged).verdict == Verdict::kDropped);
    CHECK(peer.driver.held_blocks() == 0);
  }

  std::printf("== a proposer cannot fill memory with blocks ==\n");
  {
    Peer peer(1);
    RoundDriver::Limits limits;
    limits.blocks = 4;
    peer.driver.set_limits(limits);
    (void)peer.driver.start();
    for (std::uint64_t i = 0; i < 40; ++i) (void)peer.driver.deliver(proposal_at(100 + i));
    CHECK(peer.driver.held_blocks() <= 4);
  }

  std::printf("== altered, malformed, repeated and far-away votes ==\n");
  {
    const wire::ConsensusMsg proposal = proposal_at(1);
    Peer voter(2);
    (void)voter.driver.start();
    const wire::ConsensusMsg vote = *first(voter.driver.deliver(proposal), 1);
    Peer peer(1);
    (void)peer.driver.start();

    wire::ConsensusMsg altered = vote;
    altered.signature[10] ^= 1;
    CHECK(peer.driver.deliver(altered).verdict == Verdict::kDropped);
    wire::ConsensusMsg other_sender = vote;
    other_sender.sender = 3;
    CHECK(peer.driver.deliver(other_sender).verdict == Verdict::kDropped);
    wire::ConsensusMsg loaded = vote;
    loaded.block = Bytes(1000, 1);
    CHECK(peer.driver.deliver(loaded).verdict == Verdict::kDropped);
    wire::ConsensusMsg unknown_sender = vote;
    unknown_sender.sender = 99;
    CHECK(peer.driver.deliver(unknown_sender).verdict == Verdict::kDropped);
    wire::ConsensusMsg unknown_kind = vote;
    unknown_kind.kind = 9;
    CHECK(peer.driver.deliver(unknown_kind).verdict == Verdict::kDropped);
    wire::ConsensusMsg far = vote;
    far.round = 4000000000u;
    CHECK(peer.driver.deliver(far).verdict == Verdict::kDropped);
    wire::ConsensusMsg later = vote;
    later.height += 5;
    CHECK(peer.driver.deliver(later).verdict == Verdict::kUnjudged);

    CHECK(peer.driver.deliver(vote).verdict == Verdict::kAccepted);
    CHECK(peer.driver.deliver(vote).verdict == Verdict::kDropped);
  }

  std::printf("== a node neither relays nor keeps what it refuses ==\n");
  {
    p2p::NetworkedNode node(kChain, validators(), 1, key_of(1), fresh_ledger(), 1);
    for (const std::uint32_t peer : {0u, 2u, 3u}) node.add_peer(peer);
    (void)node.start();
    const std::size_t kept = node.replay_log().size();
    wire::ConsensusMsg forged = proposal_at(1);
    forged.sender = 2;
    CHECK(node.on_gossip(0, wire::make(forged).encode()).relays.empty());
    CHECK(node.on_gossip(0, Bytes(30, 0xEE)).relays.empty());
    CHECK(node.replay_log().size() == kept);
    CHECK(!node.on_gossip(0, wire::make(proposal_at(1)).encode()).relays.empty());
    CHECK(node.replay_log().size() > kept);
  }
  return bctest::summary();
}
