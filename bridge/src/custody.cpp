#include <cstring>

#include "abi.hpp"
#include "aviary/codec.hpp"
#include "aviary/crypto.hpp"
#include "aviary/custody_signing.hpp"
#include "aviary/keyring.hpp"
#include "aviary/secret.hpp"

using namespace aviary::abi;

namespace {
aviary::custody::KeyStore* as_ks(AviaryKeyStore k) {
  return object<aviary::custody::KeyStore>(k);
}
}  // namespace

// -- Custodial key store -------------------------------------------------------

AviaryKeyStore aviary_keystore_new(const char* passphrase) {
  return value_call<AviaryKeyStore>(nullptr, [&]() -> AviaryKeyStore {
    return new aviary::custody::KeyStore(
        aviary::custody::KeyStore::create_with_passphrase(passphrase ? passphrase : ""));
  });
}

int aviary_keystore_add_account(AviaryKeyStore ks, const uint8_t* public_key,
                                      size_t pk_len, const uint8_t* secret, size_t sk_len,
                                      uint8_t* out_address) {
  return value_call<int>(1, [&]() -> int {
    aviary::crypto::Hash addr = as_ks(ks)->add_account(
        cbv(public_key, pk_len),
        cbv(secret, sk_len));
    if (out_address != nullptr) std::memcpy(out_address, addr.data(), 32);
    return 0;
  });
}

AviaryBufferResult aviary_keystore_reveal(AviaryKeyStore ks,
                                                      const uint8_t* address) {
  return buffer_call([&] {
    return secret_result(as_ks(ks)->reveal_secret(to_hash32(address)));
  });
}

AviaryBufferResult aviary_keystore_public_key(AviaryKeyStore ks, const uint8_t* address) {
  return buffer_call([&] {
    if (!ks || !address) return error_result("null keystore or address");
    const aviary::Bytes pk = as_ks(ks)->public_key(to_hash32(address));
    if (pk.empty()) return error_result("keystore: unknown account");
    return bytes_result(pk);
  });
}
int aviary_keystore_has(AviaryKeyStore ks, const uint8_t* address) {
  return value_call<int>(0, [&]() -> int {
    return ks && address && as_ks(ks)->has(to_hash32(address)) ? 1 : 0;
  });
}
AviaryBufferResult aviary_keystore_addresses(AviaryKeyStore ks) {
  return buffer_call([&] {
    if (!ks) return error_result("null keystore");
    aviary::codec::CodecWriter w;
    w.write_list(as_ks(ks)->addresses(), [](aviary::codec::CodecWriter& ww, const aviary::crypto::Hash& h) {
      ww.write_bytes(cbv(h.data(), h.size()));
    });
    return bytes_result(w.take());
  });
}
void aviary_keystore_lock(AviaryKeyStore ks) {
  void_call([&] {
    if (ks) as_ks(ks)->lock();
  });
}
AviaryBufferResult aviary_keystore_sign_transfer(AviaryKeyStore ks, uint64_t chain_id,
                                                 const uint8_t* from, const uint8_t* to,
                                                 uint64_t amount, uint64_t nonce, uint64_t fee) {
  return buffer_call([&] {
    if (!ks || !from || !to) return error_result("null keystore or address");
    return bytes_result(aviary::custody::sign_transfer(*as_ks(ks), to_hash32(from), to_hash32(to),
                                                       static_cast<aviary::codec::u128>(amount), nonce,
                                                       static_cast<aviary::codec::u128>(fee), chain_id).encode());
  });
}

AviaryBufferResult aviary_keystore_serialise(AviaryKeyStore ks) {
  return buffer_call([&] {
    return bytes_result(as_ks(ks)->serialise());
  });
}

AviaryKeyStore aviary_keystore_load(const uint8_t* blob, size_t len) {
  return value_call<AviaryKeyStore>(nullptr, [&]() -> AviaryKeyStore {
    return new aviary::custody::KeyStore(
        aviary::custody::KeyStore::load(cbv(blob, len)));
  });
}

int aviary_keystore_unlock(AviaryKeyStore ks, const char* passphrase) {
  return value_call<int>(1, [&]() -> int {
    as_ks(ks)->unlock_with_passphrase(passphrase ? passphrase : "");
    return 0;
  });
}

int aviary_keystore_unlocked(AviaryKeyStore ks) {
  return value_call<int>(0, [&]() -> int {
    return as_ks(ks)->unlocked() ? 1 : 0;
  });
}

void aviary_keystore_free(AviaryKeyStore ks) { delete static_cast<aviary::custody::KeyStore*>(ks); }

// -- Portable account export (tiered encrypted backup) -------------------------

AviaryBufferResult aviary_hybrid_kem_keygen(void) {
  return buffer_call([&] {
    auto kp = aviary::crypto::hybrid_kem_keygen();
    const aviary::WipeGuard wipe_secret(kp.secret_key);
    return account_blob(kp.public_key, kp.secret_key);
  });
}

AviaryBufferResult aviary_portable_seal_passphrase(
    const uint8_t* public_key, size_t pk_len, const uint8_t* secret, size_t sk_len,
    const char* passphrase, uint64_t ops, size_t mem) {
  return buffer_call([&] {
    aviary::custody::PortableAccount acct{
        owned(public_key, pk_len),
        owned(secret, sk_len)};
    const aviary::WipeGuard wipe_secret(acct.secret);
    return bytes_result(acct.seal_passphrase(passphrase ? passphrase : "", ops, mem));
  });
}

AviaryBufferResult aviary_portable_open_passphrase(
    const uint8_t* envelope, size_t env_len, const char* passphrase) {
  return buffer_call([&] {
    auto a = aviary::custody::PortableAccount::open_passphrase(cbv(envelope, env_len),
                                                                    passphrase ? passphrase : "");
    const aviary::WipeGuard wipe_secret(a.secret);
    return account_blob(a.public_key, a.secret);
  });
}

AviaryBufferResult aviary_portable_seal_to(
    const uint8_t* public_key, size_t pk_len, const uint8_t* secret, size_t sk_len,
    const uint8_t* recipient_kem_public, size_t rk_len) {
  return buffer_call([&] {
    aviary::custody::PortableAccount acct{
        owned(public_key, pk_len),
        owned(secret, sk_len)};
    const aviary::WipeGuard wipe_secret(acct.secret);
    return bytes_result(acct.seal_to(cbv(recipient_kem_public, rk_len)));
  });
}

AviaryBufferResult aviary_portable_open_to(
    const uint8_t* envelope, size_t env_len, const uint8_t* recipient_kem_secret, size_t rk_len) {
  return buffer_call([&] {
    auto a = aviary::custody::PortableAccount::open_to(cbv(envelope, env_len),
                                                            cbv(recipient_kem_secret, rk_len));
    const aviary::WipeGuard wipe_secret(a.secret);
    return account_blob(a.public_key, a.secret);
  });
}

AviaryBufferResult aviary_portable_seal_signed_to(
    const uint8_t* public_key, size_t pk_len, const uint8_t* secret, size_t sk_len,
    const uint8_t* recipient_kem_public, size_t rk_len,
    const uint8_t* sender_sig_secret, size_t ss_len) {
  return buffer_call([&] {
    aviary::custody::PortableAccount acct{
        owned(public_key, pk_len),
        owned(secret, sk_len)};
    const aviary::WipeGuard wipe_secret(acct.secret);
    return bytes_result(acct.seal_signed_to(cbv(recipient_kem_public, rk_len),
                                            cbv(sender_sig_secret, ss_len)));
  });
}

AviaryBufferResult aviary_portable_open_signed_from(
    const uint8_t* envelope, size_t env_len, const uint8_t* recipient_kem_secret, size_t rk_len,
    const uint8_t* sender_sig_public, size_t sp_len) {
  return buffer_call([&] {
    auto a = aviary::custody::PortableAccount::open_signed_from(
        cbv(envelope, env_len), cbv(recipient_kem_secret, rk_len), cbv(sender_sig_public, sp_len));
    const aviary::WipeGuard wipe_secret(a.secret);
    return account_blob(a.public_key, a.secret);
  });
}
