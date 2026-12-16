#include <stdexcept>
#include <utility>
#include <vector>

#include "blobs.hpp"
#include "aviary/credential_gate.hpp"
#include "aviary/noise_session.hpp"
#include "aviary/peer_book.hpp"

using namespace aviary::abi;

namespace {
namespace cg = aviary::consensus;

cg::CredentialGate* as_gate(AviaryCredentialGate g) {
  return object<cg::CredentialGate>(g);
}
}  // namespace

// -- Address book, Noise session, admission handshake ----------------------------

namespace {
aviary::p2p::AddressBook* as_book(AviaryAddressBook b) { return object<aviary::p2p::AddressBook>(b); }

struct NoiseBox {
  aviary::p2p::NoiseSession session;
  aviary::Bytes handshake;
};
NoiseBox* as_noise(AviaryNoiseSession s) { return object<NoiseBox>(s); }

aviary::p2p::NoiseSession::Identity noise_identity(const uint8_t* blob, size_t len) {
  const auto parts = decode_blob_list(cbv(blob, len));
  if (parts.size() != 4) throw std::runtime_error("noise: identity must hold four keys");
  return aviary::p2p::NoiseSession::Identity{{parts[0], parts[1]}, {parts[2], parts[3]}};
}

aviary::Bytes be(std::uint64_t v, int width) {
  aviary::Bytes out(static_cast<std::size_t>(width));
  for (int i = width - 1; i >= 0; --i) { out[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(v & 0xff); v >>= 8; }
  return out;
}
}  // namespace

AviaryBufferResult aviary_peer_record_sign(uint32_t id, const char* host, uint16_t port,
                                           const uint8_t* kem_pk, size_t kem_len,
                                           const uint8_t* sig_pk, size_t sig_len,
                                           const uint8_t* prekey, size_t prekey_len,
                                           const uint8_t* sig_secret, size_t secret_len) {
  return buffer_call([&] {
    if (!host || !kem_pk || !sig_pk || !sig_secret) return error_result("null host or key");
    aviary::p2p::PeerRecord r;
    r.id = id;
    r.host = host;
    r.port = port;
    r.kem_pk = owned(kem_pk, kem_len);
    r.sig_pk = owned(sig_pk, sig_len);
    if (prekey && prekey_len) r.prekey = owned(prekey, prekey_len);
    r.sign(owned(sig_secret, secret_len));
    if (!r.verify()) return error_result("peer record: the secret does not match sig_pk");
    return bytes_result(r.encode());
  });
}

int aviary_peer_record_verify(const uint8_t* record, size_t len) {
  return value_call<int>(0, [&]() -> int {
    if (!record) return 0;
    return aviary::p2p::PeerRecord::decode_all(cbv(record, len)).verify() ? 1 : 0;
  });
}

AviaryBufferResult aviary_peer_record_fields(const uint8_t* record, size_t len) {
  return buffer_call([&] {
    if (!record) return error_result("null record");
    const auto r = aviary::p2p::PeerRecord::decode_all(cbv(record, len));
    return bytes_result(encode_blobs({be(r.id, 4), aviary::Bytes(r.host.begin(), r.host.end()), be(r.port, 2),
                                      r.kem_pk, r.sig_pk, r.prekey, r.signature}));
  });
}

AviaryAddressBook aviary_address_book_new(void) {
  return value_call<AviaryAddressBook>(nullptr, [&]() -> AviaryAddressBook {
    return new aviary::p2p::AddressBook();
  });
}

AviaryAddressBook aviary_address_book_decode(const uint8_t* book, size_t len) {
  return value_call<AviaryAddressBook>(nullptr, [&]() -> AviaryAddressBook {
    if (!book && len) return nullptr;
    return new aviary::p2p::AddressBook(aviary::p2p::AddressBook::decode(cbv(book, len)));
  });
}

AviaryBufferResult aviary_address_book_encode(AviaryAddressBook b) {
  return buffer_call([&] {
    if (!b) return error_result("null address book");
    return bytes_result(as_book(b)->encode());
  });
}

int aviary_address_book_add(AviaryAddressBook b, const uint8_t* record, size_t len) {
  return value_call<int>(AVIARY_ERR_BAD_INPUT, [&]() -> int {
    if (!b || !record) return AVIARY_ERR_BAD_INPUT;
    as_book(b)->add(aviary::p2p::PeerRecord::decode_all(cbv(record, len))); return AVIARY_OK;
  });
}

int64_t aviary_address_book_merge(AviaryAddressBook b, const uint8_t* book, size_t len) {
  return value_call<int64_t>(-1, [&]() -> int64_t {
    if (!b) return -1;
    return static_cast<int64_t>(as_book(b)->merge(aviary::p2p::AddressBook::decode(cbv(book, len))));
  });
}

AviaryBufferResult aviary_address_book_get(AviaryAddressBook b, uint32_t id) {
  return buffer_call([&] {
    if (!b) return error_result("null address book");
    const auto* r = as_book(b)->get(id);
    if (!r) return error_result("address book: unknown peer");
    return bytes_result(r->encode());
  });
}

int aviary_address_book_contains(AviaryAddressBook b, uint32_t id) {
  return value_call<int>(0, [&]() -> int {
    return b && as_book(b)->contains(id) ? 1 : 0;
  });
}

uint64_t aviary_address_book_size(AviaryAddressBook b) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    return b ? static_cast<uint64_t>(as_book(b)->size()) : 0;
  });
}

AviaryBufferResult aviary_address_book_records(AviaryAddressBook b) {
  return buffer_call([&] {
    if (!b) return error_result("null address book");
    std::vector<aviary::Bytes> parts;
    for (const auto& r : as_book(b)->all()) parts.push_back(r.encode());
    return bytes_result(encode_blobs(parts));
  });
}

void aviary_address_book_free(AviaryAddressBook b) { delete static_cast<aviary::p2p::AddressBook*>(b); }

AviaryBufferResult aviary_noise_identity_generate(void) {
  return buffer_call([&] {
    const auto id = aviary::p2p::NoiseSession::generate_identity();
    return bytes_result(encode_blobs({id.noise_static.public_key, id.noise_static.secret_key,
                                      id.sig.public_key, id.sig.secret_key}));
  });
}

AviaryNoiseSession aviary_noise_initiate(const uint8_t* identity, size_t identity_len,
                                         const uint8_t* prologue, size_t prologue_len) {
  return value_call<AviaryNoiseSession>(nullptr, [&]() -> AviaryNoiseSession {
    if (!identity) return nullptr;
    auto [session, msg0] = aviary::p2p::NoiseSession::begin_initiator(
        noise_identity(identity, identity_len), prologue_len ? owned(prologue, prologue_len) : aviary::Bytes{});
    return new NoiseBox{std::move(session), std::move(msg0)};
  });
}

AviaryNoiseSession aviary_noise_accept(const uint8_t* identity, size_t identity_len,
                                       const uint8_t* msg0, size_t msg0_len,
                                       const uint8_t* prologue, size_t prologue_len) {
  return value_call<AviaryNoiseSession>(nullptr, [&]() -> AviaryNoiseSession {
    if (!identity || !msg0) return nullptr;
    auto [session, msg1] = aviary::p2p::NoiseSession::accept_responder(
        noise_identity(identity, identity_len), owned(msg0, msg0_len),
        prologue_len ? owned(prologue, prologue_len) : aviary::Bytes{});
    return new NoiseBox{std::move(session), std::move(msg1)};
  });
}

AviaryBufferResult aviary_noise_handshake_message(AviaryNoiseSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null noise session");
    return bytes_result(as_noise(s)->handshake);
  });
}

AviaryBufferResult aviary_noise_complete_initiator(AviaryNoiseSession s, const uint8_t* msg1, size_t len) {
  return buffer_call([&] {
    if (!s || !msg1) return error_result("null noise session or message");
    return bytes_result(as_noise(s)->session.complete_initiator(owned(msg1, len)));
  });
}

int aviary_noise_complete_responder(AviaryNoiseSession s, const uint8_t* msg2, size_t len) {
  return value_call<int>(AVIARY_ERR, [&]() -> int {
    if (!s || !msg2) return AVIARY_ERR_BAD_INPUT;
    as_noise(s)->session.complete_responder(owned(msg2, len)); return AVIARY_OK;
  });
}

AviaryBufferResult aviary_noise_identity_proof(AviaryNoiseSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null noise session");
    return bytes_result(as_noise(s)->session.identity_proof());
  });
}

int aviary_noise_verify_identity_proof(AviaryNoiseSession s, const uint8_t* proof, size_t len) {
  return value_call<int>(AVIARY_ERR, [&]() -> int {
    if (!s || !proof) return AVIARY_ERR_BAD_INPUT;
    as_noise(s)->session.verify_identity_proof(owned(proof, len)); return AVIARY_OK;
  });
}

int aviary_noise_open(AviaryNoiseSession s) {
  return value_call<int>(0, [&]() -> int {
    return s && as_noise(s)->session.open() ? 1 : 0;
  });
}

AviaryBufferResult aviary_noise_peer_identity(AviaryNoiseSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null noise session");
    return bytes_result(as_noise(s)->session.peer_identity());
  });
}

AviaryBufferResult aviary_noise_peer_static(AviaryNoiseSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null noise session");
    return bytes_result(as_noise(s)->session.peer_static());
  });
}

AviaryBufferResult aviary_noise_handshake_hash(AviaryNoiseSession s) {
  return buffer_call([&] {
    if (!s) return error_result("null noise session");
    const auto h = as_noise(s)->session.handshake_hash(); return bytes_result(aviary::Bytes(h.begin(), h.end()));
  });
}

AviaryBufferResult aviary_noise_encrypt(AviaryNoiseSession s, const uint8_t* plaintext, size_t len) {
  return buffer_call([&] {
    if (!s || (!plaintext && len)) return error_result("null noise session or plaintext");
    return bytes_result(as_noise(s)->session.encrypt(len ? owned(plaintext, len) : aviary::Bytes{}));
  });
}

AviaryBufferResult aviary_noise_decrypt(AviaryNoiseSession s, const uint8_t* record, size_t len) {
  return buffer_call([&] {
    if (!s || !record) return error_result("null noise session or record");
    return bytes_result(as_noise(s)->session.decrypt(owned(record, len)));
  });
}

void aviary_noise_free(AviaryNoiseSession s) { delete static_cast<NoiseBox*>(s); }
