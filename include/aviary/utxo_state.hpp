#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "aviary/codec.hpp"
#include "aviary/committed_map.hpp"
#include "aviary/proofs.hpp"
#include "aviary/signature_cache.hpp"
#include "aviary/state.hpp"

namespace aviary {

/// UTXO-model state machine (ARCHITECTURE section 5). State is the set of unspent
/// outputs, committed as a Merkle root over canonically encoded, outpoint-sorted
/// UTXO leaves. Replay protection is intrinsic: an outpoint is spendable once.
///
/// M1 simplification: a transaction has a single signer ([Transaction::author]),
/// so every input it spends must be owned by that author.
///
/// **Fees.** A transaction may spend more than it creates; the surplus
/// `sum(inputs) - sum(outputs)` is the fee (burned, no fee output). A chain sets
/// a minimum via [flat_fee]; 0 (the default) requires exact value conservation,
/// byte-identical to a chain with no fee concept.
///
/// The unspent outputs live in a CommittedMap, so copying the state once per
/// block costs only the outputs created and spent since the last commitment.
///
/// Body layout (canonical): `list<Outpoint> inputs || list<Output> outputs`,
/// where `Outpoint = fixed32 txid || u32 index` and `Output = fixed32 owner || u128 amount`.
class UtxoStateMachine : public StateMachine {
 public:
  struct Outpoint {
    Hash txid{};
    std::uint32_t index = 0;
    bool operator<(const Outpoint& o) const {
      return txid != o.txid ? txid < o.txid : index < o.index;
    }
    bool operator==(const Outpoint& o) const {
      return txid == o.txid && index == o.index;
    }
  };
  struct Output {
    Hash owner{};
    codec::u128 amount = 0;
  };
  struct Body {
    std::vector<Outpoint> inputs;
    std::vector<Output> outputs;
  };

  /// One input's authorization (multi-signer / kUtxoWitness txs): the owner's
  /// Ed25519 public key + a signature over the tx's signing_bytes. Witnesses are
  /// carried, one per input in input order, in Transaction::signature.
  struct Witness {
    Bytes pubkey;
    Bytes signature;
  };
  static Bytes encode_witnesses(const std::vector<Witness>& ws);
  static std::vector<Witness> decode_witnesses(const Bytes& bytes);

  /// [flat_fee] is the minimum fee (surplus of inputs over outputs) a spend must
  /// pay; 0 (the default) requires exact value conservation.
  explicit UtxoStateMachine(codec::u128 flat_fee = 0);

  codec::u128 flat_fee() const { return flat_fee_; }

  /// Genesis helper: create an unspent output and return its (synthetic)
  /// outpoint, so tests/genesis can later spend it.
  Outpoint add_genesis_utxo(const Output& output);

  bool has(const Outpoint& op) const { return outputs_.find(op) != nullptr; }
  Output get(const Outpoint& op) const;
  std::size_t utxo_count() const { return outputs_.size(); }

  StateModel model() const override { return StateModel::kUtxo; }
  Hash state_root() const override;
  ValidationResult validate(const Transaction& tx) const override;
  void apply(const Transaction& tx) override;
  codec::u128 tx_fee(const Transaction& tx) const override;
  std::unique_ptr<StateMachine> clone() const override;
  Bytes serialize() const override;
  static std::unique_ptr<UtxoStateMachine> deserialize(codec::ByteView bytes);

  static Body decode_body(const Bytes& body);
  static Bytes encode_body(const Body& b);

  /// State-inclusion proof that [op] is an unspent output under state_root().
  StateProof prove_outpoint(const Outpoint& op) const;

 private:
  struct Leaf {
    static Bytes preimage(const Outpoint& outpoint, const Output& output);
  };

  /// Transactions whose witness signatures all verified: admission, building
  /// and validating a block each check them, every time on another copy of the
  /// state. Copies share it and may be on different threads, hence the lock.
  class WitnessCache {
   public:
    bool contains(const Hash& leaf) const;
    void add(const Hash& leaf);

   private:
    mutable std::mutex mutex_;
    VerifiedSet verified_;
  };

  CommittedMap<Outpoint, Output, Leaf> outputs_;
  std::shared_ptr<WitnessCache> witnesses_ = std::make_shared<WitnessCache>();
  codec::u128 flat_fee_ = 0;
  std::uint64_t genesis_counter_ = 0;
};

}  // namespace aviary
