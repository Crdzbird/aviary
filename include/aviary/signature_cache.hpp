#pragma once

#include <cstddef>
#include <deque>
#include <unordered_set>

#include "aviary/crypto.hpp"
#include "aviary/types.hpp"

namespace aviary {

/// A bounded set of transactions something was proved about, each named by its
/// tx root leaf (`tx_leaf_hash`), which commits to its whole encoding. The
/// oldest entry is evicted first. Single threaded.
class VerifiedSet {
 public:
  static constexpr std::size_t kDefaultCapacity = 8192;

  explicit VerifiedSet(std::size_t capacity = kDefaultCapacity);

  bool contains(const crypto::Hash& leaf) const { return set_.count(leaf) != 0; }
  void add(const crypto::Hash& leaf);
  std::size_t size() const { return order_.size(); }
  std::size_t capacity() const { return capacity_; }

 private:
  struct LeafHasher {
    std::size_t operator()(const crypto::Hash& h) const noexcept;
  };
  std::size_t capacity_;
  std::unordered_set<crypto::Hash, LeafHasher> set_;
  std::deque<crypto::Hash> order_;
};

/// Transactions whose signature already verified. Verification is a pure
/// function of the encoding a leaf commits to (author, scheme, chain id, body
/// and signature), so a hit stands in for verifying again and can never change
/// a result; a miss only costs the verification it saves.
class SignatureCache {
 public:
  static constexpr std::size_t kDefaultCapacity = VerifiedSet::kDefaultCapacity;

  explicit SignatureCache(std::size_t capacity = kDefaultCapacity) : verified_(capacity) {}

  /// verify_transaction_signature(tx), skipped when [leaf] is cached; a pass
  /// is remembered. [leaf] must be tx_leaf_hash(tx).
  bool verify(const Transaction& tx, const crypto::Hash& leaf);

  bool contains(const crypto::Hash& leaf) const { return verified_.contains(leaf); }
  std::size_t size() const { return verified_.size(); }
  std::size_t capacity() const { return verified_.capacity(); }

 private:
  VerifiedSet verified_;
};

}  // namespace aviary
