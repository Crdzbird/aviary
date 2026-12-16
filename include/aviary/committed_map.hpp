#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "aviary/crypto.hpp"
#include "aviary/merkle.hpp"
#include "aviary/proofs.hpp"

namespace aviary {

/// An ordered key value map committed as a Merkle root over its entries in key
/// order, the storage every ledger model shares. The root is byte-identical to
/// `merkle::compute_root` over the leaf hashes of the sorted entries.
///
/// The committed entries and their tree live in an immutable snapshot that
/// copies of the map share; changes since then are kept apart. Copying the map,
/// which a ledger does once per block to apply it atomically, costs only the
/// pending changes. The root of a map whose entries only changed value is
/// computed along the changed paths; an insertion or removal folds the changes
/// into a new snapshot, rehashing only what moved.
///
/// [Leaf] supplies `static Bytes preimage(const Key&, const Value&)`, the
/// canonical bytes an entry commits. Single threaded, like the rest of the node:
/// const members may fold pending changes into a new snapshot.
template <class Key, class Value, class Leaf>
class CommittedMap {
 public:
  using Entry = std::pair<Key, Value>;

  /// The value at [key], or null. Valid until the map changes.
  const Value* find(const Key& key) const {
    if (const auto it = changes_.find(key); it != changes_.end()) return it->second ? &*it->second : nullptr;
    const std::size_t at = position(key);
    return holds(at, key) ? &base_->entries[at].second : nullptr;
  }

  std::size_t size() const { return size_; }

  void put(const Key& key, Value value) {
    if (find(key) == nullptr) ++size_;
    changes_.insert_or_assign(key, std::optional<Value>(std::move(value)));
    root_.reset();
  }

  /// Removes [key] when present.
  void erase(const Key& key) {
    if (find(key) == nullptr) return;
    --size_;
    root_.reset();
    if (holds(position(key), key)) {
      changes_.insert_or_assign(key, std::nullopt);
      return;
    }
    changes_.erase(key);
  }

  /// Every entry, in key order.
  const std::vector<Entry>& entries() const {
    seal();
    return base_->entries;
  }

  Hash root() const {
    if (changes_.empty()) return base_->tree.root();
    if (root_) return *root_;
    if (changes_.size() <= seal_threshold()) {
      if (const auto updates = value_updates()) {
        root_ = base_->tree.root_with_updates(*updates);
        return *root_;
      }
    }
    seal();
    return base_->tree.root();
  }

  /// A proof that [key] is committed under root(), with present set to false
  /// when it is not.
  StateProof prove(const Key& key) const {
    seal();
    const std::size_t at = position(key);
    StateProof proof;
    proof.leaf_count = static_cast<std::uint32_t>(base_->entries.size());
    proof.present = holds(at, key);
    if (!proof.present) return proof;
    proof.leaf_preimage = Leaf::preimage(key, base_->entries[at].second);
    proof.proof = base_->tree.proof(static_cast<std::uint32_t>(at));
    return proof;
  }

 private:
  struct Snapshot {
    std::vector<Entry> entries;
    merkle::MerkleIndex tree;
  };

  /// Folding costs a copy of the whole snapshot and not folding costs the
  /// pending changes again on every block, so fold once they are a fair share.
  std::size_t seal_threshold() const { return std::max<std::size_t>(64, base_->entries.size() / 64); }

  std::size_t position(const Key& key) const {
    const auto it = std::lower_bound(base_->entries.begin(), base_->entries.end(), key,
                                     [](const Entry& entry, const Key& k) { return entry.first < k; });
    return static_cast<std::size_t>(it - base_->entries.begin());
  }

  bool holds(std::size_t at, const Key& key) const {
    return at < base_->entries.size() && base_->entries[at].first == key;
  }

  static Hash leaf_hash(const Key& key, const Value& value) {
    return crypto::hash_tagged(crypto::Domain::kLeaf, Leaf::preimage(key, value));
  }

  /// The pending changes as rewritten leaves, or nullopt when one of them adds
  /// or removes an entry.
  std::optional<merkle::MerkleIndex::Updates> value_updates() const {
    merkle::MerkleIndex::Updates updates;
    updates.reserve(changes_.size());
    for (const auto& [key, value] : changes_) {
      const std::size_t at = position(key);
      if (!value || !holds(at, key)) return std::nullopt;
      updates.emplace_back(at, leaf_hash(key, *value));
    }
    return updates;
  }

  void seal() const {
    if (changes_.empty()) return;
    const std::vector<Entry>& old = base_->entries;
    auto next = std::make_shared<Snapshot>();
    next->entries.reserve(size_);
    std::vector<Hash> leaves;
    leaves.reserve(size_);
    std::vector<std::size_t> rewritten;
    std::optional<std::size_t> moved_from;
    std::size_t taken = 0;
    const auto take_until = [&](std::size_t end) {
      next->entries.insert(next->entries.end(), old.begin() + static_cast<std::ptrdiff_t>(taken),
                           old.begin() + static_cast<std::ptrdiff_t>(end));
      base_->tree.append_leaves(taken, end, leaves);
      taken = end;
    };
    for (const auto& [key, value] : changes_) {
      const std::size_t at = position(key);
      const bool existed = holds(at, key);
      take_until(at);
      if (existed) ++taken;
      const bool moves = existed != value.has_value();
      if (moves && !moved_from) moved_from = leaves.size();
      if (!value) continue;
      if (!moved_from) rewritten.push_back(leaves.size());
      leaves.push_back(leaf_hash(key, *value));
      next->entries.emplace_back(key, *value);
    }
    take_until(old.size());
    const std::size_t stable = moved_from.value_or(leaves.size());
    next->tree = merkle::MerkleIndex::derive(base_->tree, std::move(leaves), rewritten, stable);
    base_ = std::move(next);
    changes_.clear();
    root_.reset();
  }

  mutable std::shared_ptr<const Snapshot> base_ = std::make_shared<Snapshot>();
  mutable std::map<Key, std::optional<Value>> changes_;
  mutable std::optional<Hash> root_;
  std::size_t size_ = 0;
};

}  // namespace aviary
