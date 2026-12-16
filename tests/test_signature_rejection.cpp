#include <functional>
#include <string>
#include <vector>

#include "aviary/crypto.hpp"
#include "aviary/threshold.hpp"
#include "aviary/version.hpp"
#include "check.hpp"

using namespace aviary;
using crypto::Bytes;
using crypto::ByteView;

namespace {
ByteView view(const Bytes& b) { return {b.data(), b.size()}; }

using Verify = std::function<bool(const Bytes& message, const Bytes& signature, const Bytes& key)>;

Bytes resized(Bytes bytes, std::size_t size) {
  bytes.resize(size, 0);
  return bytes;
}

Bytes altered(Bytes bytes) {
  bytes[bytes.size() / 2] ^= 1;
  return bytes;
}

/// Every way an input can be wrong must read as "not valid": a verifier that
/// confuses "bad argument" with "valid" accepts forged transactions.
void rejects_everything_else(const std::string& name, const Verify& verify, const Bytes& message,
                             const Bytes& signature, const Bytes& key) {
  std::printf("== %s ==\n", name.c_str());
  CHECK_MSG(verify(message, signature, key), "the genuine signature is valid");
  CHECK_MSG(!verify(altered(message), signature, key), "another message");
  CHECK_MSG(!verify(message, altered(signature), key), "an altered signature");
  CHECK_MSG(!verify(message, signature, altered(key)), "an altered key");
  for (const std::size_t size : {std::size_t{0}, std::size_t{1}, signature.size() - 1, signature.size() + 1}) {
    const std::string what = "a signature of " + std::to_string(size) + " bytes";
    CHECK_MSG(!verify(message, resized(signature, size), key), what.c_str());
  }
  for (const std::size_t size : {std::size_t{0}, std::size_t{1}, key.size() - 1, key.size() + 1}) {
    const std::string what = "a key of " + std::to_string(size) + " bytes";
    CHECK_MSG(!verify(message, signature, resized(key, size)), what.c_str());
  }
  CHECK_MSG(!verify(message, Bytes(signature.size(), 0), key), "a signature of zeros");
  CHECK_MSG(!verify(message, signature, Bytes(key.size(), 0)), "a key of zeros");
  CHECK_MSG(!verify(message, {}, {}), "no signature and no key");
}
}  // namespace

int main() {
  init();
  const Bytes message(40, 0x5A);

  {
    const crypto::KeyPair kp = crypto::ed25519_keygen();
    rejects_everything_else(
        "ed25519",
        [](const Bytes& m, const Bytes& s, const Bytes& k) { return crypto::ed25519_verify(view(m), view(s), view(k)); },
        message, crypto::ed25519_sign(view(message), view(kp.secret_key)), kp.public_key);
  }
  {
    const crypto::KeyPair kp = crypto::hybrid_sig_keygen();
    rejects_everything_else(
        "ed25519 + ml-dsa-65",
        [](const Bytes& m, const Bytes& s, const Bytes& k) {
          return crypto::hybrid_sig_verify(view(m), view(s), view(k));
        },
        message, crypto::hybrid_sig_sign(view(message), view(kp.secret_key)), kp.public_key);
  }
  {
    const crypto::KeyPair kp = crypto::slh_dsa_keygen();
    rejects_everything_else(
        "slh-dsa",
        [](const Bytes& m, const Bytes& s, const Bytes& k) { return crypto::slh_dsa_verify(view(m), view(s), view(k)); },
        message, crypto::slh_dsa_sign(view(message), view(kp.secret_key)), kp.public_key);
  }
  {
    const Bytes ikm(32, 3);
    const crypto::KeyPair kp = crypto::bls_keygen_from_ikm(view(ikm));
    const Bytes signature = crypto::bls_sign(view(message), view(kp.secret_key));
    rejects_everything_else(
        "bls12-381",
        [](const Bytes& m, const Bytes& s, const Bytes& k) { return crypto::bls_verify(view(m), view(s), view(k)); },
        message, signature, kp.public_key);
    rejects_everything_else(
        "bls12-381 aggregate",
        [](const Bytes& m, const Bytes& s, const Bytes& k) { return crypto::bls_aggregate_verify({m}, {k}, view(s)); },
        message, crypto::bls_aggregate({signature}), kp.public_key);
    CHECK(!crypto::bls_aggregate_verify({}, {}, view(signature)));
    CHECK(!crypto::bls_aggregate_verify({message, message}, {kp.public_key}, view(signature)));
  }
  {
    const crypto::KeyPair kp = crypto::secp256k1_keygen();
    const crypto::Hash digest = crypto::sha256(view(message));
    rejects_everything_else(
        "secp256k1",
        [](const Bytes& m, const Bytes& s, const Bytes& k) { return crypto::secp256k1_verify(view(m), view(s), view(k)); },
        Bytes(digest.begin(), digest.end()),
        resized(crypto::secp256k1_sign({digest.data(), digest.size()}, view(kp.secret_key)), 64),
        crypto::secp256k1_pubkey(view(kp.secret_key), true));
  }
  {
    const Bytes material(32, 4);
    const crypto::KeyPair kp = crypto::bbs_keygen(view(material));
    const Bytes header{1, 2, 3};
    const Bytes signature = crypto::bbs_sign(view(kp.secret_key), view(kp.public_key), view(header), {message});
    rejects_everything_else(
        "bbs",
        [&](const Bytes& m, const Bytes& s, const Bytes& k) {
          return crypto::bbs_verify(view(k), view(s), view(header), {m});
        },
        message, signature, kp.public_key);
    rejects_everything_else(
        "bbs proof",
        [&](const Bytes& m, const Bytes& p, const Bytes& k) {
          return crypto::bbs_proof_verify(view(k), view(p), view(header), {}, {m}, {0});
        },
        message, crypto::bbs_proof_gen(view(kp.public_key), view(signature), view(header), {}, {message}, {0}),
        kp.public_key);
  }

  std::printf("== ecvrf ==\n");
  {
    const crypto::KeyPair kp = crypto::ecvrf_keygen();
    const Bytes proof = crypto::ecvrf_prove(view(kp.secret_key), view(message));
    CHECK(crypto::ecvrf_verify(view(kp.public_key), view(message), view(proof)).has_value());
    CHECK(!crypto::ecvrf_verify(view(kp.public_key), view(message), view(altered(proof))).has_value());
    CHECK(!crypto::ecvrf_verify(view(kp.public_key), view(message), {}).has_value());
    CHECK(!crypto::ecvrf_verify({}, view(message), view(proof)).has_value());
  }

  std::printf("== malformed keys are refused, not used ==\n");
  {
    const Bytes short_key(5, 1);
    CHECK_THROWS(crypto::ed25519_sign(view(message), view(short_key)));
    CHECK_THROWS(crypto::hybrid_sig_sign(view(message), view(short_key)));
    CHECK_THROWS(crypto::bls_sign(view(message), {}));
    CHECK_THROWS(crypto::secp256k1_sign(view(message), view(short_key)));
    CHECK_THROWS(crypto::hybrid_kem_encapsulate(view(short_key)));
    CHECK_THROWS(crypto::StreamEncryptor(view(short_key)));
    CHECK_THROWS(crypto::StreamDecryptor(view(message), {}));
  }

  return bctest::summary();
}
