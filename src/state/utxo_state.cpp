#include "aviary/utxo_state.hpp"

#include <memory>
#include <set>
#include <string>
#include <vector>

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

void encode_outpoint(codec::CodecWriter& w, const UtxoStateMachine::Outpoint& op) {
  w.write_fixed_bytes(view(op.txid), 32);
  w.write_u32(op.index);
}
void encode_output(codec::CodecWriter& w, const UtxoStateMachine::Output& o) {
  w.write_fixed_bytes(view(o.owner), 32);
  w.write_u128(o.amount);
}
UtxoStateMachine::Outpoint decode_outpoint(codec::CodecReader& r) {
  UtxoStateMachine::Outpoint op;
  op.txid = to_hash(r.read_fixed_bytes(32));
  op.index = r.read_u32();
  return op;
}
UtxoStateMachine::Output decode_output(codec::CodecReader& r) {
  UtxoStateMachine::Output o;
  o.owner = to_hash(r.read_fixed_bytes(32));
  o.amount = r.read_u128();
  return o;
}
}  // namespace

UtxoStateMachine::Body UtxoStateMachine::decode_body(const Bytes& body) {
  codec::CodecReader r(view(body));
  Body b;
  b.inputs = r.read_list<Outpoint>([](codec::CodecReader& r) { return decode_outpoint(r); });
  b.outputs = r.read_list<Output>([](codec::CodecReader& r) { return decode_output(r); });
  r.assert_fully_consumed();
  return b;
}

Bytes UtxoStateMachine::encode_body(const Body& b) {
  codec::CodecWriter w;
  w.write_list(b.inputs, [](codec::CodecWriter& w, const Outpoint& op) { encode_outpoint(w, op); });
  w.write_list(b.outputs, [](codec::CodecWriter& w, const Output& o) { encode_output(w, o); });
  return w.take();
}

Bytes UtxoStateMachine::encode_witnesses(const std::vector<Witness>& ws) {
  codec::CodecWriter w;
  w.write_list(ws, [](codec::CodecWriter& w, const Witness& x) {
    w.write_bytes(view(x.pubkey));
    w.write_bytes(view(x.signature));
  });
  return w.take();
}

std::vector<UtxoStateMachine::Witness> UtxoStateMachine::decode_witnesses(const Bytes& bytes) {
  codec::CodecReader r(view(bytes));
  auto ws = r.read_list<Witness>([](codec::CodecReader& r) {
    Witness x;
    x.pubkey = r.read_bytes();
    x.signature = r.read_bytes();
    return x;
  });
  r.assert_fully_consumed();
  return ws;
}

UtxoStateMachine::UtxoStateMachine(codec::u128 flat_fee) : flat_fee_(flat_fee) {}

Bytes UtxoStateMachine::Leaf::preimage(const Outpoint& outpoint, const Output& output) {
  codec::CodecWriter w(84);
  encode_outpoint(w, outpoint);
  encode_output(w, output);
  return w.take();
}

UtxoStateMachine::Outpoint UtxoStateMachine::add_genesis_utxo(const Output& output) {
  Outpoint op;
  op.txid = crypto::zero_hash();
  op.index = static_cast<std::uint32_t>(genesis_counter_++);
  outputs_.put(op, output);
  return op;
}

UtxoStateMachine::Output UtxoStateMachine::get(const Outpoint& op) const {
  const Output* o = outputs_.find(op);
  return o ? *o : Output{};
}

Hash UtxoStateMachine::state_root() const { return outputs_.root(); }

StateProof UtxoStateMachine::prove_outpoint(const Outpoint& target) const { return outputs_.prove(target); }

bool UtxoStateMachine::WitnessCache::contains(const Hash& leaf) const {
  const std::lock_guard lock(mutex_);
  return verified_.contains(leaf);
}

void UtxoStateMachine::WitnessCache::add(const Hash& leaf) {
  const std::lock_guard lock(mutex_);
  verified_.add(leaf);
}

ValidationResult UtxoStateMachine::validate(const Transaction& tx) const {
  // Authorization mode: single-author (one owner for all inputs) or multi-signer
  // (a per-input witness). verify_transaction_signature already checked the
  // single-author envelope signature; witness signatures are checked here,
  // where each input's owner is known.
  const bool witness_mode = tx.algo() == SigAlgo::kUtxoWitness;
  if (!witness_mode && tx.author.size() != 32) {
    return ValidationResult::failure("author is not a 32-byte public key");
  }
  Body b;
  try {
    b = decode_body(tx.body);
  } catch (const codec::CodecError& e) {
    return ValidationResult::failure(std::string("malformed body: ") + e.what());
  }
  if (b.inputs.empty()) {
    return ValidationResult::failure("no inputs (minting is not allowed)");
  }

  std::vector<Witness> witnesses;
  Bytes signing;
  Hash leaf{};
  bool signatures_known = false;
  Hash author_addr{};
  if (witness_mode) {
    try {
      witnesses = decode_witnesses(tx.signature);
    } catch (const codec::CodecError& e) {
      return ValidationResult::failure(std::string("malformed witnesses: ") + e.what());
    }
    if (witnesses.size() != b.inputs.size()) {
      return ValidationResult::failure("witness count does not match input count");
    }
    leaf = tx_leaf_hash(tx.encode());
    signatures_known = witnesses_->contains(leaf);
    if (!signatures_known) signing = tx.signing_bytes();
  } else {
    author_addr = crypto::address_of(view(tx.author));
  }

  // Inputs must be distinct, exist, and be authorized by their owner.
  std::set<Outpoint> seen;
  codec::u128 in_sum = 0;
  for (std::size_t i = 0; i < b.inputs.size(); ++i) {
    const Outpoint& op = b.inputs[i];
    if (!seen.insert(op).second) {
      return ValidationResult::failure("duplicate input (double-spend within tx)");
    }
    const Output* utxo = outputs_.find(op);
    if (utxo == nullptr) {
      return ValidationResult::failure("input not found / already spent");
    }
    if (witness_mode) {
      const Witness& wt = witnesses[i];
      if (wt.pubkey.size() != 32) {
        return ValidationResult::failure("witness public key is not 32 bytes");
      }
      if (crypto::address_of(view(wt.pubkey)) != utxo->owner) {
        return ValidationResult::failure("witness does not own its input");
      }
      if (!signatures_known &&
          (wt.signature.size() != 64 ||
           !crypto::ed25519_verify(view(signing), view(wt.signature), view(wt.pubkey)))) {
        return ValidationResult::failure("invalid witness signature");
      }
    } else if (utxo->owner != author_addr) {
      return ValidationResult::failure("input not owned by signer");
    }
    if (in_sum > kU128Max - utxo->amount) {
      return ValidationResult::failure("input sum overflow");
    }
    in_sum += utxo->amount;
  }
  if (witness_mode && !signatures_known) witnesses_->add(leaf);

  codec::u128 out_sum = 0;
  for (const auto& o : b.outputs) {
    if (out_sum > kU128Max - o.amount) {
      return ValidationResult::failure("output sum overflow");
    }
    out_sum += o.amount;
  }

  // Value must be conserved OR burned as a fee: outputs may not exceed inputs,
  // and the surplus (the fee) must clear the chain minimum. flat_fee_ == 0 keeps
  // the strict conservation rule (in == out).
  if (out_sum > in_sum) {
    return ValidationResult::failure("value not conserved (outputs exceed inputs)");
  }
  if (in_sum - out_sum < flat_fee_) {
    return ValidationResult::failure("fee below chain minimum");
  }
  return ValidationResult::success();
}

void UtxoStateMachine::apply(const Transaction& tx) {
  // Precondition: validate(tx).ok. The fee (inputs - outputs) is burned simply
  // by not creating an output for it.
  const Body b = decode_body(tx.body);
  for (const auto& op : b.inputs) outputs_.erase(op);

  const Hash txid = tx.txid();
  for (std::uint32_t i = 0; i < b.outputs.size(); ++i) {
    outputs_.put(Outpoint{txid, i}, b.outputs[i]);
  }
}

codec::u128 UtxoStateMachine::tx_fee(const Transaction& tx) const {
  // The implicit fee is sum(inputs) - sum(outputs) against the current UTXO set.
  Body b;
  try {
    b = decode_body(tx.body);
  } catch (const codec::CodecError&) {
    return 0;
  }
  codec::u128 in_sum = 0, out_sum = 0;
  for (const auto& op : b.inputs) {
    if (const Output* u = outputs_.find(op)) in_sum += u->amount;
  }
  for (const auto& o : b.outputs) out_sum += o.amount;
  return in_sum >= out_sum ? in_sum - out_sum : 0;
}

std::unique_ptr<StateMachine> UtxoStateMachine::clone() const {
  return std::make_unique<UtxoStateMachine>(*this);
}

Bytes UtxoStateMachine::serialize() const {
  const auto& outputs = outputs_.entries();
  codec::CodecWriter w(28 + outputs.size() * 84);
  w.write_u128(flat_fee_);
  w.write_u64(genesis_counter_);
  w.write_u32(static_cast<std::uint32_t>(outputs.size()));
  for (const auto& [outpoint, output] : outputs) {
    encode_outpoint(w, outpoint);
    encode_output(w, output);
  }
  return w.take();
}

std::unique_ptr<UtxoStateMachine> UtxoStateMachine::deserialize(codec::ByteView bytes) {
  codec::CodecReader r(bytes);
  const codec::u128 flat_fee = r.read_u128();
  auto sm = std::make_unique<UtxoStateMachine>(flat_fee);
  sm->genesis_counter_ = r.read_u64();
  const std::uint32_t n = r.read_u32();
  for (std::uint32_t i = 0; i < n; ++i) {
    Outpoint op = decode_outpoint(r);
    sm->outputs_.put(op, decode_output(r));
  }
  r.assert_fully_consumed();
  return sm;
}

}  // namespace aviary
