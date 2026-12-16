#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

#include "aviary/account_state.hpp"
#include "aviary/commit_verifier.hpp"
#include "aviary/ledger.hpp"
#include "aviary/mempool.hpp"
#include "aviary/version.hpp"
#include "check.hpp"

using namespace aviary;
using namespace aviary::consensus;

namespace {

constexpr std::uint64_t kChain = 7;

codec::ByteView view(const Bytes& b) { return codec::ByteView(b.data(), b.size()); }

crypto::KeyPair bls_key(std::uint8_t seed) { return crypto::bls_keygen_from_ikm(view(Bytes(32, seed))); }
crypto::KeyPair account(std::uint8_t seed) { return crypto::ed25519_keygen_from_seed(view(Bytes(32, seed))); }
Hash address(const crypto::KeyPair& key) { return crypto::address_of(view(key.public_key)); }

Transaction transfer(const crypto::KeyPair& from, const Hash& to, codec::u128 amount, std::uint64_t nonce) {
  Transaction tx;
  tx.chain_id = kChain;
  tx.body = AccountStateMachine::encode_transfer({nonce, to, amount});
  sign_transaction(tx, from);
  return tx;
}

struct Validators {
  std::vector<crypto::KeyPair> keys;
  ValidatorSet set;

  explicit Validators(std::uint8_t first) : keys(make_keys(first)), set(members(keys)) {}

  static std::vector<crypto::KeyPair> make_keys(std::uint8_t first) {
    std::vector<crypto::KeyPair> out;
    for (std::uint8_t i = 0; i < 4; ++i) out.push_back(bls_key(static_cast<std::uint8_t>(first + i)));
    return out;
  }
  static std::vector<Validator> members(const std::vector<crypto::KeyPair>& keys) {
    std::vector<Validator> out;
    for (const auto& key : keys) out.push_back(Validator{key.public_key, 1});
    return out;
  }
};

CommitCertificate certificate(const std::vector<std::uint32_t>& signers, const Hash& block,
                              const CommitVerifier::Signatures& votes) {
  CommitCertificate cert{5, 1, block, signers, {}};
  std::vector<Bytes> signatures;
  for (std::uint32_t signer : signers) signatures.push_back(votes.at(signer));
  cert.agg_signature = crypto::bls_aggregate(signatures);
  return cert;
}

void certificates() {
  const Validators ours(1), others(40);
  const Hash block = crypto::hash_tagged(crypto::Domain::kLeaf, {1});
  const Hash other_block = crypto::hash_tagged(crypto::Domain::kLeaf, {2});
  CommitVerifier::Signatures votes, other_votes;
  for (std::uint32_t i = 0; i < 4; ++i) {
    votes[i] = sign_vote(kChain, 5, 1, block, i, ours.keys[i]).signature;
    other_votes[i] = sign_vote(kChain, 5, 1, other_block, i, ours.keys[i]).signature;
  }
  const CommitCertificate first = certificate({0, 1, 2}, block, votes);

  std::printf("== a remembered certificate is accepted again, a changed one is not ==\n");
  CommitVerifier verifier(kChain);
  CHECK(verifier.verify(ours.set, first).ok);
  CHECK(verifier.verify(ours.set, first).ok);
  CHECK(!verifier.verify(others.set, first).ok);
  CommitCertificate changed = first;
  changed.round = 2;
  CHECK(!verifier.verify(ours.set, changed).ok);
  changed = first;
  changed.signers = {0, 1, 3};
  CHECK(!verifier.verify(ours.set, changed).ok);
  changed = first;
  changed.agg_signature[10] ^= 1;
  CHECK(!verifier.verify(ours.set, changed).ok);
  CHECK(!verifier.verify(ours.set, changed).ok);
  CHECK(!CommitVerifier(kChain + 1).verify(ours.set, first).ok);

  std::printf("== known votes recognize only certificates built from them ==\n");
  CommitVerifier known(kChain);
  known.trust_votes(ours.set, first, votes);
  CHECK(known.verify(ours.set, certificate({1, 2, 3}, block, votes)).ok);
  CHECK(known.verify(ours.set, certificate({0, 1, 2, 3}, block, votes)).ok);
  CHECK(!known.verify(ours.set, certificate({0, 1}, block, votes)).ok);
  CHECK(!known.verify(ours.set, certificate({0, 1, 2}, block, other_votes)).ok);
  CHECK(!known.verify(others.set, certificate({0, 1, 3}, block, votes)).ok);
  CommitCertificate unsorted = certificate({0, 1, 2}, block, votes);
  unsorted.signers = {1, 0, 2};
  CHECK(!known.verify(ours.set, unsorted).ok);
  CommitCertificate repeated = certificate({0, 1, 2}, block, votes);
  repeated.signers = {0, 1, 1};
  CHECK(!known.verify(ours.set, repeated).ok);

  std::printf("== a certificate with votes not seen before is still verified ==\n");
  CommitVerifier partial(kChain);
  CommitVerifier::Signatures some{{0, votes[0]}, {1, votes[1]}};
  partial.trust_votes(ours.set, first, some);
  CHECK(partial.verify(ours.set, first).ok);
  CHECK(!partial.verify(ours.set, certificate({0, 1, 3}, block, other_votes)).ok);
}

std::unique_ptr<Ledger> ledger(const crypto::KeyPair& rich) {
  auto state = std::make_unique<AccountStateMachine>();
  state->credit_genesis(address(rich), 1000);
  return std::make_unique<Ledger>(ChainSpec{kChain, StateModel::kAccount}, std::move(state));
}

void blocks() {
  const crypto::KeyPair alice = account(1), bob = account(2);
  const Transaction pay = transfer(alice, address(bob), 10, 0);
  const Transaction pay_more = transfer(alice, address(bob), 900, 0);
  auto producer = ledger(alice);
  const Block good = producer->build_block({pay}, 5);
  const Block rival = producer->build_block({pay_more}, 5);

  std::printf("== a prepared result is used only for the same content ==\n");
  auto node = ledger(alice);
  CHECK(node->validate_block(good).ok);
  Block swapped = good;
  swapped.transactions = {pay_more};
  CHECK(node->validate_block(swapped).error == "tx_root mismatch");
  CHECK(!node->process_block(swapped).ok);
  Block lying = good;
  lying.header.state_root = rival.header.state_root;
  CHECK(node->process_block(lying).error == "state_root mismatch");
  Block forged = good;
  forged.transactions[0].signature[3] ^= 1;
  forged.header.tx_root = compute_tx_root(forged.transactions);
  CHECK(node->process_block(forged).error == "invalid tx signature");
  Block early = good;
  early.header.height = 9;
  CHECK(!node->process_block(early).ok);
  CHECK(node->tip().height == 0);

  std::printf("== validating several blocks and applying any of them ==\n");
  CHECK(node->validate_block(good).ok);
  CHECK(node->validate_block(rival).ok);
  Block stamped = good;
  stamped.header.timestamp = 6;
  stamped.header.consensus_data = {1, 2, 3};
  CHECK(node->process_block(stamped).ok);
  CHECK(node->tip().hash() == stamped.header.hash());
  CHECK(node->state().state_root() == good.header.state_root);
  CHECK(!node->process_block(rival).ok);

  std::printf("== a block built here applies, and the next one starts from it ==\n");
  CHECK(producer->process_block(rival).ok);
  CHECK(producer->state().state_root() == rival.header.state_root);
  const Block next = producer->build_block({transfer(bob, address(alice), 1, 0)}, 7);
  CHECK(producer->process_block(next).ok);
  auto replayed = ledger(alice);
  CHECK(replayed->process_block(rival).ok);
  CHECK(replayed->process_block(next).ok);
  CHECK(replayed->snapshot() == producer->snapshot());
}

void stale_transactions() {
  std::printf("== transactions whose nonce is used leave the pool ==\n");
  const crypto::KeyPair alice = account(1), bob = account(2);
  auto chain = ledger(alice);
  Mempool pool;
  const Transaction used = transfer(alice, address(bob), 10, 0);
  const Transaction replaced = transfer(alice, address(bob), 11, 0);
  const Transaction later = transfer(alice, address(bob), 12, 1);
  for (const Transaction* tx : {&used, &replaced, &later}) CHECK(pool.add(*tx, kChain) == AddResult::kAdded);
  CHECK(pool.highest_pending_nonce(address(alice)) == std::uint64_t{1});
  CHECK(chain->process_block(chain->build_block({used}, 1)).ok);
  pool.remove({used.txid()});
  pool.remove_stale(chain->state());
  CHECK(pool.size() == 1);
  CHECK(pool.contains(later.txid()));
  pool.remove({later.txid()});
  CHECK(!pool.highest_pending_nonce(address(alice)));
}

}  // namespace

int main() {
  init();
  certificates();
  blocks();
  stale_transactions();
  return bctest::summary();
}
