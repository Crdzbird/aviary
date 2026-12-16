#pragma once

#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "aviary_c.h"
#include "aviary/codec.hpp"
#include "aviary/crypto.hpp"
#include "aviary/secret.hpp"

/// What every part of the C ABI shares.
namespace aviary::abi {

/// Duplicates [text] into a malloc'd C string (the caller frees it with
/// aviary_str_free). Returns nullptr when out of memory.
inline char* dup_cstr(const char* text) noexcept {
  const std::size_t size = std::strlen(text) + 1;
  char* p = static_cast<char*>(std::malloc(size));
  if (p != nullptr) std::memcpy(p, text, size);
  return p;
}

/// Forgets the failure of the call before this one.
void clear_failure() noexcept;
/// Remembers why the current call fails, for aviary_last_status and
/// aviary_last_error on this thread.
void record_failure(AviaryStatus status, const char* message) noexcept;
/// record_failure for the exception being handled.
void record_exception() noexcept;

/// Records a refusal and returns the value that reports it.
template <class T>
T refuse(T answer, const std::string& why) noexcept {
  record_failure(AVIARY_ERR, why.c_str());
  return answer;
}

inline AviaryBufferResult error_result(const char* message, AviaryStatus status = AVIARY_ERR) noexcept {
  record_failure(status, message);
  return AviaryBufferResult{{nullptr, 0}, dup_cstr(message)};
}
inline AviaryBufferResult error_result(const std::string& message) noexcept { return error_result(message.c_str()); }

/// Runs [body] and turns every exception into an error result: nothing may
/// unwind into a C caller.
template <class Body>
AviaryBufferResult buffer_call(Body&& body) noexcept {
  clear_failure();
  try {
    return body();
  } catch (...) {
    record_exception();
    return AviaryBufferResult{{nullptr, 0}, dup_cstr(aviary_last_error())};
  }
}

/// Runs [body] and returns [fallback] if it throws.
template <class T, class Body>
T value_call(T fallback, Body&& body) noexcept {
  clear_failure();
  try {
    return body();
  } catch (...) {
    record_exception();
    return fallback;
  }
}

/// Runs [body] and records what it throws.
template <class Body>
void void_call(Body&& body) noexcept {
  clear_failure();
  try {
    body();
  } catch (...) {
    record_exception();
  }
}

/// Copies raw bytes into a malloc'd buffer result.
inline AviaryBufferResult bytes_result(const std::uint8_t* data, std::size_t len) {
  auto* out = static_cast<std::uint8_t*>(std::malloc(len == 0 ? 1 : len));
  if (out == nullptr) return error_result("out of memory");
  if (len != 0) std::memcpy(out, data, len);
  return AviaryBufferResult{{out, len}, nullptr};
}
inline AviaryBufferResult bytes_result(const std::vector<std::uint8_t>& b) {
  return bytes_result(b.data(), b.size());
}
/// As bytes_result, wiping the source once copied.
inline AviaryBufferResult secret_result(std::vector<std::uint8_t> b) {
  const aviary::WipeGuard wipe(b);
  return bytes_result(b.data(), b.size());
}
inline AviaryBufferResult string_result(const std::string& s) {
  return bytes_result(reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
}

/// Throws when a pointer the call needs is missing.
inline void require(bool present, const char* what) {
  if (!present) throw std::invalid_argument(what);
}

/// The caller's 32 bytes at [p], which must not be null.
inline aviary::crypto::Hash to_hash32(const std::uint8_t* p) {
  require(p != nullptr, "null 32-byte value");
  aviary::crypto::Hash h{};
  std::memcpy(h.data(), p, 32);
  return h;
}

/// The caller's [n] bytes at [p] without copying; null only when [n] is 0.
inline aviary::crypto::ByteView cbv(const std::uint8_t* p, std::size_t n) {
  require(p != nullptr || n == 0, "null data");
  return aviary::crypto::ByteView(p, n);
}

/// A copy of the caller's [n] bytes at [p]; null only when [n] is 0.
inline aviary::crypto::Bytes owned(const std::uint8_t* p, std::size_t n) {
  const aviary::crypto::ByteView v = cbv(p, n);
  return aviary::crypto::Bytes(v.begin(), v.end());
}

inline std::vector<std::uint8_t> hash_bytes(const aviary::crypto::Hash& h) { return {h.begin(), h.end()}; }

/// The object behind [handle], which must not be null.
template <class T>
T* object(void* handle) {
  require(handle != nullptr, "null handle");
  return static_cast<T*>(handle);
}

/// The C ABI reports amounts in 64 bits: larger balances read as the maximum.
inline std::uint64_t saturated(aviary::codec::u128 amount) {
  constexpr std::uint64_t kMax = std::numeric_limits<std::uint64_t>::max();
  return amount > kMax ? kMax : static_cast<std::uint64_t>(amount);
}

// Pack a {public_key, secret} pair as the self-describing account blob
// [pub_len:4 BE][public][secret] - the same layout new_account_hybrid emits.
inline AviaryBufferResult account_blob(const aviary::crypto::Bytes& pub,
                                      const aviary::crypto::Bytes& sec) {
  std::vector<std::uint8_t> out;
  const std::uint32_t pl = static_cast<std::uint32_t>(pub.size());
  out.push_back(static_cast<std::uint8_t>((pl >> 24) & 0xFF));
  out.push_back(static_cast<std::uint8_t>((pl >> 16) & 0xFF));
  out.push_back(static_cast<std::uint8_t>((pl >> 8) & 0xFF));
  out.push_back(static_cast<std::uint8_t>(pl & 0xFF));
  out.insert(out.end(), pub.begin(), pub.end());
  out.insert(out.end(), sec.begin(), sec.end());
  return secret_result(std::move(out));
}

}  // namespace aviary::abi
