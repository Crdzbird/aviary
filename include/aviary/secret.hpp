#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "aviary/crypto.hpp"

/// Erasing secrets from memory once they are no longer needed.
namespace aviary {

/// Overwrites [size] bytes at [data] with zeros in a way the optimizer keeps.
inline void wipe_memory(void* data, std::size_t size) {
  volatile std::uint8_t* p = static_cast<volatile std::uint8_t*>(data);
  for (std::size_t i = 0; i < size; ++i) p[i] = 0;
}

/// Wipes the bytes it was given when the scope ends, also on an exception.
class WipeGuard {
 public:
  explicit WipeGuard(crypto::Bytes& bytes) : bytes_(bytes) {}
  WipeGuard(const WipeGuard&) = delete;
  WipeGuard& operator=(const WipeGuard&) = delete;
  ~WipeGuard() { wipe_memory(bytes_.data(), bytes_.size()); }

 private:
  crypto::Bytes& bytes_;
};

/// A NUL-terminated copy of a passphrase that wipes itself.
class SecretText {
 public:
  explicit SecretText(std::string_view text) : text_(text) {}
  SecretText(const SecretText&) = delete;
  SecretText& operator=(const SecretText&) = delete;
  ~SecretText() { wipe_memory(text_.data(), text_.size()); }

  const char* c_str() const { return text_.c_str(); }

 private:
  std::string text_;
};

}  // namespace aviary
