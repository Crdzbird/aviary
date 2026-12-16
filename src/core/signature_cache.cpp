#include "aviary/signature_cache.hpp"

#include <cstring>

namespace aviary {

VerifiedSet::VerifiedSet(std::size_t capacity) : capacity_(capacity == 0 ? 1 : capacity) {}

std::size_t VerifiedSet::LeafHasher::operator()(const crypto::Hash& h) const noexcept {
  std::size_t v = 0;
  std::memcpy(&v, h.data(), sizeof v);
  return v;
}

void VerifiedSet::add(const crypto::Hash& leaf) {
  if (!set_.insert(leaf).second) return;
  order_.push_back(leaf);
  if (order_.size() <= capacity_) return;
  set_.erase(order_.front());
  order_.pop_front();
}

bool SignatureCache::verify(const Transaction& tx, const crypto::Hash& leaf) {
  if (verified_.contains(leaf)) return true;
  if (!verify_transaction_signature(tx)) return false;
  verified_.add(leaf);
  return true;
}

}  // namespace aviary
