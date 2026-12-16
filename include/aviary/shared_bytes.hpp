#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

#include "aviary/codec.hpp"

namespace aviary {

/// Bytes that never change, shared by everyone who holds a copy. Copying one
/// copies a pointer, so a message relayed to every peer exists once in memory.
class SharedBytes {
 public:
  SharedBytes(codec::Bytes bytes) : bytes_(std::make_shared<const codec::Bytes>(std::move(bytes))) {}

  operator const codec::Bytes&() const { return *bytes_; }
  const codec::Bytes& get() const { return *bytes_; }
  const std::uint8_t* data() const { return bytes_->data(); }
  std::size_t size() const { return bytes_->size(); }

 private:
  std::shared_ptr<const codec::Bytes> bytes_;
};

}  // namespace aviary
