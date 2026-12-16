#include "aviary/record_state.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "aviary/crypto.hpp"

namespace aviary {

namespace {

codec::ByteView view(const Bytes& b) { return codec::ByteView(b.data(), b.size()); }
codec::ByteView view(const Hash& h) { return codec::ByteView(h.data(), h.size()); }

Hash to_hash(const Bytes& b) {
  Hash h{};
  std::copy_n(b.begin(), h.size(), h.begin());
  return h;
}

}  // namespace

const RecordStateMachine::Record* RecordStateMachine::record(const Hash& key) const {
  const Content* found = slots_.find(Slot{Kind::kRecord, key});
  return found ? found->record.get() : nullptr;
}

std::uint64_t RecordStateMachine::nonce(const Hash& address) const {
  const Content* found = slots_.find(Slot{Kind::kNonce, address});
  return found ? found->nonce : 0;
}

void RecordStateMachine::store(const Hash& key, Record record) {
  if (this->record(key) == nullptr) ++records_;
  slots_.put(Slot{Kind::kRecord, key}, Content{std::make_shared<const Record>(std::move(record)), 0});
}

RecordStateMachine::Write RecordStateMachine::decode_write(const Bytes& body) {
  codec::CodecReader r(view(body));
  Write w;
  w.nonce = r.read_u64();
  w.key = to_hash(r.read_fixed_bytes(32));
  w.op = r.read_u8();
  w.value = r.read_bytes();
  r.assert_fully_consumed();
  return w;
}

Bytes RecordStateMachine::encode_write(const Write& w) {
  codec::CodecWriter out;
  out.write_u64(w.nonce);
  out.write_fixed_bytes(view(w.key), 32);
  out.write_u8(w.op);
  out.write_bytes(view(w.value));
  return out.take();
}

Bytes RecordStateMachine::Leaf::preimage(const Slot& slot, const Content& content) {
  codec::CodecWriter w;
  w.write_u8(static_cast<std::uint8_t>(slot.kind));
  w.write_fixed_bytes(view(slot.id), 32);
  if (slot.kind == Kind::kNonce) {
    w.write_u64(content.nonce);
    return w.take();
  }
  w.write_fixed_bytes(view(content.record->owner), 32);
  w.write_u64(content.record->version);
  w.write_bytes(view(content.record->value));
  return w.take();
}

Hash RecordStateMachine::state_root() const { return slots_.root(); }

ValidationResult RecordStateMachine::validate(const Transaction& tx) const {
  if (tx.algo() == SigAlgo::kEd25519) {
    if (tx.author.size() != 32) return ValidationResult::failure("Ed25519 author is not a 32-byte public key");
  } else if (tx.author.empty()) {
    return ValidationResult::failure("empty author");
  }
  Write w;
  try {
    w = decode_write(tx.body);
  } catch (const codec::CodecError& e) {
    return ValidationResult::failure(std::string("malformed body: ") + e.what());
  }
  const Hash author = crypto::address_of(view(tx.author));
  if (w.nonce != nonce(author)) return ValidationResult::failure("nonce mismatch");
  if (w.value.size() > kMaxValue) return ValidationResult::failure("value exceeds 64 KiB");
  const Record* existing = record(w.key);
  if (existing && existing->owner != author) return ValidationResult::failure("not the record owner");
  switch (w.op) {
    case kPut:
      return ValidationResult::success();
    case kTransfer:
      if (!existing) return ValidationResult::failure("no such record");
      if (w.value.size() != 32) return ValidationResult::failure("new owner is not a 32-byte address");
      return ValidationResult::success();
    case kDelete:
      if (!existing) return ValidationResult::failure("no such record");
      if (!w.value.empty()) return ValidationResult::failure("delete carries a value");
      return ValidationResult::success();
    default:
      return ValidationResult::failure("unknown record op");
  }
}

void RecordStateMachine::apply(const Transaction& tx) {
  const Write w = decode_write(tx.body);
  const Hash author = crypto::address_of(view(tx.author));
  slots_.put(Slot{Kind::kNonce, author}, Content{nullptr, nonce(author) + 1});
  if (w.op == kDelete) {
    slots_.erase(Slot{Kind::kRecord, w.key});
    --records_;
    return;
  }
  const Record* existing = record(w.key);
  Record next = existing ? *existing : Record{author, 0, {}};
  next.version += 1;
  if (w.op == kPut) next.value = w.value;
  if (w.op == kTransfer) next.owner = to_hash(w.value);
  store(w.key, std::move(next));
}

std::optional<std::uint64_t> RecordStateMachine::sequence(const Transaction& tx) const {
  try {
    return decode_write(tx.body).nonce;
  } catch (const codec::CodecError&) {
    return std::nullopt;
  }
}

std::optional<std::uint64_t> RecordStateMachine::next_sequence(const Hash& address) const { return nonce(address); }

std::unique_ptr<StateMachine> RecordStateMachine::clone() const {
  return std::make_unique<RecordStateMachine>(*this);
}

Bytes RecordStateMachine::serialize() const {
  const auto& slots = slots_.entries();
  const auto first_nonce = slots.begin() + static_cast<std::ptrdiff_t>(records_);
  codec::CodecWriter w;
  w.write_u32(static_cast<std::uint32_t>(records_));
  std::for_each(slots.begin(), first_nonce, [&w](const auto& entry) {
    const Record& rec = *entry.second.record;
    w.write_fixed_bytes(view(entry.first.id), 32);
    w.write_fixed_bytes(view(rec.owner), 32);
    w.write_u64(rec.version);
    w.write_bytes(view(rec.value));
  });
  w.write_u32(static_cast<std::uint32_t>(slots.size() - records_));
  std::for_each(first_nonce, slots.end(), [&w](const auto& entry) {
    w.write_fixed_bytes(view(entry.first.id), 32);
    w.write_u64(entry.second.nonce);
  });
  return w.take();
}

std::unique_ptr<RecordStateMachine> RecordStateMachine::deserialize(codec::ByteView bytes) {
  codec::CodecReader r(bytes);
  auto sm = std::make_unique<RecordStateMachine>();
  const std::uint32_t n = r.read_u32();
  for (std::uint32_t i = 0; i < n; ++i) {
    const Hash key = to_hash(r.read_fixed_bytes(32));
    Record rec;
    rec.owner = to_hash(r.read_fixed_bytes(32));
    rec.version = r.read_u64();
    rec.value = r.read_bytes();
    sm->store(key, std::move(rec));
  }
  const std::uint32_t m = r.read_u32();
  for (std::uint32_t i = 0; i < m; ++i) {
    const Hash addr = to_hash(r.read_fixed_bytes(32));
    sm->slots_.put(Slot{Kind::kNonce, addr}, Content{nullptr, r.read_u64()});
  }
  r.assert_fully_consumed();
  return sm;
}

StateProof RecordStateMachine::prove_record(const Hash& key) const {
  return slots_.prove(Slot{Kind::kRecord, key});
}

RecordStateMachine::RecordLeaf RecordStateMachine::decode_record_leaf(const Bytes& preimage) {
  codec::CodecReader r(view(preimage));
  if (r.read_u8() != static_cast<std::uint8_t>(Kind::kRecord)) throw codec::CodecError("not a record leaf");
  RecordLeaf leaf;
  leaf.key = to_hash(r.read_fixed_bytes(32));
  leaf.owner = to_hash(r.read_fixed_bytes(32));
  leaf.version = r.read_u64();
  leaf.value = r.read_bytes();
  r.assert_fully_consumed();
  return leaf;
}

}  // namespace aviary
