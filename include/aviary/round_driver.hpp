#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <vector>

#include "aviary/commit_verifier.hpp"
#include "aviary/consensus.hpp"
#include "aviary/ledger.hpp"
#include "aviary/round_state.hpp"
#include "aviary/wire.hpp"

/// Networked driver for the async Tendermint round state machine (ARCHITECTURE
/// section 7). It binds the pure [RoundStateMachine] to the real world: block
/// production/validation/commit through the [Ledger], BLS vote signing and
/// verification against the validator set, [CommitCertificate] aggregation on
/// decide, and gossip via [wire::ConsensusMsg]. The state machine decides *what*
/// to do; the driver does it.
///
/// Scope: a single height (the one extending the ledger tip). It translates each
/// SM [Action] into signed wire messages + timeout requests, and each inbound
/// wire message (after signature verification) into an SM input. Timers and the
/// network are the caller's: the driver returns the messages to gossip and the
/// timeouts to arm, and the caller feeds back deliveries and fired timeouts - 
/// keeping the whole thing deterministic and testable, exactly like the SM.
namespace aviary::consensus {

class RoundDriver {
 public:
  /// A timeout the caller should arm; when it fires, call on_timeout(step, round).
  struct TimeoutRequest {
    Step step;
    std::uint32_t round;
  };

  /// What the driver wants done after processing an input.
  struct Output {
    std::vector<wire::Message> broadcasts;   ///< consensus messages to gossip to all peers
    std::vector<TimeoutRequest> timeouts;    ///< timers to arm
    /// What deliver() made of the message; kAccepted for every other call.
    enum class Verdict : std::uint8_t {
      kAccepted,  ///< new and valid for this height: worth relaying and keeping
      kUnjudged,  ///< for another height: may be relayed, not worth keeping
      kDropped,   ///< invalid, repeated or beyond the limits: do not relay
    };
    Verdict verdict = Verdict::kAccepted;
  };

  /// Limits on what peers can make this node hold for one height. They are
  /// local: no honest message reaches them, and they never change which block
  /// a quorum decides.
  struct Limits {
    std::uint32_t rounds_ahead = 1024;        ///< how far past our round a message may be
    std::size_t blocks = 64;                  ///< proposed blocks held at once
    std::size_t block_bytes = 64u << 20;      ///< encoded bytes of those blocks
    std::uint32_t unknown_votes = 16;         ///< votes per validator, round and kind for blocks we do not hold
  };

  RoundDriver(std::uint64_t chain_id, ValidatorSet vset, std::uint32_t me,
              crypto::KeyPair bls_key, Ledger* ledger, std::uint64_t timestamp);

  /// Begin consensus for this height (StartRound(0)).
  /// Parent chains: the subchain anchors this node includes when IT proposes
  /// (docs/design/SUBCHAINS.md). Validated by every validator on receipt like
  /// any other block content. Replaced wholesale; empty = anchor nothing.
  void set_anchors(std::vector<Anchor> anchors) { anchors_ = std::move(anchors); }
  /// The transactions this node includes when IT proposes at this height.
  /// Validated by every validator on receipt like any other block content.
  /// Replaced wholesale; cleared when the height commits, so the next
  /// height's list is set after the commit and before advance().
  void set_transactions(std::vector<Transaction> txs) { txs_ = std::move(txs); }

  /// Coordinated validator-set change (see BftEngine): the set this node
  /// announces when it proposes and the only change it will vote for. A
  /// certified rotation is followed at advance() regardless. If this node's
  /// key is not in the new set it keeps following the chain but stops voting.
  void schedule_validator_set(ValidatorSet next) { pending_ = std::move(next); }
  const ValidatorSet& validators() const { return vset_; }
  bool is_validator() const { return me_ != kNotValidator; }
  static constexpr std::uint32_t kNotValidator = 0xFFFFFFFFu;

  void set_limits(Limits limits) { limits_ = limits; }
  /// How many proposed blocks are held for this height.
  std::size_t held_blocks() const { return blocks_.size(); }

  Output start();
  /// Ingest a peer's consensus message (verifies signatures; drops bad ones).
  Output deliver(const wire::ConsensusMsg& msg);
  /// Ingest a message this driver broadcast itself, whose signature it made.
  /// Never call it with anything that came from a peer.
  Output deliver_own(const wire::ConsensusMsg& msg);
  /// Fire a previously-armed timeout.
  Output on_timeout(Step step, std::uint32_t round);

  /// After committing, roll into the next height: carry this height's commit
  /// certificate as the next block's LastCommit, reset the round state machine,
  /// and StartRound(0). Precondition: committed(). Returns the new height's
  /// start actions.
  Output advance();

  bool committed() const { return committed_; }
  std::uint32_t round() const { return sm_.round(); }
  std::uint64_t height() const { return height_; }
  const std::optional<CommitCertificate>& certificate() const { return cert_; }
  /// The block this height committed, or null before commit.
  const Block* committed_block() const {
    if (!cert_) return nullptr;
    auto it = blocks_.find(cert_->block_id);
    return it == blocks_.end() ? nullptr : &it->second;
  }

 private:
  RoundStateMachine::Config make_config();
  Output run(const std::vector<Action>& actions);
  Hash get_value();                 // build a block extending the tip; store it
  bool valid(const Hash& block_id);        // applicable AND the governance rule (what we VOTE for)
  bool applicable(const Hash& block_id);
  bool check_applicable(const Hash& block_id);   // do we hold a block the ledger + consensus rules accept (what we FOLLOW)
  void commit(std::uint32_t round, const Value& value);
  enum class Origin : std::uint8_t { kPeer, kSelf };
  Output deliver_from(Origin origin, const wire::ConsensusMsg& msg);
  Output judge(Origin origin, const wire::ConsensusMsg& msg);   // deliver() for a message of this height
  Output accept_proposal(Origin origin, const wire::ConsensusMsg& msg);
  Bytes vote_bytes(const wire::ConsensusMsg& vote) const;   // what a vote of this height signs
  bool signed_by_sender(const wire::ConsensusMsg& msg, const Bytes& signing) const;
  Output accept_vote(Origin origin, const wire::ConsensusMsg& msg);
  bool hold_block(const Hash& id, Block block, std::size_t encoded_size);
  bool release_one_block();   // drops the oldest received block no one relies on

  std::uint64_t chain_id_;
  ValidatorSet vset_;
  std::vector<Transaction> txs_;  // what we propose at this height
  std::uint32_t me_;
  crypto::KeyPair bls_;
  Ledger* ledger_;
  std::uint64_t timestamp_;
  std::uint64_t height_;  // the height being decided (tip + 1)

  RoundStateMachine sm_;
  // The certificate that finalized the parent - embedded as this height's block's
  // LastCommit. Absent for the first block after genesis.
  std::optional<CommitCertificate> last_commit_;
  CommitVerifier verifier_;
  std::map<Hash, Block> blocks_;  // block id -> block (self-produced or from a proposal)
  struct HeldBlock {
    Hash id;
    std::size_t bytes;
  };
  std::vector<HeldBlock> received_;   // blocks peers proposed, oldest first
  std::size_t received_bytes_ = 0;
  /// Votes counted against Limits::unknown_votes: (round, sender, kind) -> count.
  std::map<std::tuple<std::uint32_t, std::uint32_t, std::uint8_t>, std::uint32_t> unknown_votes_;
  Limits limits_;
  /// applicable() per block id for this height: the block, the tip and the
  /// validator set cannot change until a commit, which clears it.
  std::map<Hash, bool> applicable_memo_;
  std::vector<Anchor> anchors_;   // subchain anchors to include in our next proposal (parent chains)
  ValidatorSet prev_vset_;        // the set that certified the tip
  std::optional<ValidatorSet> pending_;       // scheduled rotation
  // Precommit signatures collected for cert building: round -> value -> validator -> sig.
  // A nil precommit uses the zero-hash sentinel value.
  std::map<std::uint32_t, std::map<Hash, std::map<std::uint32_t, Bytes>>> precommit_sigs_;
  bool committed_ = false;
  std::optional<CommitCertificate> cert_;
};

}  // namespace aviary::consensus
