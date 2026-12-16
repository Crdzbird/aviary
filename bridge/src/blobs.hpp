#pragma once

#include <string>
#include <vector>

#include "abi.hpp"
#include "aviary/codec.hpp"
#include "aviary/types.hpp"

/// The byte layouts lists and records cross the C ABI in.
namespace aviary::abi {

// [count u32]([len u32][bytes])x -> the items.
inline std::vector<aviary::crypto::Bytes> decode_blob_list(aviary::codec::ByteView v) {
  aviary::codec::CodecReader r(v);
  auto items = r.read_list<aviary::crypto::Bytes>([](aviary::codec::CodecReader& rr) { return rr.read_bytes(); });
  r.assert_fully_consumed();
  return items;
}

inline std::vector<aviary::Anchor> decode_anchors(aviary::codec::ByteView v) {
  std::vector<aviary::Anchor> out;
  for (const auto& b : decode_blob_list(v)) out.push_back(aviary::Anchor::decode_all(cbv(b.data(), b.size())));
  return out;
}

inline aviary::Bytes encode_blobs(const std::vector<aviary::Bytes>& parts) {
  aviary::codec::CodecWriter w;
  w.write_list(parts, [](aviary::codec::CodecWriter& ww, const aviary::Bytes& b) { ww.write_bytes(cbv(b.data(), b.size())); });
  return w.take();
}

// [count u32]([len u32][id])x
inline std::vector<std::uint8_t> encode_ids(const std::vector<std::string>& ids) {
  aviary::codec::CodecWriter w;
  w.write_list(ids, [](aviary::codec::CodecWriter& ww, const std::string& id) {
    ww.write_bytes(cbv(reinterpret_cast<const std::uint8_t*>(id.data()), id.size()));
  });
  return w.take();
}

// The record at [key], as its owner, version and value.
inline aviary::Bytes record_bytes(const aviary::Hash* key, const aviary::Hash& owner, std::uint64_t version,
                           const aviary::Bytes& value) {
  aviary::codec::CodecWriter w;
  if (key) w.write_fixed_bytes(aviary::codec::ByteView(key->data(), key->size()), 32);
  w.write_fixed_bytes(aviary::codec::ByteView(owner.data(), owner.size()), 32);
  w.write_u64(version);
  w.write_bytes(aviary::codec::ByteView(value.data(), value.size()));
  return w.take();
}

}  // namespace aviary::abi
