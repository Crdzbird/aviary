#include <optional>
#include <utility>
#include <vector>

#include "abi.hpp"
#include "aviary/admission.hpp"
#include "aviary/codec.hpp"
#include "aviary/credential_gate.hpp"
#include "aviary/crypto.hpp"
#include "aviary/secret.hpp"

using namespace aviary::abi;

namespace {
namespace cg = aviary::consensus;

cg::CredentialGate* as_gate(AviaryCredentialGate g) {
  return object<cg::CredentialGate>(g);
}

// Credential blob = [sig_len:4][sig]([attr_count:4]([attr_len:4][attr])x).
// Holder-secret (carries member_secret + hidden attributes).
std::vector<std::uint8_t> encode_credential(const cg::Credential& c) {
  aviary::codec::CodecWriter w;
  w.write_bytes(cbv(c.signature.data(), c.signature.size()));
  w.write_list(c.attrs,
               [](aviary::codec::CodecWriter& ww, const aviary::crypto::Bytes& a) {
                 ww.write_bytes(cbv(a.data(), a.size()));
               });
  return w.take();
}
cg::Credential decode_credential(const std::uint8_t* p, std::size_t n) {
  aviary::codec::CodecReader r(cbv(p, n));
  cg::Credential c;
  c.signature = r.read_bytes();
  c.attrs = r.read_list<aviary::crypto::Bytes>(
      [](aviary::codec::CodecReader& rr) { return rr.read_bytes(); });
  r.assert_fully_consumed();
  return c;
}

// -- Option B blob (de)serialisers ------------------------------------------
using CW = aviary::codec::CodecWriter;
using CR = aviary::codec::CodecReader;

// membership-commit = [commitment][nym_seed][secret_prover_blind]
std::vector<std::uint8_t> encode_membership_commit(const cg::MembershipCommitment& m) {
  CW w;
  w.write_bytes(cbv(m.commitment.data(), m.commitment.size()));
  w.write_bytes(cbv(m.nym_seed.data(), m.nym_seed.size()));
  w.write_bytes(cbv(m.secret_prover_blind.data(), m.secret_prover_blind.size()));
  return w.take();
}
cg::MembershipCommitment decode_membership_commit(const std::uint8_t* p, std::size_t n) {
  CR r(cbv(p, n));
  cg::MembershipCommitment m;
  m.commitment = r.read_bytes();
  m.nym_seed = r.read_bytes();
  m.secret_prover_blind = r.read_bytes();
  r.assert_fully_consumed();
  return m;
}

// blind-issuance = [sig][entropy][tier u8][not_after u64][issuer_epoch u32]
std::vector<std::uint8_t> encode_blind_issuance(const cg::BlindIssuance& b) {
  CW w;
  w.write_bytes(cbv(b.signature.data(), b.signature.size()));
  w.write_bytes(cbv(b.entropy.data(), b.entropy.size()));
  w.write_u8(b.tier);
  w.write_u64(b.not_after);
  w.write_u32(b.issuer_epoch);
  return w.take();
}
cg::BlindIssuance decode_blind_issuance(const std::uint8_t* p, std::size_t n) {
  CR r(cbv(p, n));
  cg::BlindIssuance b;
  b.signature = r.read_bytes();
  b.entropy = r.read_bytes();
  b.tier = r.read_u8();
  b.not_after = r.read_u64();
  b.issuer_epoch = r.read_u32();
  r.assert_fully_consumed();
  return b;
}

// pseudonymous credential = [sig][tier u8][not_after u64][issuer_epoch u32][nym_secrets...][spb]
std::vector<std::uint8_t> encode_pseudonymous_credential(const cg::PseudonymousCredential& c) {
  CW w;
  w.write_bytes(cbv(c.signature.data(), c.signature.size()));
  w.write_u8(c.tier);
  w.write_u64(c.not_after);
  w.write_u32(c.issuer_epoch);
  w.write_list(c.nym_secrets, [](CW& ww, const aviary::crypto::Bytes& s) {
    ww.write_bytes(cbv(s.data(), s.size()));
  });
  w.write_bytes(cbv(c.secret_prover_blind.data(), c.secret_prover_blind.size()));
  return w.take();
}
cg::PseudonymousCredential decode_pseudonymous_credential(const std::uint8_t* p, std::size_t n) {
  CR r(cbv(p, n));
  cg::PseudonymousCredential c;
  c.signature = r.read_bytes();
  c.tier = r.read_u8();
  c.not_after = r.read_u64();
  c.issuer_epoch = r.read_u32();
  c.nym_secrets = r.read_list<aviary::crypto::Bytes>([](CR& rr) { return rr.read_bytes(); });
  c.secret_prover_blind = r.read_bytes();
  r.assert_fully_consumed();
  return c;
}
}  // namespace

// -- CredentialGate (anonymous membership admission, Option A) ------------------

AviaryBufferResult aviary_bbs_keygen(const uint8_t* key_material, size_t km_len) {
  return buffer_call([&] {
    aviary::crypto::KeyPair kp = aviary::crypto::bbs_keygen(cbv(key_material, km_len));
    const aviary::WipeGuard wipe_secret(kp.secret_key);
    return account_blob(kp.public_key, kp.secret_key);
  });
}

AviaryBufferResult aviary_credential_policy_encode(uint64_t chain_id,
                                                               const uint8_t* issuer_pk,
                                                               size_t pk_len, const uint8_t* header,
                                                               size_t header_len,
                                                               uint32_t attribute_count,
                                                               uint8_t min_tier) {
  return buffer_call([&] {
    cg::CredentialPolicy p;
    p.chain_id = chain_id;
    p.issuer_public_key = owned(issuer_pk, pk_len);
    p.header = owned(header, header_len);
    p.attribute_count = attribute_count;
    p.min_tier = min_tier;
    return bytes_result(p.encode());
  });
}

AviaryBufferResult aviary_credential_policy_hash(const uint8_t* policy,
                                                             size_t policy_len) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    aviary::crypto::Hash h = p.hash();
    return bytes_result(h.data(), h.size());
  });
}

AviaryBufferResult aviary_credential_issue(const uint8_t* policy, size_t policy_len,
                                                       const uint8_t* issuer_sk, size_t sk_len,
                                                       const uint8_t* member_secret, size_t ms_len,
                                                       uint8_t tier, uint64_t not_after,
                                                       uint32_t issuer_epoch) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    cg::Credential c = cg::issue_credential(p, cbv(issuer_sk, sk_len), cbv(member_secret, ms_len),
                                            tier, not_after, issuer_epoch);
    return bytes_result(encode_credential(c));
  });
}

AviaryBufferResult aviary_credential_present(const uint8_t* policy, size_t policy_len,
                                                         const uint8_t* credential, size_t cred_len,
                                                         uint32_t epoch, const char* scope,
                                                         const uint8_t* challenge,
                                                         size_t challenge_len) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    cg::Credential c = decode_credential(credential, cred_len);
    std::vector<std::uint8_t> pres = cg::CredentialGate::present(
        p, c, epoch, scope ? scope : "", cbv(challenge, challenge_len));
    return bytes_result(pres);
  });
}

AviaryCredentialGate aviary_credential_gate_new(const uint8_t* policy,
                                                            size_t policy_len) {
  return value_call<AviaryCredentialGate>(nullptr, [&]() -> AviaryCredentialGate {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    return new cg::CredentialGate(std::move(p));
  });
}

void aviary_credential_gate_revoke_epoch(AviaryCredentialGate g, uint32_t epoch) {
  void_call([&] {
    if (g) as_gate(g)->revoke_issuer_epoch(epoch);
  });
}

int aviary_credential_gate_admit(AviaryCredentialGate g, uint32_t epoch,
                                       const char* scope, const uint8_t* challenge,
                                       size_t challenge_len, const uint8_t* presentation,
                                       size_t presentation_len, uint64_t now) {
  return value_call<int>(0, [&]() -> int {
    require(g != nullptr, "null argument");
    return as_gate(g)->admit(epoch, scope ? scope : "", cbv(challenge, challenge_len),
                             cbv(presentation, presentation_len), now)
               ? 1
               : 0;
  });
}

void aviary_credential_gate_free(AviaryCredentialGate g) { delete static_cast<cg::CredentialGate*>(g); }

// -- CredentialGate Option B - pseudonymous ------------------------------------

AviaryBufferResult aviary_credential_policy_encode_ex(uint64_t chain_id,
                                                                  const uint8_t* issuer_pk,
                                                                  size_t pk_len,
                                                                  const uint8_t* header,
                                                                  size_t header_len,
                                                                  uint32_t attribute_count,
                                                                  uint8_t min_tier, uint8_t mode) {
  return buffer_call([&] {
    cg::CredentialPolicy p;
    p.chain_id = chain_id;
    p.issuer_public_key = owned(issuer_pk, pk_len);
    p.header = owned(header, header_len);
    p.attribute_count = attribute_count;
    p.min_tier = min_tier;
    p.mode = static_cast<cg::CredentialMode>(mode);
    return bytes_result(p.encode());
  });
}

AviaryBufferResult aviary_membership_commit(const uint8_t* policy, size_t policy_len,
                                                        const uint8_t* member_secret,
                                                        size_t ms_len) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    return bytes_result(encode_membership_commit(cg::membership_commit(p, cbv(member_secret, ms_len))));
  });
}

AviaryBufferResult aviary_blind_issue(const uint8_t* policy, size_t policy_len,
                                                  const uint8_t* issuer_sk, size_t sk_len,
                                                  const uint8_t* commitment, size_t commitment_len,
                                                  uint8_t tier, uint64_t not_after,
                                                  uint32_t issuer_epoch) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    cg::BlindIssuance b = cg::blind_issue(p, cbv(issuer_sk, sk_len), cbv(commitment, commitment_len),
                                          tier, not_after, issuer_epoch);
    return bytes_result(encode_blind_issuance(b));
  });
}

AviaryBufferResult aviary_finalize_membership(const uint8_t* membership_commit,
                                                          size_t mc_len,
                                                          const uint8_t* blind_issuance,
                                                          size_t bi_len) {
  return buffer_call([&] {
    cg::MembershipCommitment m = decode_membership_commit(membership_commit, mc_len);
    cg::BlindIssuance b = decode_blind_issuance(blind_issuance, bi_len);
    return bytes_result(encode_pseudonymous_credential(cg::finalize_membership(m, b)));
  });
}

AviaryBufferResult aviary_credential_present_pseudonymous(
    const uint8_t* policy, size_t policy_len, const uint8_t* credential, size_t cred_len,
    uint32_t epoch, const char* scope, const uint8_t* challenge, size_t challenge_len) {
  return buffer_call([&] {
    cg::CredentialPolicy p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    cg::PseudonymousCredential c = decode_pseudonymous_credential(credential, cred_len);
    std::vector<std::uint8_t> pres = cg::CredentialGate::present_pseudonymous(
        p, c, epoch, scope ? scope : "", cbv(challenge, challenge_len));
    return bytes_result(pres);
  });
}

AviaryBufferResult aviary_credential_gate_admit_pseudonymous(
    AviaryCredentialGate g, uint32_t epoch, const char* scope, const uint8_t* challenge,
    size_t challenge_len, const uint8_t* presentation, size_t presentation_len, uint64_t now) {
  return buffer_call([&] {
    require(g != nullptr, "null gate");
    std::optional<aviary::crypto::Bytes> nym =
        as_gate(g)->admit_pseudonymous(epoch, scope ? scope : "", cbv(challenge, challenge_len),
                                       cbv(presentation, presentation_len), now);
    if (!nym) {
        return bytes_result(nullptr, 0);  // reject -> empty buffer (len 0), no error
    }
    return bytes_result(*nym);
  });
}

void aviary_credential_gate_revoke_nym(AviaryCredentialGate g, const uint8_t* nym,
                                             size_t nym_len) {
  void_call([&] {
    if (g) as_gate(g)->revoke_nym(cbv(nym, nym_len));
  });
}

int aviary_credential_gate_note_admission(AviaryCredentialGate g, uint32_t epoch,
                                                const char* scope, const uint8_t* nym,
                                                size_t nym_len) {
  return value_call<int>(0, [&]() -> int {
    require(g != nullptr, "null argument");
    return as_gate(g)->note_admission(epoch, scope ? scope : "", cbv(nym, nym_len)) ? 1 : 0;
  });
}

uint64_t aviary_credential_gate_forget_admissions(AviaryCredentialGate g, uint32_t epoch) {
  return value_call<uint64_t>(0, [&]() -> uint64_t { return as_gate(g)->forget_admissions_before(epoch); });
}

// -- Admission handshake: anonymous membership before a peer joins the mesh ----

AviaryBufferResult aviary_admission_challenge(uint32_t epoch) {
  return buffer_call([&] {
    const auto c = aviary::p2p::make_admission_challenge(epoch);
    aviary::Bytes out = c.nonce;
    out.insert(out.end(), c.wire.begin(), c.wire.end());
    return bytes_result(out);
  });
}

AviaryBufferResult aviary_admission_answer(const uint8_t* policy, size_t policy_len,
                                           const uint8_t* credential, size_t credential_len,
                                           const uint8_t* challenge, size_t challenge_len) {
  return buffer_call([&] {
    require(policy && credential && challenge, "null policy, credential or challenge");
    const auto p = cg::CredentialPolicy::decode_all(cbv(policy, policy_len));
    const auto cred = decode_credential(credential, credential_len);
    return bytes_result(aviary::p2p::answer_admission_challenge(p, cred, cbv(challenge, challenge_len)));
  });
}

int aviary_admission_granted(AviaryCredentialGate gate, uint32_t epoch, const uint8_t* nonce, size_t nonce_len,
                             const uint8_t* presentation, size_t presentation_len, uint64_t now) {
  return value_call<int>(0, [&]() -> int {
    require(gate && nonce && presentation, "null argument");
    return aviary::p2p::admission_granted(*as_gate(gate), epoch, cbv(nonce, nonce_len),
                                          cbv(presentation, presentation_len), now) ? 1 : 0;
  });
}
