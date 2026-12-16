#include <utility>

#include "cipherbird_call.hpp"

namespace aviary::crypto {

// -- Hybrid KEM and recipient-bound seals -------------------------------------

KeyPair hybrid_kem_keygen() { return engine::key_pair("hybrid_kem_keygen", cipherbird_hybrid_kem_keygen); }

KemEncaps hybrid_kem_encapsulate(ByteView public_key) {
  engine::Owned<CryptoKemEncapsResult, cipherbird_kem_encaps_free> r;
  engine::check(cipherbird_hybrid_kem_encapsulate(public_key.data(), public_key.size(), r.out()),
                "hybrid_kem_encapsulate");
  return KemEncaps{engine::take(r->ciphertext), engine::take(r->shared_secret)};
}

Bytes hybrid_kem_decapsulate(ByteView ciphertext, ByteView secret_key) {
  return engine::bytes("hybrid_kem_decapsulate", cipherbird_hybrid_kem_decapsulate, ciphertext.data(),
                       ciphertext.size(), secret_key.data(), secret_key.size());
}

Bytes pq_seal_to(ByteView plaintext, ByteView recipient_kem_public, ByteView aad) {
  return engine::bytes("pq_seal_to", cipherbird_suite_seal_pq, plaintext.data(), plaintext.size(),
                       recipient_kem_public.data(), recipient_kem_public.size(), aad.data(), aad.size());
}

Bytes pq_open(ByteView envelope, ByteView recipient_kem_secret, ByteView aad) {
  return engine::bytes("pq_open", cipherbird_suite_open_pq, envelope.data(), envelope.size(),
                       recipient_kem_secret.data(), recipient_kem_secret.size(), aad.data(), aad.size());
}

Bytes pq_seal_signed_to(ByteView plaintext, ByteView recipient_kem_public, ByteView signer_sig_secret, ByteView aad) {
  return engine::bytes("pq_seal_signed_to", cipherbird_suite_seal_signed_pq, plaintext.data(), plaintext.size(),
                       recipient_kem_public.data(), recipient_kem_public.size(), signer_sig_secret.data(),
                       signer_sig_secret.size(), aad.data(), aad.size());
}

Bytes pq_open_signed(ByteView envelope, ByteView recipient_kem_secret, ByteView signer_sig_public, ByteView aad) {
  return engine::bytes("pq_open_signed", cipherbird_suite_open_signed_pq, envelope.data(), envelope.size(),
                       recipient_kem_secret.data(), recipient_kem_secret.size(), signer_sig_public.data(),
                       signer_sig_public.size(), aad.data(), aad.size());
}

// -- Forward-secret ratchet (CipherBird session) ------------------------------

namespace {
CryptoSession session(void* h) { return static_cast<CryptoSession>(h); }
CryptoNoiseHandle noise(void* h) { return static_cast<CryptoNoiseHandle>(h); }
CryptoStreamEncHandle encoder(void* h) { return static_cast<CryptoStreamEncHandle>(h); }
CryptoStreamDecHandle decoder(void* h) { return static_cast<CryptoStreamDecHandle>(h); }
constexpr std::uint8_t kMessageTag = 0;
constexpr std::uint8_t kFinalTag = 3;
}  // namespace

KeyPair Ratchet::generate_prekey() {
  return engine::key_pair("session_generate_prekey", cipherbird_session_generate_prekey);
}

std::pair<Ratchet, Bytes> Ratchet::initiate(ByteView responder_prekey_pub) {
  CryptoSession h = nullptr;
  engine::check(cipherbird_session_initiate(responder_prekey_pub.data(), responder_prekey_pub.size(), &h),
                "session_initiate");
  Ratchet ratchet(h);
  Bytes handshake = engine::bytes("session_handshake", cipherbird_session_handshake, h);
  return {std::move(ratchet), std::move(handshake)};
}

Ratchet Ratchet::accept(ByteView handshake, ByteView prekey_pub, ByteView prekey_sec) {
  CryptoSession h = nullptr;
  engine::check(cipherbird_session_accept(handshake.data(), handshake.size(), prekey_pub.data(), prekey_pub.size(),
                                          prekey_sec.data(), prekey_sec.size(), &h),
                "session_accept");
  return Ratchet(h);
}

Bytes Ratchet::encrypt(ByteView plaintext, ByteView aad) {
  return engine::bytes("session_encrypt", cipherbird_session_encrypt, session(h_), plaintext.data(), plaintext.size(),
                       aad.data(), aad.size());
}

Bytes Ratchet::decrypt(ByteView frame, ByteView aad) {
  return engine::bytes("session_decrypt", cipherbird_session_decrypt, session(h_), frame.data(), frame.size(),
                       aad.data(), aad.size());
}

Ratchet::Ratchet(Ratchet&& o) noexcept : h_(std::exchange(o.h_, nullptr)) {}
Ratchet& Ratchet::operator=(Ratchet&& o) noexcept {
  std::swap(h_, o.h_);
  return *this;
}
Ratchet::~Ratchet() { cipherbird_session_free(session(h_)); }

// -- Noise XX -----------------------------------------------------------------

KeyPair x25519_keygen() { return engine::key_pair("x25519_keygen", cipherbird_x25519_keygen); }

Noise::Noise(bool initiator, ByteView static_pub, ByteView static_sec, ByteView prologue) {
  CryptoNoiseHandle h = nullptr;
  engine::check(cipherbird_noise_create(initiator ? 1 : 0, static_pub.data(), static_pub.size(), static_sec.data(),
                                        static_sec.size(), prologue.data(), prologue.size(), &h),
                "noise_create");
  h_ = h;
}

Bytes Noise::write_message(ByteView payload) {
  return engine::bytes("noise_write_message", cipherbird_noise_write_message, noise(h_), payload.data(),
                       payload.size());
}

Bytes Noise::read_message(ByteView message) {
  return engine::bytes("noise_read_message", cipherbird_noise_read_message, noise(h_), message.data(),
                       message.size());
}

bool Noise::handshake_finished() const { return cipherbird_noise_handshake_finished(noise(h_)) == 1; }

Hash Noise::handshake_hash() const {
  return engine::digest32("noise_handshake_hash", cipherbird_noise_handshake_hash, noise(h_));
}

Bytes Noise::remote_static() const {
  return engine::bytes("noise_remote_static", cipherbird_noise_remote_static, noise(h_));
}

void Noise::split() { engine::check(cipherbird_noise_split(noise(h_)), "noise_split"); }

Bytes Noise::encrypt(ByteView plaintext, ByteView ad) {
  return engine::bytes("noise_encrypt", cipherbird_noise_encrypt, noise(h_), plaintext.data(), plaintext.size(),
                       ad.data(), ad.size());
}

Bytes Noise::decrypt(ByteView record, ByteView ad) {
  return engine::bytes("noise_decrypt", cipherbird_noise_decrypt, noise(h_), record.data(), record.size(), ad.data(),
                       ad.size());
}

Noise::Noise(Noise&& o) noexcept : h_(std::exchange(o.h_, nullptr)) {}
Noise& Noise::operator=(Noise&& o) noexcept {
  std::swap(h_, o.h_);
  return *this;
}
Noise::~Noise() { cipherbird_noise_free(noise(h_)); }

// -- SecretStream -------------------------------------------------------------

StreamEncryptor::StreamEncryptor(ByteView key32) {
  engine::require_size(key32, 32, "stream key");
  CryptoStreamEncHandle h = nullptr;
  engine::check(cipherbird_stream_enc_create(key32.data(), &h), "stream_enc_create");
  h_ = h;
  try {
    header_ = engine::bytes("stream_enc_header", cipherbird_stream_enc_header, h);
  } catch (...) {
    cipherbird_stream_enc_free(h);
    throw;
  }
}

StreamEncryptor::~StreamEncryptor() { cipherbird_stream_enc_free(encoder(h_)); }

StreamEncryptor::StreamEncryptor(StreamEncryptor&& o) noexcept
    : h_(std::exchange(o.h_, nullptr)), header_(std::move(o.header_)) {}

StreamEncryptor& StreamEncryptor::operator=(StreamEncryptor&& o) noexcept {
  std::swap(h_, o.h_);
  std::swap(header_, o.header_);
  return *this;
}

Bytes StreamEncryptor::push(ByteView plaintext, bool final_chunk) {
  return engine::bytes("stream_enc_push", cipherbird_stream_enc_push, encoder(h_), plaintext.data(), plaintext.size(),
                       final_chunk ? kFinalTag : kMessageTag);
}

StreamDecryptor::StreamDecryptor(ByteView key32, ByteView header24) {
  engine::require_size(key32, 32, "stream key");
  engine::require_size(header24, 24, "stream header");
  CryptoStreamDecHandle h = nullptr;
  engine::check(cipherbird_stream_dec_create(key32.data(), header24.data(), &h), "stream_dec_create");
  h_ = h;
}

StreamDecryptor::~StreamDecryptor() { cipherbird_stream_dec_free(decoder(h_)); }

StreamDecryptor::StreamDecryptor(StreamDecryptor&& o) noexcept : h_(std::exchange(o.h_, nullptr)) {}

StreamDecryptor& StreamDecryptor::operator=(StreamDecryptor&& o) noexcept {
  std::swap(h_, o.h_);
  return *this;
}

Bytes StreamDecryptor::pull(ByteView ciphertext, bool* is_final) {
  std::uint8_t tag = 0;
  Bytes out = engine::bytes("stream_dec_pull", cipherbird_stream_dec_pull, decoder(h_), ciphertext.data(),
                            ciphertext.size(), &tag);
  if (is_final) *is_final = tag == kFinalTag;
  return out;
}

}  // namespace aviary::crypto
