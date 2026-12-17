#include "aviary/round_state.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

namespace aviary::consensus {

namespace {
Action broadcast(ConsensusMessage::Kind kind, std::uint32_t round, Value value,
                 std::int64_t valid_round = -1) {
  Action a;
  a.round = round;
  a.value = std::move(value);
  a.valid_round = valid_round;
  switch (kind) {
    case ConsensusMessage::Kind::kProposal: a.kind = Action::Kind::kBroadcastProposal; break;
    case ConsensusMessage::Kind::kPrevote: a.kind = Action::Kind::kBroadcastPrevote; break;
    case ConsensusMessage::Kind::kPrecommit: a.kind = Action::Kind::kBroadcastPrecommit; break;
  }
  return a;
}

Action schedule(Step step, std::uint32_t round) {
  Action a;
  a.kind = Action::Kind::kScheduleTimeout;
  a.timeout_step = step;
  a.round = round;
  return a;
}
}  // namespace

std::uint64_t RoundStateMachine::power_of(const std::set<std::uint32_t>& s) const {
  std::uint64_t p = 0;
  for (std::uint32_t i : s) {
    if (i < cfg_.validators->size()) p += cfg_.validators->at(i).power;
  }
  return p;
}

std::uint64_t RoundStateMachine::quorum() const { return cfg_.validators->quorum(); }

std::uint64_t RoundStateMachine::f_plus_1() const {
  return cfg_.validators->total_power() / 3 + 1;
}

bool RoundStateMachine::has_vote(ConsensusMessage::Kind kind, std::uint32_t round, const Value& value,
                                 std::uint32_t sender) const {
  const Votes& votes = kind == ConsensusMessage::Kind::kPrecommit ? precommits_ : prevotes_;
  auto rit = votes.find(round);
  if (rit == votes.end()) return false;
  auto vit = rit->second.find(value);
  return vit != rit->second.end() && vit->second.count(sender) != 0;
}

bool RoundStateMachine::relies_on(const Hash& value) const {
  if (locked_value_ == value || valid_value_ == value || decision_ == value) return true;
  for (const Votes* votes : {&prevotes_, &precommits_}) {
    for (const auto& [round, by_value] : *votes) {
      auto it = by_value.find(Value{value});
      if (it == by_value.end()) continue;
      if (it->second.count(cfg_.me) != 0 || power_of(it->second) >= f_plus_1()) return true;
    }
  }
  return false;
}

bool RoundStateMachine::has_proposal(std::uint32_t round, const Hash& value, std::int64_t valid_round) const {
  const std::vector<Proposal>& known = proposals_at(round);
  return std::find(known.begin(), known.end(), Proposal{value, valid_round}) != known.end();
}

void RoundStateMachine::forget(const Hash& value) {
  for (auto& [round, proposals] : proposals_)
    std::erase_if(proposals, [&](const Proposal& p) { return p.value == value; });
}

const std::vector<RoundStateMachine::Proposal>& RoundStateMachine::proposals_at(std::uint32_t round) const {
  static const std::vector<Proposal> none;
  const auto it = proposals_.find(round);
  return it == proposals_.end() ? none : it->second;
}

std::uint64_t RoundStateMachine::votes_for(const Votes& votes, std::uint32_t round, const Value& value) const {
  const auto rit = votes.find(round);
  if (rit == votes.end()) return 0;
  const auto vit = rit->second.find(value);
  return vit == rit->second.end() ? 0 : power_of(vit->second);
}

void RoundStateMachine::start_round(std::uint32_t round, std::vector<Action>& out) {
  round_ = round;
  step_ = Step::kPropose;
  if (is_proposer(round_)) {
    Hash proposal = valid_value_.has_value() ? *valid_value_ : cfg_.get_value();
    out.push_back(broadcast(ConsensusMessage::Kind::kProposal, round_, Value{proposal},
                            valid_round_));
  } else {
    out.push_back(schedule(Step::kPropose, round_));
  }
}

std::vector<Action> RoundStateMachine::start() {
  std::vector<Action> out;
  start_round(0, out);
  try_transitions(out);
  return out;
}

std::vector<Action> RoundStateMachine::receive(const ConsensusMessage& msg) {
  std::vector<Action> out;
  any_msg_[msg.round].insert(msg.sender);
  switch (msg.kind) {
    case ConsensusMessage::Kind::kProposal:
      // Only the round's proposer can propose.
      if (msg.sender == cfg_.proposer(msg.round) && msg.value &&
          !has_proposal(msg.round, *msg.value, msg.valid_round)) {
        proposals_[msg.round].push_back(Proposal{msg.value, msg.valid_round});
      }
      break;
    case ConsensusMessage::Kind::kPrevote:
      prevotes_[msg.round][msg.value].insert(msg.sender);
      break;
    case ConsensusMessage::Kind::kPrecommit:
      precommits_[msg.round][msg.value].insert(msg.sender);
      break;
  }
  try_transitions(out);
  return out;
}

std::vector<Action> RoundStateMachine::on_timeout(Step step, std::uint32_t round) {
  std::vector<Action> out;
  if (round == round_) {
    if (step == Step::kPropose && step_ == Step::kPropose) {
      out.push_back(broadcast(ConsensusMessage::Kind::kPrevote, round_, Value{}));  // prevote nil
      step_ = Step::kPrevote;
    } else if (step == Step::kPrevote && step_ == Step::kPrevote) {
      out.push_back(broadcast(ConsensusMessage::Kind::kPrecommit, round_, Value{}));  // precommit nil
      step_ = Step::kPrecommit;
    } else if (step == Step::kPrecommit) {
      start_round(round_ + 1, out);
    }
  }
  try_transitions(out);
  return out;
}

void RoundStateMachine::try_transitions(std::vector<Action>& out) {
  // Distinct-sender power across every value bucket for a round (a validator's
  // power counts once even if it voted for multiple values).
  auto any_power = [this](const std::map<Value, std::set<std::uint32_t>>& buckets) {
    std::set<std::uint32_t> all;
    for (const auto& [v, senders] : buckets) all.insert(senders.begin(), senders.end());
    return power_of(all);
  };

  bool progress = true;
  while (progress) {
    progress = false;

    // Rule (line 22): PROPOSAL in current round with vr = -1, while step = propose.
    if (step_ == Step::kPropose) {
      const auto& known = proposals_at(round_);
      const auto it = std::find_if(known.begin(), known.end(), [](const Proposal& p) { return p.valid_round == -1; });
      if (it != known.end()) {
        const Value v = it->value;
        const bool ok = cfg_.valid(*v) && (locked_round_ == -1 || locked_value_ == v);
        out.push_back(broadcast(ConsensusMessage::Kind::kPrevote, round_, ok ? v : Value{}));
        step_ = Step::kPrevote;
        progress = true;
        continue;
      }
    }

    // Rule (line 28): PROPOSAL with valid vr AND 2f+1 prevotes for id(v) in vr,
    // while step = propose and 0 <= vr < round.
    if (step_ == Step::kPropose) {
      const auto& known = proposals_at(round_);
      const auto it = std::find_if(known.begin(), known.end(), [this](const Proposal& p) {
        return p.valid_round >= 0 && p.valid_round < static_cast<std::int64_t>(round_) &&
               votes_for(prevotes_, static_cast<std::uint32_t>(p.valid_round), p.value) >= quorum();
      });
      if (it != known.end()) {
        const Value v = it->value;
        const bool ok = cfg_.valid(*v) && (locked_round_ <= it->valid_round || locked_value_ == v);
        out.push_back(broadcast(ConsensusMessage::Kind::kPrevote, round_, ok ? v : Value{}));
        step_ = Step::kPrevote;
        progress = true;
        continue;
      }
    }

    // Rule (line 34): 2f+1 prevotes (any value) in current round, while
    // step = prevote, the first time -> schedule the prevote timeout.
    if (step_ == Step::kPrevote && prevote_timeout_armed_.count(round_) == 0) {
      auto pit = prevotes_.find(round_);
      if (pit != prevotes_.end() && any_power(pit->second) >= quorum()) {
        out.push_back(schedule(Step::kPrevote, round_));
        prevote_timeout_armed_.insert(round_);
        progress = true;
        continue;
      }
    }

    // Rule (line 36): PROPOSAL in current round AND 2f+1 prevotes for id(v),
    // valid(v), while step >= prevote, the first time this round.
    if (step_ >= Step::kPrevote && upon_prevote_quorum_done_.count(round_) == 0) {
      const auto& known = proposals_at(round_);
      const auto it = std::find_if(known.begin(), known.end(), [this](const Proposal& p) {
        return votes_for(prevotes_, round_, p.value) >= quorum() && cfg_.valid(*p.value);
      });
      if (it != known.end()) {
        const Value v = it->value;
        if (step_ == Step::kPrevote) {
          locked_value_ = v;
          locked_round_ = static_cast<std::int64_t>(round_);
          out.push_back(broadcast(ConsensusMessage::Kind::kPrecommit, round_, v));
          step_ = Step::kPrecommit;
        }
        valid_value_ = v;
        valid_round_ = static_cast<std::int64_t>(round_);
        upon_prevote_quorum_done_.insert(round_);
        progress = true;
        continue;
      }
    }

    // Rule (line 44): 2f+1 prevotes for nil in current round, while step = prevote.
    if (step_ == Step::kPrevote) {
      if (votes_for(prevotes_, round_, Value{}) >= quorum()) {
        out.push_back(broadcast(ConsensusMessage::Kind::kPrecommit, round_, Value{}));
        step_ = Step::kPrecommit;
        progress = true;
        continue;
      }
    }

    // Rule (line 47): 2f+1 precommits (any value) in current round, the first
    // time -> schedule the precommit timeout.
    if (precommit_timeout_armed_.count(round_) == 0) {
      auto pit = precommits_.find(round_);
      if (pit != precommits_.end() && any_power(pit->second) >= quorum()) {
        out.push_back(schedule(Step::kPrecommit, round_));
        precommit_timeout_armed_.insert(round_);
        progress = true;
        continue;
      }
    }

    // Rule (line 49): PROPOSAL at any round r AND 2f+1 precommits for id(v) at r,
    // while not yet decided -> decide v.
    if (!decision_.has_value()) {
      for (const auto& [r, known] : proposals_) {
        const auto it = std::find_if(known.begin(), known.end(), [&, round = r](const Proposal& p) {
          return votes_for(precommits_, round, p.value) >= quorum() &&
                 (cfg_.finalizable ? cfg_.finalizable(*p.value) : cfg_.valid(*p.value));
        });
        if (it == known.end()) continue;
        decision_ = it->value;
        Action d;
        d.kind = Action::Kind::kDecide;
        d.round = r;
        d.value = it->value;
        out.push_back(d);
        break;
      }
      if (decision_.has_value()) {
        progress = true;
        continue;
      }
    }

    // Rule (line 55): f+1 messages from a round > current -> skip to it.
    if (!decision_.has_value()) {
      for (const auto& [r, senders] : any_msg_) {
        if (r > round_ && power_of(senders) >= f_plus_1()) {
          start_round(r, out);
          progress = true;
          break;
        }
      }
      if (progress) continue;
    }
  }
}

}  // namespace aviary::consensus
