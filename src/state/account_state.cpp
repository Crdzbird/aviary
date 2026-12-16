#include "aviary/account_state.hpp"

#include <memory>
#include <string>

namespace aviary {

namespace {
codec::ByteView view(const Bytes& b) { return codec::ByteView(b.data(), b.size()); }
codec::ByteView view(const Hash& h) { return codec::ByteView(h.data(), h.size()); }

Hash to_hash(const Bytes& b) {
  Hash h{};
  for (std::size_t i = 0; i < 32; ++i) h[i] = b[i];
  return h;
}

constexpr codec::u128 kU128Max = ~static_cast<codec::u128>(0);

}  // namespace

AccountStateMachine::AccountStateMachine(codec::u128 flat_fee) : flat_fee_(flat_fee) {}

Bytes AccountStateMachine::Leaf::preimage(const Hash& address, const Account& account) {
  codec::CodecWriter w(56);
  w.write_fixed_bytes(view(address), 32);
  w.write_u128(account.balance);
  w.write_u64(account.nonce);
  return w.take();
}

AccountStateMachine::Transfer AccountStateMachine::decode_transfer(const Bytes& body) {
  codec::CodecReader r(view(body));
  Transfer t;
  t.nonce = r.read_u64();
  t.recipient = to_hash(r.read_fixed_bytes(32));
  t.amount = r.read_u128();
  r.assert_fully_consumed();
  return t;
}

Bytes AccountStateMachine::encode_transfer(const Transfer& t) {
  codec::CodecWriter w;
  w.write_u64(t.nonce);
  w.write_fixed_bytes(view(t.recipient), 32);
  w.write_u128(t.amount);
  return w.take();
}

void AccountStateMachine::credit_genesis(const Hash& address, codec::u128 amount) {
  Account acc = account(address);
  acc.balance += amount;
  accounts_.put(address, acc);
}

AccountStateMachine::Account AccountStateMachine::account(const Hash& address) const {
  const Account* found = accounts_.find(address);
  return found ? *found : Account{};
}

Hash AccountStateMachine::state_root() const { return accounts_.root(); }

StateProof AccountStateMachine::prove_account(const Hash& address) const { return accounts_.prove(address); }

AccountStateMachine::AccountLeaf AccountStateMachine::decode_account_leaf(
    const Bytes& preimage) {
  codec::CodecReader r(view(preimage));
  AccountLeaf leaf;
  leaf.address = to_hash(r.read_fixed_bytes(32));
  leaf.balance = r.read_u128();
  leaf.nonce = r.read_u64();
  r.assert_fully_consumed();
  return leaf;
}

ValidationResult AccountStateMachine::validate(const Transaction& tx) const {
  // The sender address is BLAKE3(author) for any scheme. Ed25519 keys are a
  // fixed 32 bytes; hybrid (PQ) public keys are larger, and their exact shape is
  // validated by signature verification (run before validate/apply in the ledger
  // and mempool). So enforce the fixed size only for Ed25519.
  if (tx.algo() == SigAlgo::kEd25519) {
    if (tx.author.size() != 32) {
      return ValidationResult::failure("Ed25519 author is not a 32-byte public key");
    }
  } else if (tx.author.empty()) {
    return ValidationResult::failure("empty author");
  }
  Transfer t;
  try {
    t = decode_transfer(tx.body);
  } catch (const codec::CodecError& e) {
    return ValidationResult::failure(std::string("malformed body: ") + e.what());
  }

  const Hash sender = crypto::address_of(view(tx.author));
  const Account acc = account(sender);

  if (t.nonce != acc.nonce) {
    return ValidationResult::failure("nonce mismatch");
  }
  // Sender must cover the transfer plus the total fee: the flat protocol base
  // fee plus the sender's declared priority tip. Guard every sum against u128
  // overflow (an overflow would be a fork).
  const codec::u128 tip = tx.declared_fee();
  if (flat_fee_ > kU128Max - tip) {
    return ValidationResult::failure("fee overflow");
  }
  const codec::u128 total_fee = flat_fee_ + tip;
  if (total_fee > kU128Max - t.amount) {
    return ValidationResult::failure("amount + fee overflow");
  }
  if (acc.balance < t.amount + total_fee) {
    return ValidationResult::failure("insufficient balance for amount + fee");
  }
  // Guard recipient credit against u128 overflow (overflow would be a fork).
  if (sender != t.recipient) {
    const Account rec = account(t.recipient);
    if (rec.balance > kU128Max - t.amount) {
      return ValidationResult::failure("recipient balance overflow");
    }
  }
  return ValidationResult::success();
}

void AccountStateMachine::apply(const Transaction& tx) {
  // Precondition: validate(tx).ok - fields here are known good.
  const Transfer t = decode_transfer(tx.body);
  const Hash sender = crypto::address_of(view(tx.author));

  Account s = account(sender);
  s.balance -= t.amount + flat_fee_ + tx.declared_fee();  // fees burned, not credited
  s.nonce += 1;
  accounts_.put(sender, s);
  // Read the recipient AFTER writing the sender so a self-transfer nets to -fee.
  Account r = account(t.recipient);
  r.balance += t.amount;
  accounts_.put(t.recipient, r);
}

codec::u128 AccountStateMachine::tx_fee(const Transaction& tx) const {
  // The fee is state-independent for the account model: the flat base fee plus
  // the sender's declared priority tip.
  return flat_fee_ + tx.declared_fee();
}

std::optional<std::uint64_t> AccountStateMachine::sequence(const Transaction& tx) const {
  try {
    return decode_transfer(tx.body).nonce;
  } catch (const codec::CodecError&) {
    return std::nullopt;
  }
}

std::optional<std::uint64_t> AccountStateMachine::next_sequence(const Hash& address) const { return account(address).nonce; }

std::unique_ptr<StateMachine> AccountStateMachine::clone() const {
  return std::make_unique<AccountStateMachine>(*this);
}

Bytes AccountStateMachine::serialize() const {
  const auto& accounts = accounts_.entries();
  codec::CodecWriter w(20 + accounts.size() * 56);
  w.write_u128(flat_fee_);
  w.write_u32(static_cast<std::uint32_t>(accounts.size()));
  for (const auto& [address, account] : accounts) {
    w.write_fixed_bytes(view(address), 32);
    w.write_u128(account.balance);
    w.write_u64(account.nonce);
  }
  return w.take();
}

std::unique_ptr<AccountStateMachine> AccountStateMachine::deserialize(codec::ByteView bytes) {
  codec::CodecReader r(bytes);
  const codec::u128 flat_fee = r.read_u128();
  auto sm = std::make_unique<AccountStateMachine>(flat_fee);
  const std::uint32_t n = r.read_u32();
  for (std::uint32_t i = 0; i < n; ++i) {
    Hash addr = to_hash(r.read_fixed_bytes(32));
    Account acc;
    acc.balance = r.read_u128();
    acc.nonce = r.read_u64();
    sm->accounts_.put(addr, acc);
  }
  r.assert_fully_consumed();
  return sm;
}

}  // namespace aviary
