#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include "aviary/codec.hpp"
#include "aviary/committed_map.hpp"
#include "aviary/proofs.hpp"
#include "aviary/state.hpp"

namespace aviary {

/// Account-model state machine (ARCHITECTURE section 5). State is a map
/// `address -> {balance, nonce}`, committed as a Merkle root over canonically
/// encoded, address-sorted account leaves. Replay protection is a monotonic
/// per-account nonce.
///
/// Transaction body layout (canonical): `u64 nonce || fixed32 recipient || u128 amount`.
///
/// The accounts live in a CommittedMap, so copying the state once per block
/// costs only the accounts changed since the last commitment, and the root of a
/// block that moves value between existing accounts costs the changed paths.
class AccountStateMachine : public StateMachine {
 public:
  struct Account {
    codec::u128 balance = 0;
    std::uint64_t nonce = 0;
  };

  /// [flat_fee] is a fixed protocol fee burned from the sender on every applied
  /// transfer (a chain parameter, not committed per-block state). 0 (the default)
  /// is a feeless chain and leaves the state transition byte-identical to a chain
  /// with no fee concept - so existing golden vectors are unaffected.
  explicit AccountStateMachine(codec::u128 flat_fee = 0);

  codec::u128 flat_fee() const { return flat_fee_; }

  /// Genesis helper: credit an address before the chain starts.
  void credit_genesis(const Hash& address, codec::u128 amount);

  Account account(const Hash& address) const;

  StateModel model() const override { return StateModel::kAccount; }
  Hash state_root() const override;
  ValidationResult validate(const Transaction& tx) const override;
  void apply(const Transaction& tx) override;
  codec::u128 tx_fee(const Transaction& tx) const override;
  std::optional<std::uint64_t> sequence(const Transaction& tx) const override;
  std::optional<std::uint64_t> next_sequence(const Hash& address) const override;
  std::unique_ptr<StateMachine> clone() const override;
  Bytes serialize() const override;
  static std::unique_ptr<AccountStateMachine> deserialize(codec::ByteView bytes);

  /// Decodes the account-model transaction body. Throws codec::CodecError on a
  /// malformed body.
  struct Transfer {
    std::uint64_t nonce = 0;
    Hash recipient{};
    codec::u128 amount = 0;
  };
  static Transfer decode_transfer(const Bytes& body);
  static Bytes encode_transfer(const Transfer& t);

  /// A state-inclusion proof that [address] is committed under state_root().
  /// present=false (no proof) if the address has no account.
  StateProof prove_account(const Hash& address) const;

  /// Decode the value committed in an account leaf preimage.
  struct AccountLeaf {
    Hash address{};
    codec::u128 balance = 0;
    std::uint64_t nonce = 0;
  };
  static AccountLeaf decode_account_leaf(const Bytes& preimage);

 private:
  struct Leaf {
    static Bytes preimage(const Hash& address, const Account& account);
  };

  CommittedMap<Hash, Account, Leaf> accounts_;
  codec::u128 flat_fee_ = 0;
};

}  // namespace aviary
