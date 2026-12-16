#pragma once

#include <algorithm>

#include "aviary/codec.hpp"
#include "aviary/crypto.hpp"
#include "bytes.hpp"

namespace aviary {

/// The bytes of a vector or an array, read only.
template <class Container>
codec::ByteView view(const Container& bytes) noexcept {
  return codec::ByteView(bytes.data(), bytes.size());
}

/// The first 32 bytes as a hash; missing ones are zero.
inline crypto::Hash to_hash(const codec::Bytes& bytes) noexcept {
  crypto::Hash hash{};
  std::copy_n(bytes.begin(), std::min(bytes.size(), hash.size()), hash.begin());
  return hash;
}

}  // namespace aviary
