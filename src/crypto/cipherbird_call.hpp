#pragma once

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "aviary/crypto.hpp"
#include "cipherbird_c.h"

/// The only place that knows how CipherBird's C ABI reports results: a status
/// code, values through out-parameters, and a message kept per thread. Every
/// wrapper in src/crypto goes through these helpers.
namespace aviary::crypto::engine {

[[noreturn]] inline void fail(CryptoStatus status, const char* op) {
  const std::string message = cipherbird_last_error();
  throw std::runtime_error(std::string(op) + ": " + (message.empty() ? cipherbird_status_name(status) : message));
}

/// Throws unless [status] is success.
inline void check(CryptoStatus status, const char* op) {
  if (status != CIPHERBIRD_OK) fail(status, op);
}

/// The verdict of a *_verify call. Anything wrong with the input, malformed
/// keys and signatures included, is "not valid". Being out of memory or lacking
/// the algorithm says nothing about the input, so those throw.
inline bool verified(CryptoStatus status, const char* op) {
  if (status == CIPHERBIRD_OK) return true;
  if (status == CIPHERBIRD_E_NOMEM || status == CIPHERBIRD_E_UNAVAILABLE) fail(status, op);
  return false;
}

/// Copies a buffer the engine returned, then wipes and frees it.
inline Bytes take(CryptoBuffer& buffer) {
  Bytes out(buffer.data, buffer.data + buffer.len);
  cipherbird_buffer_free(&buffer);
  return out;
}

/// A value the engine fills in, released with its own free function.
template <class T, void (*Free)(T*)>
class Owned {
 public:
  Owned() = default;
  Owned(const Owned&) = delete;
  Owned& operator=(const Owned&) = delete;
  ~Owned() { Free(&value_); }

  T* out() { return &value_; }
  T* operator->() { return &value_; }
  T& operator*() { return value_; }

 private:
  T value_{};
};

using Buffer = Owned<CryptoBuffer, cipherbird_buffer_free>;
using Pair = Owned<CryptoKeyPair, cipherbird_keypair_free>;

/// Calls [fn] with [args] and its trailing CryptoBuffer out-parameter.
template <class Fn, class... Args>
Bytes bytes(const char* op, Fn fn, Args... args) {
  Buffer out;
  check(fn(args..., out.out()), op);
  return take(*out);
}

/// Calls [fn] with [args] and its trailing CryptoKeyPair out-parameter.
template <class Fn, class... Args>
KeyPair key_pair(const char* op, Fn fn, Args... args) {
  Pair out;
  check(fn(args..., out.out()), op);
  return KeyPair{take(out->public_key), take(out->secret_key)};
}

/// Calls [fn] as bytes() does, for a digest of exactly 32 bytes.
template <class Fn, class... Args>
Hash digest32(const char* op, Fn fn, Args... args) {
  Buffer out;
  check(fn(args..., out.out()), op);
  Hash hash{};
  if (out->len != hash.size()) throw std::runtime_error(std::string(op) + ": unexpected length");
  for (std::size_t i = 0; i < hash.size(); ++i) hash[i] = out->data[i];
  return hash;
}

/// The parallel pointer and length arrays the engine takes for a list.
struct Views {
  explicit Views(const std::vector<Bytes>& items) {
    data.reserve(items.size());
    sizes.reserve(items.size());
    for (const Bytes& item : items) {
      data.push_back(item.data());
      sizes.push_back(item.size());
    }
  }
  std::size_t count() const { return data.size(); }
  std::vector<const std::uint8_t*> data;
  std::vector<std::size_t> sizes;
};

/// Throws unless [value] has exactly [size] bytes, for the engine parameters
/// that are passed without a length.
inline void require_size(ByteView value, std::size_t size, const char* what) {
  if (value.size() != size) throw std::invalid_argument(std::string(what) + ": expected " + std::to_string(size) + " bytes");
}

}  // namespace aviary::crypto::engine
