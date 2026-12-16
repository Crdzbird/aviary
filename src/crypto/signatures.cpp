#include <optional>
#include <stdexcept>
#include <vector>

#include "cipherbird_call.hpp"

namespace aviary::crypto {

// -- Ed25519 ------------------------------------------------------------------

KeyPair ed25519_keygen() { return engine::key_pair("ed25519_keygen", cipherbird_ed25519_keygen); }

KeyPair ed25519_keygen_from_seed(ByteView seed) {
  return engine::key_pair("ed25519_keygen_from_seed", cipherbird_ed25519_keygen_from_seed, seed.data(), seed.size());
}

Bytes ed25519_sign(ByteView msg, ByteView secret_key) {
  return engine::bytes("ed25519_sign", cipherbird_ed25519_sign, msg.data(), msg.size(), secret_key.data(),
                       secret_key.size());
}

bool ed25519_verify(ByteView msg, ByteView sig, ByteView public_key) {
  return engine::verified(cipherbird_ed25519_verify(msg.data(), msg.size(), sig.data(), sig.size(),
                                                    public_key.data(), public_key.size()),
                          "ed25519_verify");
}

// -- Hybrid signature: Ed25519 + ML-DSA-65 ------------------------------------

KeyPair hybrid_sig_keygen() { return engine::key_pair("hybrid_sig_keygen", cipherbird_hybrid_sig_keygen); }

Bytes hybrid_sig_sign(ByteView msg, ByteView secret_key) {
  return engine::bytes("hybrid_sig_sign", cipherbird_hybrid_sig_sign, msg.data(), msg.size(), secret_key.data(),
                       secret_key.size());
}

bool hybrid_sig_verify(ByteView msg, ByteView sig, ByteView public_key) {
  return engine::verified(cipherbird_hybrid_sig_verify(msg.data(), msg.size(), sig.data(), sig.size(),
                                                       public_key.data(), public_key.size()),
                          "hybrid_sig_verify");
}

// -- SLH-DSA (FIPS 205), fixed SLH-DSA-SHA2-128s profile ----------------------

KeyPair slh_dsa_keygen() {
  return engine::key_pair("slh_dsa_keygen", cipherbird_slh_dsa_keygen, CIPHERBIRD_SLH_DSA_128S,
                          CIPHERBIRD_SLH_DSA_SHA2);
}

Bytes slh_dsa_sign(ByteView msg, ByteView secret_key) {
  return engine::bytes("slh_dsa_sign", cipherbird_slh_dsa_sign, msg.data(), msg.size(), secret_key.data(),
                       secret_key.size(), CIPHERBIRD_SLH_DSA_128S, CIPHERBIRD_SLH_DSA_SHA2);
}

bool slh_dsa_verify(ByteView msg, ByteView sig, ByteView public_key) {
  return engine::verified(cipherbird_slh_dsa_verify(msg.data(), msg.size(), sig.data(), sig.size(), public_key.data(),
                                                    public_key.size(), CIPHERBIRD_SLH_DSA_128S,
                                                    CIPHERBIRD_SLH_DSA_SHA2),
                          "slh_dsa_verify");
}

// -- ECVRF (RFC 9381) ---------------------------------------------------------

KeyPair ecvrf_keygen() { return engine::key_pair("ecvrf_keygen", cipherbird_ecvrf_keygen); }

Bytes ecvrf_public_key(ByteView sk) {
  return engine::bytes("ecvrf_public_key", cipherbird_ecvrf_public_key, sk.data(), sk.size());
}

Bytes ecvrf_prove(ByteView sk, ByteView alpha) {
  return engine::bytes("ecvrf_prove", cipherbird_ecvrf_prove, sk.data(), sk.size(), alpha.data(), alpha.size());
}

Bytes ecvrf_proof_to_hash(ByteView pi) {
  return engine::bytes("ecvrf_proof_to_hash", cipherbird_ecvrf_proof_to_hash, pi.data(), pi.size());
}

std::optional<Bytes> ecvrf_verify(ByteView pk, ByteView alpha, ByteView pi) {
  engine::Buffer out;
  const CryptoStatus status = cipherbird_ecvrf_verify(pk.data(), pk.size(), alpha.data(), alpha.size(), pi.data(),
                                                      pi.size(), out.out());
  if (!engine::verified(status, "ecvrf_verify")) return std::nullopt;
  return engine::take(*out);
}

// -- BLS12-381 ----------------------------------------------------------------

KeyPair bls_keygen_from_ikm(ByteView ikm) {
  return engine::key_pair("bls_keygen_from_ikm", cipherbird_bls_keygen_from_ikm, ikm.data(), ikm.size());
}

Bytes bls_sign(ByteView msg, ByteView secret_key) {
  return engine::bytes("bls_sign", cipherbird_bls_sign, msg.data(), msg.size(), secret_key.data(), secret_key.size());
}

bool bls_verify(ByteView msg, ByteView sig, ByteView public_key) {
  return engine::verified(cipherbird_bls_verify(msg.data(), msg.size(), sig.data(), sig.size(), public_key.data(),
                                                public_key.size()),
                          "bls_verify");
}

Bytes bls_aggregate(const std::vector<Bytes>& sigs) {
  if (sigs.empty()) throw std::runtime_error("bls_aggregate: no signatures");
  const engine::Views v(sigs);
  return engine::bytes("bls_aggregate", cipherbird_bls_aggregate, v.data.data(), v.sizes.data(), v.data.size());
}

bool bls_aggregate_verify(const std::vector<Bytes>& msgs, const std::vector<Bytes>& pubkeys, ByteView agg_sig) {
  if (msgs.size() != pubkeys.size() || msgs.empty()) return false;
  const engine::Views m(msgs);
  const engine::Views p(pubkeys);
  return engine::verified(cipherbird_bls_aggregate_verify(m.data.data(), m.sizes.data(), p.data.data(),
                                                          p.sizes.data(), msgs.size(), agg_sig.data(), agg_sig.size()),
                          "bls_aggregate_verify");
}

// -- secp256k1 (interop) ------------------------------------------------------

KeyPair secp256k1_keygen() { return engine::key_pair("secp256k1_keygen", cipherbird_secp256k1_keygen); }

Bytes secp256k1_pubkey(ByteView secret_key, bool compressed) {
  return engine::bytes("secp256k1_pubkey", cipherbird_secp256k1_pubkey, secret_key.data(), secret_key.size(),
                       compressed ? 1 : 0);
}

Bytes secp256k1_sign(ByteView digest32, ByteView secret_key) {
  engine::require_size(digest32, 32, "secp256k1_sign digest");
  return engine::bytes("secp256k1_sign", cipherbird_secp256k1_sign, digest32.data(), secret_key.data(),
                       secret_key.size());
}

bool secp256k1_verify(ByteView digest32, ByteView sig, ByteView pubkey) {
  if (digest32.size() != 32) return false;
  return engine::verified(cipherbird_secp256k1_verify(digest32.data(), sig.data(), sig.size(), pubkey.data(),
                                                      pubkey.size()),
                          "secp256k1_verify");
}

Bytes secp256k1_recover(ByteView digest32, ByteView sig65) {
  engine::require_size(digest32, 32, "secp256k1_recover digest");
  engine::require_size(sig65, 65, "secp256k1_recover signature");
  return engine::bytes("secp256k1_recover", cipherbird_secp256k1_recover, digest32.data(), sig65.data());
}

}  // namespace aviary::crypto
