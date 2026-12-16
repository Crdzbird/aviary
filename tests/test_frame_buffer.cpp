#include <cstdint>
#include <vector>

#include "check.hpp"
#include "p2p/frame_buffer.hpp"

using namespace aviary;
using p2p::ByteQueue;
using p2p::FrameReader;

namespace {
Bytes payload(std::size_t size, std::uint8_t first) {
  Bytes out(size);
  for (std::size_t i = 0; i < size; ++i) out[i] = static_cast<std::uint8_t>(first + i * 7);
  return out;
}
}  // namespace

int main() {
  std::printf("== frames survive any split of the stream ==\n");
  for (const std::size_t step : {std::size_t{1}, std::size_t{3}, std::size_t{1000}, std::size_t{1u << 20}}) {
    const std::vector<Bytes> sent{payload(0, 0), payload(1, 1), payload(70000, 2), payload(5, 3)};
    ByteQueue wire;
    for (const Bytes& p : sent) CHECK(p2p::append_frame(wire, p));
    FrameReader reader;
    std::vector<Bytes> received;
    while (!wire.empty()) {
      const std::size_t n = std::min(step, wire.size());
      reader.append(wire.data(), n);
      wire.consume(n);
      for (Bytes frame; reader.next(frame) == FrameReader::Status::kFrame;) received.push_back(frame);
    }
    CHECK(received == sent);
  }

  std::printf("== an announced length over the limit is refused before any payload arrives ==\n");
  {
    FrameReader reader;
    Bytes frame;
    const std::uint8_t header[4] = {0x00, 0x40, 0x00, 0x01};
    reader.append(header, 3);
    CHECK(reader.next(frame) == FrameReader::Status::kNeedMore);
    reader.append(header + 3, 1);
    CHECK(reader.next(frame) == FrameReader::Status::kTooLarge);
    FrameReader largest;
    const std::uint8_t allowed[4] = {0x00, 0x40, 0x00, 0x00};
    largest.append(allowed, 4);
    CHECK(largest.next(frame) == FrameReader::Status::kNeedMore);
  }

  std::printf("== a peer that does not read cannot grow the send queue without bound ==\n");
  {
    ByteQueue queue;
    const Bytes chunk(1u << 20, 1);
    std::size_t queued = 0;
    while (queued < 100 && p2p::append_frame(queue, chunk)) ++queued;
    CHECK(queued > 0 && queued < 100);
    CHECK(queue.size() <= p2p::kMaxFrameBytes + 100 * p2p::kFrameHeaderBytes);
    const std::size_t before = queue.size();
    CHECK(!p2p::append_frame(queue, Bytes(p2p::kMaxFrameBytes + 1, 0)));
    CHECK(queue.size() == before);
  }

  std::printf("== consuming keeps the remaining bytes in order ==\n");
  {
    ByteQueue queue;
    const Bytes data = payload(300000, 9);
    queue.append(data.data(), data.size());
    Bytes out;
    while (!queue.empty()) {
      const std::size_t n = std::min<std::size_t>(777, queue.size());
      out.insert(out.end(), queue.data(), queue.data() + n);
      queue.consume(n);
    }
    CHECK(out == data);
    queue.consume(10);
    CHECK(queue.empty());
  }
  return bctest::summary();
}
