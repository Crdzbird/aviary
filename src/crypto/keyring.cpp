#include "aviary/keyring.hpp"

#include <stdexcept>
#include <utility>

#include "aviary/codec.hpp"
#include "aviary/secret.hpp"
#include "cipherbird_call.hpp"

namespace aviary::custody {

namespace {
namespace engine = crypto::engine;

CryptoKeyringHandle keyring(void* h) { return static_cast<CryptoKeyringHandle>(h); }

// Hex of an address, usable as NUL-terminated AAD (raw address bytes may contain
// zero bytes, which a C string would truncate).
std::string aad_for(const Hash& address) {
  static const char* kHex = "0123456789abcdef";
  std::string s;
  s.reserve(64);
  for (std::uint8_t b : address) {
    s.push_back(kHex[b >> 4]);
    s.push_back(kHex[b & 0x0F]);
  }
  return s;
}

codec::ByteView view(const Bytes& b) { return codec::ByteView(b.data(), b.size()); }
}  // namespace

// -- Keyring -----------------------------------------------------------------

Keyring Keyring::create() {
  CryptoKeyringHandle h = nullptr;
  engine::check(cipherbird_keyring_create(&h), "custody: keyring create");
  return Keyring(h);
}

Keyring::Keyring(Keyring&& o) noexcept : h_(std::exchange(o.h_, nullptr)) {}
Keyring& Keyring::operator=(Keyring&& o) noexcept {
  std::swap(h_, o.h_);
  return *this;
}
Keyring::~Keyring() { cipherbird_keyring_free(keyring(h_)); }

bool Keyring::add_device_slot(ByteView factor_key) {
  return cipherbird_keyring_add_device_slot(keyring(h_), factor_key.data(), factor_key.size()) == CIPHERBIRD_OK;
}

bool Keyring::add_passphrase_slot(std::string_view passphrase, bool sensitive) {
  const SecretText p(passphrase);
  return cipherbird_keyring_add_passphrase_slot(keyring(h_), p.c_str(), sensitive ? 1 : 0) == CIPHERBIRD_OK;
}

std::size_t Keyring::slot_count() const { return cipherbird_keyring_slot_count(keyring(h_)); }

bool Keyring::remove_slot(std::size_t index) {
  return cipherbird_keyring_remove_slot(keyring(h_), index) == CIPHERBIRD_OK;
}

Bytes Keyring::serialise() const {
  return engine::bytes("custody: keyring serialise", cipherbird_keyring_serialise, keyring(h_));
}

Keyring Keyring::deserialise(ByteView blob) {
  CryptoKeyringHandle h = nullptr;
  engine::check(cipherbird_keyring_deserialise(blob.data(), blob.size(), &h), "custody: keyring deserialise");
  return Keyring(h);
}

Bytes Keyring::unlock_with_device(ByteView factor_key) const {
  return engine::bytes("custody: keyring unlock (device)", cipherbird_keyring_unlock_with_device, keyring(h_),
                       factor_key.data(), factor_key.size());
}

Bytes Keyring::unlock_with_passphrase(std::string_view passphrase) const {
  const SecretText p(passphrase);
  return engine::bytes("custody: keyring unlock (passphrase)", cipherbird_keyring_unlock_with_passphrase,
                       keyring(h_), p.c_str());
}

// -- Vault (committing AEAD keyed by the master) -----------------------------

Vault::Vault(ByteView master_key) : master_(master_key.begin(), master_key.end()) {}
Vault::Vault(Vault&& o) noexcept : master_(std::move(o.master_)) {}
Vault& Vault::operator=(Vault&& o) noexcept {
  std::swap(master_, o.master_);
  return *this;
}
Vault::~Vault() { wipe_memory(master_.data(), master_.size()); }

SealedBlob Vault::seal(ByteView plaintext, std::string_view aad) const {
  const auto* aadp = reinterpret_cast<const std::uint8_t*>(aad.data());
  return engine::bytes("custody: vault seal", cipherbird_committing_encrypt, plaintext.data(), plaintext.size(), master_.data(), master_.size(), aadp, aad.size());
}

Bytes Vault::open(const SealedBlob& blob, std::string_view aad) const {
  const auto* aadp = reinterpret_cast<const std::uint8_t*>(aad.data());
  return engine::bytes("custody: vault open", cipherbird_committing_decrypt, blob.data(), blob.size(), master_.data(), master_.size(), aadp, aad.size());
}

SealedBlob Vault::seal_max(ByteView plaintext, std::string_view aad) const {
  const auto* aadp = reinterpret_cast<const std::uint8_t*>(aad.data());
  return engine::bytes("custody: vault seal (molecular)", cipherbird_molecular_seal_with_key, plaintext.data(), plaintext.size(), master_.data(), master_.size(), aadp, aad.size());
}

Bytes Vault::open_max(const SealedBlob& blob, std::string_view aad) const {
  const auto* aadp = reinterpret_cast<const std::uint8_t*>(aad.data());
  return engine::bytes("custody: vault open (molecular)", cipherbird_molecular_open_with_key, blob.data(), blob.size(), master_.data(), master_.size(), aadp, aad.size());
}

// -- PortableAccount (tiered account export) ---------------------------------

namespace {
// Fixed domain AAD - every tier binds it, so an envelope can't be reinterpreted
// as a different context.
constexpr const char* kPortableAad = "aviary.portable-account.v1";
codec::ByteView portable_aad() {
  return codec::ByteView(reinterpret_cast<const std::uint8_t*>(kPortableAad),
                         std::char_traits<char>::length(kPortableAad));
}
}  // namespace

Bytes PortableAccount::encode() const {
  codec::CodecWriter w;
  w.write_u8(1);  // payload version
  w.write_bytes(view(public_key));
  w.write_bytes(view(secret));
  return w.take();
}

PortableAccount PortableAccount::decode(codec::ByteView bytes) {
  codec::CodecReader r(bytes);
  if (r.read_u8() != 1) throw codec::CodecError("unsupported PortableAccount version");
  PortableAccount a;
  a.public_key = r.read_bytes();
  a.secret = r.read_bytes();
  r.assert_fully_consumed();
  return a;
}

Bytes PortableAccount::seal_passphrase(std::string_view passphrase, std::uint64_t ops,
                                       std::size_t mem) const {
  Bytes payload = encode();
  const WipeGuard wipe_payload(payload);
  const SecretText p(passphrase);
  const auto aad = portable_aad();
  return engine::bytes("custody: portable seal (passphrase)", cipherbird_molecular_seal, payload.data(), payload.size(), p.c_str(), aad.data(), aad.size(), ops, mem);
}

PortableAccount PortableAccount::open_passphrase(codec::ByteView envelope,
                                                 std::string_view passphrase) {
  const SecretText p(passphrase);
  const auto aad = portable_aad();
  Bytes payload = engine::bytes("custody: portable open (passphrase)", cipherbird_molecular_open, envelope.data(), envelope.size(), p.c_str(), aad.data(), aad.size());
  const WipeGuard wipe_payload(payload);
  return decode(view(payload));
}

Bytes PortableAccount::seal_to(ByteView recipient_kem_public) const {
  Bytes payload = encode();
  const WipeGuard wipe_payload(payload);
  return crypto::pq_seal_to(view(payload), recipient_kem_public, portable_aad());
}

PortableAccount PortableAccount::open_to(codec::ByteView envelope, ByteView recipient_kem_secret) {
  Bytes payload = crypto::pq_open(envelope, recipient_kem_secret, portable_aad());
  const WipeGuard wipe_payload(payload);
  return decode(view(payload));
}

Bytes PortableAccount::seal_signed_to(ByteView recipient_kem_public, ByteView sender_sig_secret) const {
  Bytes payload = encode();
  const WipeGuard wipe_payload(payload);
  return crypto::pq_seal_signed_to(view(payload), recipient_kem_public, sender_sig_secret,
                                   portable_aad());
}

PortableAccount PortableAccount::open_signed_from(codec::ByteView envelope,
                                                  ByteView recipient_kem_secret,
                                                  ByteView sender_sig_public) {
  Bytes payload = crypto::pq_open_signed(envelope, recipient_kem_secret, sender_sig_public, portable_aad());
  const WipeGuard wipe_payload(payload);
  return decode(view(payload));
}

// -- KeyStore ----------------------------------------------------------------

KeyStore KeyStore::create_with_passphrase(std::string_view passphrase, bool sensitive) {
  Keyring kr = Keyring::create();
  if (!kr.add_passphrase_slot(passphrase, sensitive)) {
    throw std::runtime_error("custody: could not add passphrase slot");
  }
  Bytes master = kr.unlock_with_passphrase(passphrase);
  const WipeGuard wipe_master(master);
  KeyStore ks(std::move(kr));
  ks.vault_.emplace(view(master));
  return ks;
}

Hash KeyStore::add_account(ByteView public_key, ByteView secret) {
  if (!vault_) throw std::runtime_error("custody: key store is locked");
  const Hash address = crypto::address_of(public_key);
  Entry e;
  e.public_key.assign(public_key.begin(), public_key.end());
  e.sealed = vault_->seal_max(secret, aad_for(address));  // new entries: cascade
  e.seal_version = SealVersion::kMolecular;
  entries_[address] = std::move(e);
  return address;
}

std::vector<Hash> KeyStore::addresses() const {
  std::vector<Hash> out;
  out.reserve(entries_.size());
  for (const auto& [addr, _] : entries_) out.push_back(addr);
  return out;
}

Bytes KeyStore::public_key(const Hash& address) const {
  auto it = entries_.find(address);
  return it == entries_.end() ? Bytes{} : it->second.public_key;
}

Bytes KeyStore::reveal_secret(const Hash& address) const {
  if (!vault_) throw std::runtime_error("custody: key store is locked");
  auto it = entries_.find(address);
  if (it == entries_.end()) throw std::runtime_error("custody: unknown address");
  const Entry& e = it->second;
  return e.seal_version == SealVersion::kMolecular ? vault_->open_max(e.sealed, aad_for(address))
                                                   : vault_->open(e.sealed, aad_for(address));
}

// Portable export/import: the plaintext payload is {public_key, secret} in the
// canonical codec, sealed by MolecularVault's passphrase mode (Argon2id -> the
// cascade). The AAD is a fixed domain string so an envelope can't be replayed
// into a different context; the address is recomputed from the public key.
namespace {
constexpr const char* kExportAad = "aviary.account.export.v1";
}

Bytes KeyStore::export_account(const Hash& address, std::string_view passphrase,
                               std::uint64_t ops, std::size_t mem) const {
  auto it = entries_.find(address);
  if (it == entries_.end()) throw std::runtime_error("custody: unknown address");
  Bytes secret = reveal_secret(address);  // also checks unlocked
  const WipeGuard wipe_secret(secret);

  codec::CodecWriter w;
  w.write_bytes(view(it->second.public_key));
  w.write_bytes(view(secret));
  Bytes payload = w.take();
  const WipeGuard wipe_payload(payload);

  const SecretText p(passphrase);
  const auto* aadp = reinterpret_cast<const std::uint8_t*>(kExportAad);
  return engine::bytes("custody: account export", cipherbird_molecular_seal, payload.data(), payload.size(), p.c_str(), aadp, std::char_traits<char>::length(kExportAad), ops, mem);
}

PortableAccount KeyStore::extract(const Hash& address) const {
  auto it = entries_.find(address);
  if (it == entries_.end()) throw std::runtime_error("custody: unknown address");
  return PortableAccount{it->second.public_key, reveal_secret(address)};  // reveal checks unlocked
}

Hash KeyStore::absorb(const PortableAccount& account) {
  return add_account(view(account.public_key), view(account.secret));  // reseals under our master
}

Hash KeyStore::import_account(ByteView envelope, std::string_view passphrase) {
  if (!vault_) throw std::runtime_error("custody: key store is locked");
  const SecretText p(passphrase);
  const auto* aadp = reinterpret_cast<const std::uint8_t*>(kExportAad);
  Bytes payload = engine::bytes("custody: account import", cipherbird_molecular_open, envelope.data(), envelope.size(), p.c_str(), aadp, std::char_traits<char>::length(kExportAad));
  const WipeGuard wipe_payload(payload);
  codec::CodecReader r(view(payload));
  const Bytes public_key = r.read_bytes();
  Bytes secret = r.read_bytes();
  const WipeGuard wipe_secret(secret);
  r.assert_fully_consumed();
  return add_account(view(public_key), view(secret));  // reseals under THIS master
}

void KeyStore::unlock_with_passphrase(std::string_view passphrase) {
  Bytes master = keyring_.unlock_with_passphrase(passphrase);
  const WipeGuard wipe_master(master);
  vault_.emplace(view(master));
}

void KeyStore::unlock_with_device(ByteView factor_key) {
  Bytes master = keyring_.unlock_with_device(factor_key);
  const WipeGuard wipe_master(master);
  vault_.emplace(view(master));
}

Bytes KeyStore::serialise() const {
  const Bytes keyring_blob = keyring_.serialise();
  codec::CodecWriter w;
  w.write_u8(2);  // format v2: per-entry seal version
  w.write_bytes(view(keyring_blob));
  w.write_u32(static_cast<std::uint32_t>(entries_.size()));
  for (const auto& [addr, e] : entries_) {  // map -> deterministic, address-sorted
    w.write_fixed_bytes(codec::ByteView(addr.data(), addr.size()), 32);
    w.write_bytes(view(e.public_key));
    w.write_bytes(view(e.sealed));
    w.write_u8(static_cast<std::uint8_t>(e.seal_version));
  }
  return w.take();
}

KeyStore KeyStore::load(ByteView blob) {
  codec::CodecReader r(codec::ByteView(blob.data(), blob.size()));
  const std::uint8_t version = r.read_u8();
  if (version != 1 && version != 2) {
    throw std::runtime_error("custody: unsupported key-store version");
  }
  const Bytes keyring_blob = r.read_bytes();
  KeyStore ks(Keyring::deserialise(view(keyring_blob)));
  const std::uint32_t n = r.read_u32();
  for (std::uint32_t i = 0; i < n; ++i) {
    Bytes addr_bytes = r.read_fixed_bytes(32);
    Hash address{};
    for (std::size_t j = 0; j < 32; ++j) address[j] = addr_bytes[j];
    Entry e;
    e.public_key = r.read_bytes();
    e.sealed = r.read_bytes();
    if (version >= 2) {
      const std::uint8_t sv = r.read_u8();
      if (sv != 1 && sv != 2) throw std::runtime_error("custody: unknown entry seal version");
      e.seal_version = static_cast<SealVersion>(sv);
    } else {
      e.seal_version = SealVersion::kCommitting;  // v1 stores sealed with the committing AEAD
    }
    ks.entries_[address] = std::move(e);
  }
  r.assert_fully_consumed();
  return ks;  // locked (no vault)
}

}  // namespace aviary::custody
