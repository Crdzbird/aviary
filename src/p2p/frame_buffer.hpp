#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "aviary/types.hpp"

/// Byte queues behind the TCP transport's frames: a 4-byte big-endian length
/// followed by that many payload bytes. Both consume from the front without
/// moving the remaining bytes each time.
namespace aviary::p2p {

/// Largest payload either side accepts in one frame. A sender's queue is capped
/// at the same size, so no honest peer can produce a larger one.
constexpr std::size_t kMaxFrameBytes = 4u * 1024u * 1024u;
constexpr std::size_t kFrameHeaderBytes = 4;

/// A byte queue that appends at the back and consumes at the front.
class ByteQueue {
 public:
  std::size_t size() const { return bytes_.size() - head_; }
  bool empty() const { return size() == 0; }
  const std::uint8_t* data() const { return bytes_.data() + head_; }

  void append(const std::uint8_t* p, std::size_t n) { bytes_.insert(bytes_.end(), p, p + n); }

  /// Drops the first [n] bytes; more than size() empties the queue.
  void consume(std::size_t n) {
    head_ += std::min(n, size());
    if (head_ == bytes_.size()) {
      bytes_.clear();
      head_ = 0;
      return;
    }
    if (head_ < kCompactAt || head_ * 2 < bytes_.size()) return;
    bytes_.erase(bytes_.begin(), bytes_.begin() + static_cast<std::ptrdiff_t>(head_));
    head_ = 0;
  }

 private:
  static constexpr std::size_t kCompactAt = 64 * 1024;
  Bytes bytes_;
  std::size_t head_ = 0;
};

/// Reassembles frames from a byte stream.
class FrameReader {
 public:
  enum class Status { kNeedMore, kFrame, kTooLarge };

  void append(const std::uint8_t* p, std::size_t n) { queue_.append(p, n); }

  /// Takes the next complete frame into [frame]. kTooLarge means the peer
  /// announced more than kMaxFrameBytes; the stream cannot be resumed.
  Status next(Bytes& frame) {
    if (queue_.size() < kFrameHeaderBytes) return Status::kNeedMore;
    const std::uint8_t* p = queue_.data();
    const std::size_t len = (static_cast<std::size_t>(p[0]) << 24) | (static_cast<std::size_t>(p[1]) << 16) |
                            (static_cast<std::size_t>(p[2]) << 8) | static_cast<std::size_t>(p[3]);
    if (len > kMaxFrameBytes) return Status::kTooLarge;
    if (queue_.size() - kFrameHeaderBytes < len) return Status::kNeedMore;
    frame.assign(p + kFrameHeaderBytes, p + kFrameHeaderBytes + len);
    queue_.consume(kFrameHeaderBytes + len);
    return Status::kFrame;
  }

  /// True once a whole frame of the largest size could be buffered: reading on
  /// before taking frames out would only grow the buffer.
  bool full() const { return queue_.size() >= kFrameHeaderBytes + kMaxFrameBytes; }

 private:
  ByteQueue queue_;
};

/// Appends [payload] to [out] as one frame. Returns false, and appends nothing,
/// when the queue would grow past kMaxFrameBytes plus one header.
inline bool append_frame(ByteQueue& out, const Bytes& payload) {
  if (payload.size() > kMaxFrameBytes) return false;
  if (out.size() > kMaxFrameBytes - payload.size()) return false;
  const std::uint32_t len = static_cast<std::uint32_t>(payload.size());
  const std::uint8_t header[kFrameHeaderBytes] = {
      static_cast<std::uint8_t>(len >> 24), static_cast<std::uint8_t>(len >> 16),
      static_cast<std::uint8_t>(len >> 8), static_cast<std::uint8_t>(len)};
  out.append(header, kFrameHeaderBytes);
  out.append(payload.data(), payload.size());
  return true;
}

}  // namespace aviary::p2p
