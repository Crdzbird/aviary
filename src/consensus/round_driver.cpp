#include <optional>
#include "aviary/round_driver.hpp"
#include "../core/bytes.hpp"

#include <utility>

namespace aviary::consensus {

RoundStateMachine::Config RoundDriver::make_config() {
  RoundStateMachine::Config cfg;
  cfg.me = me_;
  cfg.validators = &vset_;
  const std::uint32_t n = static_cast<std::uint32_t>(vset_.size());
  cfg.proposer = [n, height = height_](std::uint32_t round) { return round_proposer(height, round, n); };
  cfg.get_value = [this]() { return get_value(); };
  cfg.valid = [this](const Hash& id) { return valid(id); };
  cfg.finalizable = [this](const Hash& id) { return applicable(id); };
  return cfg;
}

RoundDriver::RoundDriver(std::uint64_t chain_id, ValidatorSet vset, std::uint32_t me,
                         crypto::KeyPair bls_key, Ledger* ledger, std::uint64_t timestamp)
    : chain_id_(chain_id),
      vset_(std::move(vset)),
      me_(me),
      bls_(std::move(bls_key)),
      ledger_(ledger),
      timestamp_(timestamp),
      height_(ledger->tip().height + 1),
      sm_(make_config()),
      verifier_(chain_id),
      prev_vset_(vset_) {}

Hash RoundDriver::get_value() {
  // Build an empty block extending the tip; stamp consensus_data with the
  // validator-set hash and the LastCommit (absent for the first block).
  Block b = ledger_->build_block(txs_, timestamp_, anchors_);
  ConsensusData cd{vset_.hash(), last_commit_};
  if (pending_) cd.next_validators = pending_->validators();
  b.header.consensus_data = cd.encode();
  const Hash id = b.header.hash();
  blocks_[id] = std::move(b);
  return id;
}

bool RoundDriver::applicable(const Hash& block_id) {
  if (auto memo = applicable_memo_.find(block_id); memo != applicable_memo_.end()) return memo->second;
  if (blocks_.count(block_id) == 0) return false;  // may still arrive, so not remembered
  const bool ok = check_applicable(block_id);
  applicable_memo_[block_id] = ok;
  return ok;
}

bool RoundDriver::check_applicable(const Hash& block_id) {
  auto it = blocks_.find(block_id);
  if (it == blocks_.end()) return false;  // we don't hold the block
  const BlockHeader& h = it->second.header;
  if (h.height != height_) return false;
  if (h.parent_hash != ledger_->tip().hash()) return false;
  if (!validate_consensus_data(verifier_, vset_, prev_vset_, h, ledger_->tip().hash()).ok) return false;
  // Never accept a block the ledger would refuse at commit (txs, roots,
  // subchain anchors): a certified-but-unapplicable block would strand the
  // height. Full dry run, no state change.
  return ledger_->validate_block(it->second).ok;
}

bool RoundDriver::valid(const Hash& block_id) {
  if (!applicable(block_id)) return false;
  // Governance at vote time: only a validator-set change this node scheduled
  // gets our vote. (A certified one is still FOLLOWED - see Config::finalizable.)
  auto it = blocks_.find(block_id);
  if (auto next = announced_validator_set(it->second.header)) {
    if (!pending_ || pending_->hash() != next->hash()) return false;
  }
  return true;
}

RoundDriver::Output RoundDriver::run(const std::vector<Action>& actions) {
  Output out;
  for (const auto& a : actions) {
    // A node rotated out of the set keeps following (delivering, committing)
    // but must not propose or vote: it has no index to sign under.
    if (!is_validator() && (a.kind == Action::Kind::kBroadcastProposal ||
                            a.kind == Action::Kind::kBroadcastPrevote ||
                            a.kind == Action::Kind::kBroadcastPrecommit))
      continue;
    switch (a.kind) {
      case Action::Kind::kBroadcastProposal: {
        wire::ConsensusMsg c;
        c.kind = 0;
        c.height = height_;
        c.round = a.round;
        c.sender = me_;
        c.has_value = a.value.has_value();
        c.valid_round = a.valid_round;
        if (a.value) {
          c.block_id = *a.value;
          if (auto it = blocks_.find(*a.value); it != blocks_.end()) c.block = it->second.encode();
        }
        const Bytes signing =
            proposal_signing_bytes(chain_id_, height_, a.round, c.block_id, a.valid_round, me_);
        c.signature = crypto::bls_sign(view(signing), view(bls_.secret_key));
        out.broadcasts.push_back(wire::make(c));
        break;
      }
      case Action::Kind::kBroadcastPrevote:
      case Action::Kind::kBroadcastPrecommit: {
        const bool precommit = a.kind == Action::Kind::kBroadcastPrecommit;
        const Hash bid = a.value ? *a.value : crypto::zero_hash();  // zero = nil
        wire::ConsensusMsg c;
        c.kind = precommit ? 2 : 1;
        c.height = height_;
        c.round = a.round;
        c.sender = me_;
        c.has_value = a.value.has_value();
        c.block_id = bid;
        const Bytes signing = vote_bytes(c);
        c.signature = crypto::bls_sign(view(signing), view(bls_.secret_key));
        out.broadcasts.push_back(wire::make(c));
        break;
      }
      case Action::Kind::kScheduleTimeout:
        out.timeouts.push_back({a.timeout_step, a.round});
        break;
      case Action::Kind::kDecide:
        commit(a.round, a.value);
        break;
    }
  }
  return out;
}

RoundDriver::Output RoundDriver::start() { return run(sm_.start()); }

namespace {
RoundDriver::Output with_verdict(RoundDriver::Output::Verdict verdict) {
  RoundDriver::Output out;
  out.verdict = verdict;
  return out;
}

RoundDriver::Output dropped() { return with_verdict(RoundDriver::Output::Verdict::kDropped); }
}  // namespace

RoundDriver::Output RoundDriver::deliver(const wire::ConsensusMsg& msg) {
  return deliver_from(Origin::kPeer, msg);
}

RoundDriver::Output RoundDriver::deliver_own(const wire::ConsensusMsg& msg) {
  return deliver_from(msg.sender == me_ ? Origin::kSelf : Origin::kPeer, msg);
}

RoundDriver::Output RoundDriver::deliver_from(Origin origin, const wire::ConsensusMsg& msg) {
  if (msg.height != height_) return with_verdict(Output::Verdict::kUnjudged);
  Output out = judge(origin, msg);
  // Once we committed, our validator set may already be the next height's: a
  // late message we cannot place may still be what a slower peer needs.
  if (committed_ && out.verdict == Output::Verdict::kDropped) out.verdict = Output::Verdict::kUnjudged;
  return out;
}

RoundDriver::Output RoundDriver::judge(Origin origin, const wire::ConsensusMsg& msg) {
  if (msg.sender >= vset_.size()) return dropped();
  if (msg.round > sm_.round() && msg.round - sm_.round() > limits_.rounds_ahead) return dropped();
  switch (msg.kind) {
    case 0: return accept_proposal(origin, msg);
    case 1:
    case 2: return accept_vote(origin, msg);
    default: return dropped();
  }
}

Bytes RoundDriver::vote_bytes(const wire::ConsensusMsg& vote) const {
  const auto signing_bytes = vote.kind == 2 ? vote_signing_bytes : prevote_signing_bytes;
  return signing_bytes(chain_id_, height_, vote.round, vote.block_id, vote.sender);
}

bool RoundDriver::signed_by_sender(const wire::ConsensusMsg& msg, const Bytes& signing) const {
  return crypto::bls_verify(view(signing), view(msg.signature), view(vset_.at(msg.sender).bls_pubkey));
}

RoundDriver::Output RoundDriver::accept_proposal(Origin origin, const wire::ConsensusMsg& msg) {
  const std::uint32_t turn = round_proposer(height_, msg.round, static_cast<std::uint32_t>(vset_.size()));
  if (msg.sender != turn) return dropped();
  if (!msg.has_value || msg.block.empty()) return dropped();     // an honest proposer always sends the block
  if (msg.valid_round < -1 || msg.valid_round >= static_cast<std::int64_t>(msg.round)) return dropped();
  if (sm_.has_proposal(msg.round, msg.block_id, msg.valid_round)) return dropped();
  // The signature comes first, so that only the proposer can make us decode and
  // hold a block. It covers the block id, hence the header, hence the body.
  if (origin == Origin::kPeer &&
      !signed_by_sender(msg, proposal_signing_bytes(chain_id_, height_, msg.round, msg.block_id,
                                                    msg.valid_round, msg.sender)))
    return dropped();
  if (blocks_.count(msg.block_id) == 0) {
    try {
      Block b = Block::decode_all(view(msg.block));
      if (b.header.hash() != msg.block_id || !body_matches_header(b)) return dropped();
      if (!hold_block(msg.block_id, std::move(b), msg.block.size())) return dropped();
    } catch (...) {
      return dropped();
    }
  }
  ConsensusMessage cm;
  cm.kind = ConsensusMessage::Kind::kProposal;
  cm.round = msg.round;
  cm.sender = msg.sender;
  cm.valid_round = msg.valid_round;
  cm.value = Value{msg.block_id};
  return run(sm_.receive(cm));
}

RoundDriver::Output RoundDriver::accept_vote(Origin origin, const wire::ConsensusMsg& msg) {
  // The signature covers the block id, with zero for nil, and none of the
  // other fields: a vote that disagrees with that was altered on the way.
  if (!msg.block.empty() || msg.valid_round != -1) return dropped();
  if (msg.has_value == (msg.block_id == crypto::zero_hash())) return dropped();
  const bool precommit = msg.kind == 2;
  ConsensusMessage cm;
  cm.kind = precommit ? ConsensusMessage::Kind::kPrecommit : ConsensusMessage::Kind::kPrevote;
  cm.round = msg.round;
  cm.sender = msg.sender;
  cm.value = msg.has_value ? Value{msg.block_id} : Value{};
  if (sm_.has_vote(cm.kind, cm.round, cm.value, cm.sender)) return dropped();

  const bool unknown = msg.has_value && blocks_.count(msg.block_id) == 0;
  const auto slot = std::make_tuple(msg.round, msg.sender, msg.kind);
  if (unknown) {
    auto it = unknown_votes_.find(slot);
    if (it != unknown_votes_.end() && it->second >= limits_.unknown_votes) return dropped();
  }
  if (origin == Origin::kPeer && !signed_by_sender(msg, vote_bytes(msg))) return dropped();
  if (unknown) ++unknown_votes_[slot];
  if (precommit) precommit_sigs_[msg.round][msg.block_id][msg.sender] = msg.signature;
  return run(sm_.receive(cm));
}

bool RoundDriver::hold_block(const Hash& id, Block block, std::size_t encoded_size) {
  if (encoded_size > limits_.block_bytes) return false;
  while (received_.size() >= limits_.blocks || received_bytes_ > limits_.block_bytes - encoded_size)
    if (!release_one_block()) return false;
  blocks_[id] = std::move(block);
  received_.push_back(HeldBlock{id, encoded_size});
  received_bytes_ += encoded_size;
  return true;
}

bool RoundDriver::release_one_block() {
  for (auto it = received_.begin(); it != received_.end(); ++it) {
    if (sm_.relies_on(it->id)) continue;
    blocks_.erase(it->id);
    sm_.forget(it->id);
    applicable_memo_.erase(it->id);
    received_bytes_ -= it->bytes;
    received_.erase(it);
    return true;
  }
  return false;
}

RoundDriver::Output RoundDriver::on_timeout(Step step, std::uint32_t round) {
  return run(sm_.on_timeout(step, round));
}

RoundDriver::Output RoundDriver::advance() {
  if (!committed_) return {};  // nothing finalized yet
  verifier_.trust_votes(prev_vset_, *cert_, std::move(precommit_sigs_[cert_->round][cert_->block_id]));
  last_commit_ = cert_;        // certifies the block we just committed
  height_ = ledger_->tip().height + 1;
  sm_ = RoundStateMachine(make_config());
  blocks_.clear();
  received_.clear();
  received_bytes_ = 0;
  unknown_votes_.clear();
  applicable_memo_.clear();
  precommit_sigs_.clear();
  committed_ = false;
  cert_.reset();
  return run(sm_.start());
}

void RoundDriver::commit(std::uint32_t round, const Value& value) {
  if (committed_ || !value.has_value()) return;
  const Hash id = *value;
  auto bit = blocks_.find(id);
  if (bit == blocks_.end()) return;  // we never learned the block

  // Aggregate the precommit signatures we collected for (round, id) into a
  // >2/3 commit certificate, then apply the block atomically.
  std::vector<Vote> votes;
  if (auto rit = precommit_sigs_.find(round); rit != precommit_sigs_.end()) {
    if (auto vit = rit->second.find(id); vit != rit->second.end()) {
      for (const auto& [idx, sig] : vit->second) votes.push_back(Vote{idx, sig});
    }
  }
  std::optional<CommitCertificate> cert =
      aggregate_commit(chain_id_, vset_, height_, round, id, votes, true);
  if (!cert) return;  // not enough valid precommits (should not happen at decide)
  verifier_.trust(vset_, *cert);

  if (ledger_->process_block(bit->second).ok) {
    cert_ = std::move(cert);
    committed_ = true;
    applicable_memo_.clear();
    txs_.clear();
    // A finalized rotation takes effect NOW for the next height: validators()
    // answers "in force next" immediately, and any late message for this
    // (decided) height simply no longer verifies - harmless.
    prev_vset_ = vset_;  // this set certified the new tip
    if (auto next = announced_validator_set(bit->second.header)) {
      vset_ = std::move(*next);
      pending_.reset();
      auto idx = vset_.index_of(bls_.public_key);
      me_ = idx ? *idx : kNotValidator;  // our index may have moved - or we may be out
    }
  }
}

}  // namespace aviary::consensus
