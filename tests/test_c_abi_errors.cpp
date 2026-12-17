#include <array>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "c_abi_support.hpp"
#include "check.hpp"

using namespace cabi;

namespace {

struct Transfers {
  AviaryNode node = aviary_node_new(7);
  Bytes secret = take(aviary_node_new_account(node));
  Bytes from = address(secret);
  Bytes to = address(take(aviary_node_new_account(node)));
  std::uint64_t nonce = 0;

  Transfers() { CHECK(aviary_node_credit(node, from.data(), 1000) == AVIARY_OK); }
  ~Transfers() { aviary_node_free(node); }
  Transfers(const Transfers&) = delete;
  Transfers& operator=(const Transfers&) = delete;

  static Bytes address(const Bytes& secret) { return take(aviary_account_address(secret.data() + 32, 32)); }

  std::uint64_t produce() {
    (void)take(aviary_node_submit_transfer(node, secret.data(), secret.size(), to.data(), 1, nonce++));
    std::uint64_t height = 0;
    CHECK(aviary_node_produce_block(node, nonce, &height) == 0);
    return height;
  }
};

int always(void*, const std::uint8_t*, std::size_t, const std::uint8_t*, std::size_t) { return 1; }
int sign(void*, const std::uint8_t*, std::size_t, std::uint8_t*, std::size_t, std::size_t* len) {
  *len = 0;
  return 1;
}
std::uint32_t first(void*, std::uint64_t, std::uint32_t) { return 0; }

}  // namespace

int main() {
  CHECK(aviary_init() == 0);

  std::printf("== every kind of failure has its own status ==\n");
  {
    Transfers t;
    CHECK(aviary_last_status() == AVIARY_OK && std::string(aviary_last_error()).empty());
    CHECK(aviary_node_height(nullptr) == 0);
    CHECK(aviary_last_status() == AVIARY_ERR_BAD_INPUT);
    CHECK(std::string(aviary_last_error()) == "null handle");
    CHECK(aviary_node_height(t.node) == 0);
    CHECK(aviary_last_status() == AVIARY_OK && std::string(aviary_last_error()).empty());

    const std::string missing = take_error(aviary_node_block_at(t.node, 9));
    CHECK(aviary_last_status() == AVIARY_ERR_NOT_FOUND && missing == aviary_last_error());
    CHECK(t.produce() == 1);
    CHECK(aviary_node_credit(t.node, t.from.data(), 1) == AVIARY_ERR_GENESIS_SEALED);
    CHECK(aviary_last_status() == AVIARY_ERR_GENESIS_SEALED);

    const Bytes garbage(9, 0xff);
    CHECK(aviary_node_restore(garbage.data(), garbage.size()) == nullptr);
    CHECK(aviary_last_status() != AVIARY_OK && std::strlen(aviary_last_error()) != 0);
    CHECK(aviary_verify_state_proof(t.from.data(), garbage.data(), garbage.size()) == 0);
    CHECK(aviary_last_status() == AVIARY_ERR_BAD_INPUT);

    const Bytes proof = take(aviary_node_prove_account(t.node, t.from.data()));
    CHECK(aviary_verify_state_proof(t.from.data(), proof.data(), proof.size()) == 0);
    CHECK(aviary_last_status() == AVIARY_OK);
  }

  std::printf("== threads do not see each other's failures ==\n");
  {
    std::array<bool, 8> right{};
    std::vector<std::thread> threads;
    for (std::size_t i = 0; i < right.size(); ++i) {
      threads.emplace_back([&right, i] {
        bool all = true;
        for (int round = 0; round < 2000; ++round) {
          if (i % 2 == 0) {
            (void)aviary_node_height(nullptr);
            all = all && aviary_last_status() == AVIARY_ERR_BAD_INPUT;
          } else {
            (void)aviary_version();
            all = all && aviary_last_status() == AVIARY_OK && aviary_last_error()[0] == '\0';
          }
        }
        right[i] = all;
      });
    }
    for (std::thread& t : threads) t.join();
    bool all = true;
    for (const bool r : right) all = all && r;
    CHECK(all);
  }

  std::printf("== a pruned node goes on and still restores ==\n");
  {
    Transfers t;
    CHECK(aviary_node_prune(t.node, 5) == 0);
    for (int i = 0; i < 6; ++i) (void)t.produce();
    CHECK(aviary_node_prune(t.node, 4) == 3);
    (void)take_error(aviary_node_block_at(t.node, 3));
    CHECK(aviary_last_status() == AVIARY_ERR_NOT_FOUND);
    CHECK(!take(aviary_node_block_at(t.node, 4)).empty());
    CHECK(aviary_node_prune(t.node, 1000) == 2);
    CHECK(!take(aviary_node_block_at(t.node, 6)).empty());
    CHECK(t.produce() == 7);

    const Bytes snapshot = take(aviary_node_snapshot(t.node));
    AviaryNode copy = aviary_node_restore(snapshot.data(), snapshot.size());
    CHECK(copy != nullptr && aviary_node_height(copy) == 7);
    CHECK(take(aviary_node_state_root(copy)) == take(aviary_node_state_root(t.node)));
    CHECK(aviary_node_restore_replay(snapshot.data(), snapshot.size()) == nullptr);
    CHECK(std::string(aviary_last_error()).find("pruned") != std::string::npos);
    aviary_node_free(copy);
  }

  std::printf("== refused links, books and ceremonies say why ==\n");
  {
    const auto bad_input = [] { return aviary_last_status() == AVIARY_ERR_BAD_INPUT && *aviary_last_error() != 0; };
    const Bytes junk{1, 2, 3};
    AviaryAddressBook book = aviary_address_book_new();
    CHECK(aviary_address_book_add(book, junk.data(), junk.size()) != AVIARY_OK && bad_input());
    CHECK(aviary_address_book_add(nullptr, junk.data(), junk.size()) != AVIARY_OK && bad_input());
    CHECK(aviary_address_book_merge(book, junk.data(), junk.size()) < 0 && bad_input());
    CHECK(aviary_address_book_merge(nullptr, junk.data(), junk.size()) < 0 && bad_input());
    aviary_address_book_free(book);
    CHECK(aviary_last_status() == AVIARY_ERR_BAD_INPUT);
    CHECK(aviary_noise_complete_responder(nullptr, junk.data(), junk.size()) != AVIARY_OK && bad_input());
    CHECK(aviary_noise_verify_identity_proof(nullptr, junk.data(), junk.size()) != AVIARY_OK && bad_input());
    CHECK(aviary_secure_complete(nullptr, junk.data(), junk.size()) == 0 && bad_input());
    CHECK(aviary_threshold_ceremony_new(junk.data(), junk.data(), junk.size(), junk.data(), junk.size()) == nullptr);
    CHECK(bad_input());
  }

  std::printf("== the shipped components cannot be replaced ==\n");
  {
    for (const char* id : {"bft", "pow", "pos", "vrf-pos"}) {
      CHECK(aviary_registry_add_engine(id, sign, always, nullptr, 0) == 0);
      CHECK(aviary_last_status() == AVIARY_ERR_BAD_INPUT);
    }
    CHECK(aviary_registry_add_proposer("round-robin", first, nullptr) == 0);
    CHECK(aviary_registry_add_engine("mine", sign, always, nullptr, 0) == 1);
    CHECK(aviary_registry_add_engine("mine", sign, always, nullptr, 0) == 1);
    CHECK(aviary_registry_add_proposer("mine", first, nullptr) == 1);
  }
  return bctest::summary();
}
