#include <utility>
#include <vector>

#include "abi.hpp"
#include "aviary/secret.hpp"
#include "aviary/threshold.hpp"

using namespace aviary::abi;

// -- Threshold accounts (FROST t-of-n) -----------------------------------------

namespace {
namespace th = aviary::custody;

void put_u16(std::vector<std::uint8_t>& v, std::uint16_t x) {
  v.push_back(static_cast<std::uint8_t>(x >> 8));
  v.push_back(static_cast<std::uint8_t>(x & 0xFF));
}
void put_u32(std::vector<std::uint8_t>& v, std::uint32_t x) {
  v.push_back(static_cast<std::uint8_t>((x >> 24) & 0xFF));
  v.push_back(static_cast<std::uint8_t>((x >> 16) & 0xFF));
  v.push_back(static_cast<std::uint8_t>((x >> 8) & 0xFF));
  v.push_back(static_cast<std::uint8_t>(x & 0xFF));
}
std::uint16_t rd_u16(const std::uint8_t* p) {
  return static_cast<std::uint16_t>((p[0] << 8) | p[1]);
}

th::SigningCeremony* as_ceremony(AviaryCeremony c) {
  return object<th::SigningCeremony>(c);
}
}  // namespace

AviaryBufferResult aviary_threshold_create(uint16_t n, uint16_t t) {
  return buffer_call([&] {
    std::vector<th::ShareCard> cards = th::ThresholdAccount::create(n, t);
    std::vector<std::uint8_t> out;
    put_u16(out, static_cast<std::uint16_t>(cards.size()));
    for (auto& card : cards) {
      aviary::crypto::Bytes enc = card.encode();
      const aviary::WipeGuard wipe_card(card.secret_share);
      const aviary::WipeGuard wipe_encoded(enc);
      put_u32(out, static_cast<std::uint32_t>(enc.size()));
      out.insert(out.end(), enc.begin(), enc.end());
    }
    return bytes_result(out);
  });
}

AviaryBufferResult aviary_threshold_share_info(const uint8_t* card, size_t card_len) {
  return buffer_call([&] {
    th::ShareCard c = th::ShareCard::decode(cbv(card, card_len));
    const aviary::WipeGuard wipe_share(c.secret_share);
    std::vector<std::uint8_t> out;
    put_u16(out, c.index);
    out.insert(out.end(), c.group_public_key.begin(), c.group_public_key.end());
    out.insert(out.end(), c.public_share.begin(), c.public_share.end());
    return bytes_result(out);
  });
}

AviaryBufferResult aviary_threshold_share_seal(const uint8_t* card, size_t card_len,
                                                           const char* passphrase, uint64_t ops,
                                                           size_t mem) {
  return buffer_call([&] {
    th::ShareCard c = th::ShareCard::decode(cbv(card, card_len));
    const aviary::WipeGuard wipe_share(c.secret_share);
    return bytes_result(c.seal(passphrase ? passphrase : "", ops, mem));
  });
}

AviaryBufferResult aviary_threshold_share_unseal(const uint8_t* envelope, size_t env_len,
                                                             const char* passphrase) {
  return buffer_call([&] {
    th::ShareCard c = th::ShareCard::unseal(cbv(envelope, env_len), passphrase ? passphrase : "");
    const aviary::WipeGuard wipe_share(c.secret_share);
    return secret_result(c.encode());
  });
}

AviaryBufferResult aviary_threshold_commit(const uint8_t* card, size_t card_len) {
  return buffer_call([&] {
    th::ShareCard c = th::ShareCard::decode(cbv(card, card_len));
    const aviary::WipeGuard wipe_share(c.secret_share);
    auto [nonces, commitment] = th::SigningCeremony::commit(c);
    const aviary::WipeGuard wipe_hiding(nonces.hiding);
    const aviary::WipeGuard wipe_binding(nonces.binding);
    std::vector<std::uint8_t> out;
    out.insert(out.end(), nonces.hiding.begin(), nonces.hiding.end());   // [0..32)
    out.insert(out.end(), nonces.binding.begin(), nonces.binding.end()); // [32..64)
    put_u16(out, commitment.id);                                         // commitment: [64..66)
    out.insert(out.end(), commitment.hiding.begin(), commitment.hiding.end());
    out.insert(out.end(), commitment.binding.begin(), commitment.binding.end());
    return secret_result(std::move(out));
  });
}

AviaryCeremony aviary_threshold_ceremony_new(const uint8_t* group_pk32,
                                                         const uint8_t* message, size_t msg_len,
                                                         const uint8_t* commitments,
                                                         size_t commits_len) {
  return value_call<AviaryCeremony>(nullptr, [&]() -> AviaryCeremony {
    require(commitments != nullptr || commits_len == 0, "null commitments");
    if (commits_len % 66 != 0) return nullptr;  // each commitment is id(2)+32+32
    std::vector<th::SigningCeremony::Commitment> roster;
    for (size_t off = 0; off + 66 <= commits_len; off += 66) {
      th::SigningCeremony::Commitment cm;
      cm.id = rd_u16(commitments + off);
      cm.hiding = owned(commitments + off + 2, 32);
      cm.binding = owned(commitments + off + 34, 32);
      roster.push_back(std::move(cm));
    }
    return new th::SigningCeremony(owned(group_pk32, 32),
                                   owned(message, msg_len),
                                   std::move(roster));
  });
}

void aviary_threshold_ceremony_free(AviaryCeremony c) { delete static_cast<th::SigningCeremony*>(c); }

AviaryBufferResult aviary_threshold_sign(AviaryCeremony c, const uint8_t* card,
                                                     size_t card_len, const uint8_t* nonces64) {
  return buffer_call([&] {
    th::ShareCard share = th::ShareCard::decode(cbv(card, card_len));
    const aviary::WipeGuard wipe_share(share.secret_share);
    require(nonces64 != nullptr, "null nonces");
    th::SigningCeremony::Nonces nonces{owned(nonces64, 32),
                                       owned(nonces64 + 32, 32)};
    const aviary::WipeGuard wipe_hiding(nonces.hiding);
    const aviary::WipeGuard wipe_binding(nonces.binding);
    return bytes_result(as_ceremony(c)->sign(share, nonces));
  });
}

int aviary_threshold_verify_share(AviaryCeremony c, uint16_t id, const uint8_t* public32,
                                        const uint8_t* sig_share32) {
  return value_call<int>(0, [&]() -> int {
    return as_ceremony(c)->verify_share(id, owned(public32, 32),
                                        owned(sig_share32, 32))
               ? 1
               : 0;
  });
}

AviaryBufferResult aviary_threshold_aggregate(AviaryCeremony c,
                                                          const uint16_t* ids,
                                                          const uint8_t* sig_shares, size_t count) {
  return buffer_call([&] {
    require((ids != nullptr && sig_shares != nullptr) || count == 0, "null signature shares");
    th::SigningCeremony* cer = as_ceremony(c);
    // Reorder the caller's (id -> share) pairs into the ceremony's roster order,
    // which is what SigningCeremony::aggregate expects.
    std::vector<aviary::crypto::Bytes> ordered;
    for (const auto& cm : cer->roster()) {
      bool found = false;
      for (size_t i = 0; i < count; ++i) {
        if (ids[i] == cm.id) {
          ordered.emplace_back(sig_shares + i * 32, sig_shares + i * 32 + 32);
          found = true;
          break;
        }
      }
      if (!found) return error_result("threshold: missing signature share for a roster participant");
    }
    return bytes_result(cer->aggregate(ordered));
  });
}
