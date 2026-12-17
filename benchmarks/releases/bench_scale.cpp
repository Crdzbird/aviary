#include <sys/resource.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include "aviary_c.h"

/// What an app feels as its chain grows: opening the engine, hashing, a large
/// state, long queues, snapshots and memory. Uses only functions that 1.1.1
/// already had, so the same program measures any release since.
namespace {
using Bytes = std::vector<std::uint8_t>;
using Clock = std::chrono::steady_clock;

Bytes take(AviaryBufferResult r) {
  if (r.error != nullptr) {
    const std::string reason = r.error;
    aviary_str_free(r.error);
    throw std::runtime_error(reason);
  }
  Bytes out(r.buf.data, r.buf.data + r.buf.len);
  aviary_buffer_free(&r.buf);
  return out;
}

double microseconds(const std::function<void()>& work) {
  const auto start = Clock::now();
  work();
  return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

void row(const char* path, const std::string& work, std::size_t count, double total) {
  std::printf("%s\t%s\t%.3f\tus\n", path, work.c_str(), total / double(count));
}

double peak_megabytes() {
  rusage usage{};
  getrusage(RUSAGE_SELF, &usage);
#ifdef __APPLE__
  return double(usage.ru_maxrss) / 1e6;
#else
  return double(usage.ru_maxrss) / 1e3;
#endif
}

struct Account {
  Bytes secret, address;
};

Account funded(AviaryNode node) {
  Account a;
  a.secret = take(aviary_node_new_account(node));
  a.address = take(aviary_account_address(a.secret.data() + 32, a.secret.size() - 32));
  aviary_node_credit(node, a.address.data(), 1'000'000'000);
  return a;
}

void submit(AviaryNode node, const Account& from, const Bytes& to, std::uint64_t nonce) {
  take(aviary_node_submit_transfer(node, from.secret.data(), from.secret.size(), to.data(), 1, nonce));
}

void produce(AviaryNode node, std::uint64_t timestamp) {
  std::uint64_t height = 0;
  if (aviary_node_produce_block(node, timestamp, &height) != 0) throw std::runtime_error("produce_block");
}

void hashing() {
  for (const std::size_t size : {std::size_t{32}, std::size_t{1024}, std::size_t{65536}}) {
    const Bytes message(size, 7);
    const std::size_t count = size > 4096 ? 2000 : 20000;
    const std::string work = "Hash " + std::to_string(size) + " bytes";
    row("hash", work, count, microseconds([&] {
          for (std::size_t i = 0; i < count; ++i) take(aviary_hash(message.data(), message.size()));
        }));
  }
}

void large_state() {
  constexpr std::size_t kAccounts = 100'000, kBlocks = 50, kPerBlock = 10;
  AviaryNode node = aviary_node_new(1);
  Bytes address(32, 0);
  for (std::size_t i = 0; i < kAccounts; ++i) {
    for (int b = 0; b < 4; ++b) address[b] = std::uint8_t(i >> (8 * b));
    aviary_node_credit(node, address.data(), 1);
  }
  const Account sender = funded(node);
  produce(node, 1);
  double total = 0;
  std::uint64_t nonce = 0;
  for (std::size_t b = 0; b < kBlocks; ++b) {
    for (std::size_t i = 0; i < kPerBlock; ++i) submit(node, sender, address, nonce++);
    total += microseconds([&] { produce(node, b + 2); });
  }
  row("large state", "Block of 10 transfers over 100,000 accounts", kBlocks, total);
  Bytes snapshot;
  row("large state", "Write a snapshot", 1, microseconds([&] { snapshot = take(aviary_node_snapshot(node)); }));
  row("large state", "Open a snapshot", 1, microseconds([&] {
        AviaryNode back = aviary_node_restore(snapshot.data(), snapshot.size());
        if (back == nullptr) throw std::runtime_error("restore");
        aviary_node_free(back);
      }));
  aviary_node_free(node);
}

void long_queue() {
  constexpr std::size_t kSenders = 64, kEach = 60;
  AviaryNode node = aviary_node_new(1);
  std::vector<Account> senders;
  for (std::size_t i = 0; i < kSenders; ++i) senders.push_back(funded(node));
  double nonces = 0;
  for (std::size_t n = 0; n < kEach; ++n) {
    for (const Account& a : senders) {
      std::uint64_t next = 0;
      nonces += microseconds([&] { next = aviary_node_next_nonce(node, a.address.data()); });
      if (next != n) throw std::runtime_error("next nonce");
      submit(node, a, senders[0].address, next);
    }
  }
  row("long queue", "Next nonce while 3,840 transfers queue up", kSenders * kEach, nonces);
  double blocks = 0;
  for (std::uint64_t timestamp = 1; aviary_node_mempool_size(node) > 0; ++timestamp)
    blocks += microseconds([&] { produce(node, timestamp); });
  row("long queue", "Finalize a transfer out of 3,840 queued", kSenders * kEach, blocks);
  aviary_node_free(node);
}
}  // namespace

int main() {
  try {
    row("start", "Initialize the engine", 1, microseconds([] { aviary_init(); }));
    hashing();
    long_queue();
    large_state();
    std::printf("memory\tPeak of this program\t%.1f\tMB\n", peak_megabytes());
  } catch (const std::exception& e) {
    std::fprintf(stderr, "bench_scale: %s\n", e.what());
    return 1;
  }
  return 0;
}
