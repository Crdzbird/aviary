#include "aviary/mempool.hpp"

#include "aviary/account_state.hpp"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "aviary/credential_gate.hpp"
#include "aviary/observability/event_bus.hpp"
#include "aviary/observability/events.hpp"

namespace aviary {

namespace {
// The address transactions are counted under. Absent for authorless (UTXO
// witness) transactions, which have no single sender.
std::optional<Hash> sender_of(const Transaction& tx) {
  if (tx.author.empty()) return std::nullopt;
  return crypto::address_of(codec::ByteView(tx.author.data(), tx.author.size()));
}

std::optional<std::uint64_t> transfer_nonce(const Transaction& tx) {
  if (tx.author.empty()) return std::nullopt;
  try {
    return AccountStateMachine::decode_transfer(tx.body).nonce;
  } catch (const codec::CodecError&) {
    return std::nullopt;
  }
}
}  // namespace

AddResult Mempool::add(const Transaction& tx, std::uint64_t chain_id, std::uint32_t epoch,
                       crypto::ByteView challenge, crypto::ByteView presentation,
                       std::uint64_t now) {
  // Membership admission first (a permissioned chain): prove holder of an issuer-
  // signed credential clearing the policy, unlinkably, before spending any effort
  // on the tx itself. An ungated pool skips straight to the normal add.
  if (gate_ != nullptr && !gate_->admit(epoch, "submit", challenge, presentation, now)) {
    return AddResult::kNotAdmitted;
  }
  return add(tx, chain_id);
}

AddResult Mempool::add(const Transaction& tx, std::uint64_t chain_id) {
  if (tx.chain_id != chain_id) return AddResult::kWrongChain;
  const Bytes encoded = tx.encode();
  if (encoded.size() > cfg_.max_tx_bytes) return AddResult::kTooLarge;
  const Hash id = crypto::hash_tagged(crypto::Domain::kTxId, encoded);
  if (contains(id)) return AddResult::kDuplicate;

  // The signature check costs far more than the limits, so it comes last.
  Pending pending{tx, encoded.size(), sender_of(tx), transfer_nonce(tx)};
  if (cfg_.max_per_account != 0 && pending.sender) {
    const auto sender = senders_.find(*pending.sender);
    if (sender != senders_.end() && sender->second.pending >= cfg_.max_per_account) return AddResult::kAccountLimit;
  }
  // A full pool takes a transaction only in place of one that pays less.
  const bool full = pool_.size() >= cfg_.max_txs;
  if (full && (ranking_.empty() || tx.declared_fee() <= ranking_.rbegin()->fee)) return AddResult::kFull;
  const bool signed_ok = sig_cache_ ? sig_cache_->verify(tx, tx_leaf_hash(encoded)) : verify_transaction_signature(tx);
  if (!signed_ok) return AddResult::kInvalidSignature;

  if (full) erase(pool_.find(ranking_.rbegin()->id));
  insert(id, std::move(pending));
  return AddResult::kAdded;
}

void Mempool::insert(const Hash& id, Pending pending) {
  ranking_.insert(Rank{pending.tx.declared_fee(), id});
  if (pending.sender) {
    Sender& sender = senders_[*pending.sender];
    ++sender.pending;
    if (pending.transfer_nonce) sender.transfer_nonces.insert(*pending.transfer_nonce);
  }
  pool_.emplace(id, std::move(pending));
  if (bus_) bus_->publish(observe::TxAdmitted{id, pool_.size()});
}

void Mempool::erase(Pool::iterator it) {
  const Hash id = it->first;
  const Pending& pending = it->second;
  ranking_.erase(Rank{pending.tx.declared_fee(), id});
  if (pending.sender) {
    const auto sender = senders_.find(*pending.sender);
    auto& nonces = sender->second.transfer_nonces;
    if (pending.transfer_nonce) nonces.erase(nonces.find(*pending.transfer_nonce));
    if (--sender->second.pending == 0) senders_.erase(sender);
  }
  pool_.erase(it);
  if (bus_) bus_->publish(observe::TxRemoved{id, pool_.size()});
}

std::vector<Transaction> Mempool::select(const StateMachine& state, std::size_t max) const {
  struct Candidate {
    const Pending* pending;
    std::optional<std::uint64_t> sequence;
    std::size_t sender = 0;
    bool done = false;
  };
  const std::unique_ptr<StateMachine> working = state.clone();
  std::vector<std::optional<std::uint64_t>> next;  // by sender slot
  std::map<Hash, std::size_t> slots;
  std::vector<Candidate> candidates;
  candidates.reserve(ranking_.size());
  for (const Rank& rank : ranking_) {
    const Pending& pending = pool_.at(rank.id);
    Candidate candidate{&pending, std::nullopt};
    if (pending.sender) {
      const auto [slot, fresh] = slots.try_emplace(*pending.sender, next.size());
      if (fresh) next.push_back(working->next_sequence(*pending.sender));
      candidate.sender = slot->second;
      if (next[slot->second]) candidate.sequence = working->sequence(pending.tx);
    }
    candidates.push_back(candidate);
  }

  // Passes over the candidates in block order, applying each that is valid by
  // then: one that needs another first (the previous nonce, an output not yet
  // created) gets its turn in a later pass. The sequence test only skips
  // transactions validate() would refuse.
  std::vector<Transaction> selected;
  std::size_t block_bytes = 0;
  for (bool progress = true; progress && selected.size() < max;) {
    progress = false;
    for (Candidate& candidate : candidates) {
      if (selected.size() >= max) break;
      if (candidate.sequence && *candidate.sequence != *next[candidate.sender]) continue;
      const Pending& pending = *candidate.pending;
      if (cfg_.max_block_bytes != 0 && block_bytes + pending.encoded_size > cfg_.max_block_bytes) continue;
      if (!working->validate(pending.tx).ok) continue;
      working->apply(pending.tx);
      selected.push_back(pending.tx);
      block_bytes += pending.encoded_size;
      if (candidate.sequence) next[candidate.sender] = working->next_sequence(*pending.sender);
      candidate.done = true;
      progress = true;
    }
    std::erase_if(candidates, [](const Candidate& candidate) { return candidate.done; });
  }
  return selected;
}

void Mempool::remove(const std::vector<Hash>& txids) {
  for (const Hash& id : txids) {
    if (const auto it = pool_.find(id); it != pool_.end()) erase(it);
  }
}

void Mempool::remove_stale(const StateMachine& state) {
  for (auto it = pool_.begin(); it != pool_.end();) {
    const auto current = it++;
    const Pending& pending = current->second;
    if (!pending.sender) continue;
    const std::optional<std::uint64_t> next = state.next_sequence(*pending.sender);
    if (!next) return;
    const std::optional<std::uint64_t> sequence = state.sequence(pending.tx);
    if (sequence && *sequence < *next) erase(current);
  }
}

std::optional<std::uint64_t> Mempool::highest_pending_nonce(const Hash& sender) const {
  const auto it = senders_.find(sender);
  if (it == senders_.end() || it->second.transfer_nonces.empty()) return std::nullopt;
  return *it->second.transfer_nonces.rbegin();
}

}  // namespace aviary
