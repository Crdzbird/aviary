#include <algorithm>
#include <array>
#include <string>

#include "cipherbird_call.hpp"

namespace aviary::crypto {

Hash blake3_256(const std::uint8_t* data, std::size_t len) {
  return engine::digest32("blake3_256", cipherbird_blake3, data, len, std::size_t{32});
}

Hash blake3_256(const std::vector<std::uint8_t>& data) { return blake3_256(data.data(), data.size()); }

Hash hash_tagged(Domain tag, const std::vector<std::uint8_t>& data) {
  std::array<std::uint8_t, 256> small;
  if (data.size() < small.size()) {
    small[0] = static_cast<std::uint8_t>(tag);
    std::copy(data.begin(), data.end(), small.begin() + 1);
    return blake3_256(small.data(), 1 + data.size());
  }
  std::vector<std::uint8_t> buf;
  buf.reserve(1 + data.size());
  buf.push_back(static_cast<std::uint8_t>(tag));
  buf.insert(buf.end(), data.begin(), data.end());
  return blake3_256(buf);
}

Hash hash_node(const Hash& left, const Hash& right) {
  std::array<std::uint8_t, 65> buf;
  buf[0] = static_cast<std::uint8_t>(Domain::kNode);
  std::copy(left.begin(), left.end(), buf.begin() + 1);
  std::copy(right.begin(), right.end(), buf.begin() + 33);
  return blake3_256(buf.data(), buf.size());
}

Hash zero_hash() { return Hash{}; }

Hash address_of(ByteView public_key) { return blake3_256(public_key.data(), public_key.size()); }

Hash sha256(ByteView msg) { return engine::digest32("sha256", cipherbird_sha256, msg.data(), msg.size()); }

Hash keccak256(ByteView msg) { return engine::digest32("keccak256", cipherbird_keccak256, msg.data(), msg.size()); }

Bytes ripemd160(ByteView msg) { return engine::bytes("ripemd160", cipherbird_ripemd160, msg.data(), msg.size()); }

Bytes derive_key(const std::string& context, ByteView ikm) {
  return engine::bytes("derive_key", cipherbird_blake3_derive_key, context.c_str(), ikm.data(), ikm.size(),
                       std::size_t{32});
}

Bytes random_bytes(std::size_t n) { return engine::bytes("random_bytes", cipherbird_random_bytes, n); }

std::string to_hex(const Hash& h) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string s;
  s.reserve(h.size() * 2);
  for (std::uint8_t b : h) {
    s.push_back(kHex[b >> 4]);
    s.push_back(kHex[b & 0x0F]);
  }
  return s;
}

}  // namespace aviary::crypto
