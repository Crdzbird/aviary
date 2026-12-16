#include "aviary/committed_map.hpp"

#include <cstdint>
#include <map>
#include <vector>

#include "aviary/codec.hpp"
#include "check.hpp"

using namespace aviary;

namespace {

int mismatches = 0;

void expect(bool condition) {
  if (!condition) ++mismatches;
}

struct Leaf {
  static Bytes preimage(const std::uint32_t& key, const std::uint64_t& value) {
    codec::CodecWriter w;
    w.write_u32(key);
    w.write_u64(value);
    return w.take();
  }
};

using Map = CommittedMap<std::uint32_t, std::uint64_t, Leaf>;
using Reference = std::map<std::uint32_t, std::uint64_t>;

struct Random {
  std::uint64_t state;
  std::uint32_t below(std::uint32_t limit) {
    state = state * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<std::uint32_t>((state >> 33) % limit);
  }
};

std::vector<Hash> leaves_of(const Reference& reference) {
  std::vector<Hash> leaves;
  for (const auto& [key, value] : reference)
    leaves.push_back(crypto::hash_tagged(crypto::Domain::kLeaf, Leaf::preimage(key, value)));
  return leaves;
}

void check_same(const Map& map, const Reference& reference) {
  expect(map.size() == reference.size());
  expect(map.root() == merkle::compute_root(leaves_of(reference)));
}

void check_contents(const Map& map, const Reference& reference, std::uint32_t keys) {
  const std::vector<Hash> leaves = leaves_of(reference);
  for (std::uint32_t key = 0; key < keys; ++key) {
    const auto expected = reference.find(key);
    const std::uint64_t* found = map.find(key);
    expect((found != nullptr) == (expected != reference.end()));
    if (found && expected != reference.end()) expect(*found == expected->second);
    const StateProof proof = map.prove(key);
    expect(proof.present == (expected != reference.end()));
    expect(proof.leaf_count == reference.size());
    if (!proof.present) continue;
    const auto index = static_cast<std::uint32_t>(std::distance(reference.begin(), expected));
    expect(proof.proof.index == index);
    expect(proof.proof.siblings == merkle::make_proof(leaves, index).siblings);
    expect(verify_state_proof(map.root(), proof));
  }
  std::size_t at = 0;
  for (const auto& [key, value] : reference) {
    expect(map.entries()[at].first == key);
    expect(map.entries()[at].second == value);
    ++at;
  }
}

void random_blocks(std::uint64_t seed, std::uint32_t keys, int blocks, std::uint32_t erase_percent) {
  Random random{seed};
  Map committed;
  Reference reference;
  for (int block = 0; block < blocks; ++block) {
    Map working = committed;
    Reference next = reference;
    const std::uint32_t operations = 1 + random.below(block % 7 == 0 ? keys : 12);
    for (std::uint32_t i = 0; i < operations; ++i) {
      const std::uint32_t key = random.below(keys);
      if (random.below(100) < erase_percent) {
        working.erase(key);
        next.erase(key);
        continue;
      }
      const std::uint64_t value = random.below(1u << 30);
      working.put(key, value);
      next[key] = value;
      if (random.below(40) == 0) check_same(working, next);
    }
    check_same(working, next);
    check_same(committed, reference);
    if (random.below(4) == 0) continue;
    committed = working;
    reference = next;
    if (block % 10 == 0) check_contents(committed, reference, keys);
  }
}

void edges() {
  Map map;
  Reference reference;
  check_same(map, reference);
  map.erase(5);
  check_same(map, reference);
  map.put(5, 1);
  map.erase(5);
  check_same(map, reference);
  for (std::uint32_t key = 0; key < 300; ++key) {
    map.put(key, key);
    reference[key] = key;
    check_same(map, reference);
  }
  for (std::uint32_t key = 0; key < 300; ++key) {
    map.erase(299 - key);
    reference.erase(299 - key);
    check_same(map, reference);
  }
  expect(map.size() == 0);
  expect(!map.prove(1).present);
}

}  // namespace

int main() {
  edges();
  CHECK(mismatches == 0);
  for (std::uint64_t seed = 1; seed <= 5; ++seed) {
    random_blocks(seed, 1 + static_cast<std::uint32_t>(seed) * 37, 120, 25);
    random_blocks(seed + 100, 2000, 25, 3);
    random_blocks(seed + 200, 9, 120, 50);
    CHECK(mismatches == 0);
  }
  return bctest::summary();
}
