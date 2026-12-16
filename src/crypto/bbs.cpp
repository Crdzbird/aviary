#include <vector>

#include "cipherbird_call.hpp"

namespace aviary::crypto {

namespace {
/// Splits concatenated 32-byte scalars.
std::vector<Bytes> split_scalars(const Bytes& flat) {
  std::vector<Bytes> out;
  for (std::size_t off = 0; off + 32 <= flat.size(); off += 32)
    out.emplace_back(flat.begin() + static_cast<std::ptrdiff_t>(off),
                     flat.begin() + static_cast<std::ptrdiff_t>(off + 32));
  return out;
}
}  // namespace

KeyPair bbs_keygen(ByteView key_material, ByteView key_info) {
  return engine::key_pair("bbs_keygen", cipherbird_bbs_keygen, key_material.data(), key_material.size(),
                          key_info.data(), key_info.size());
}

Bytes bbs_sk_to_pk(ByteView sk) {
  return engine::bytes("bbs_sk_to_pk", cipherbird_bbs_sk_to_pk, sk.data(), sk.size());
}

Bytes bbs_sign(ByteView sk, ByteView pk, ByteView header, const std::vector<Bytes>& msgs) {
  const engine::Views m(msgs);
  return engine::bytes("bbs_sign", cipherbird_bbs_sign, sk.data(), sk.size(), pk.data(), pk.size(), header.data(),
                       header.size(), m.data.data(), m.sizes.data(), m.count());
}

bool bbs_verify(ByteView pk, ByteView signature, ByteView header, const std::vector<Bytes>& msgs) {
  const engine::Views m(msgs);
  return engine::verified(cipherbird_bbs_verify(pk.data(), pk.size(), signature.data(), signature.size(),
                                                header.data(), header.size(), m.data.data(), m.sizes.data(),
                                                m.count()),
                          "bbs_verify");
}

Bytes bbs_proof_gen(ByteView pk, ByteView signature, ByteView header, ByteView ph, const std::vector<Bytes>& msgs,
                    const std::vector<std::uint64_t>& disclosed_indexes) {
  const engine::Views m(msgs);
  return engine::bytes("bbs_proof_gen", cipherbird_bbs_proof_gen, pk.data(), pk.size(), signature.data(),
                       signature.size(), header.data(), header.size(), ph.data(), ph.size(), m.data.data(),
                       m.sizes.data(), m.count(), disclosed_indexes.data(), disclosed_indexes.size());
}

bool bbs_proof_verify(ByteView pk, ByteView proof, ByteView header, ByteView ph,
                      const std::vector<Bytes>& disclosed_msgs, const std::vector<std::uint64_t>& disclosed_indexes) {
  const engine::Views m(disclosed_msgs);
  return engine::verified(cipherbird_bbs_proof_verify(pk.data(), pk.size(), proof.data(), proof.size(),
                                                      header.data(), header.size(), ph.data(), ph.size(),
                                                      m.data.data(), m.sizes.data(), m.count(),
                                                      disclosed_indexes.data(), disclosed_indexes.size()),
                          "bbs_proof_verify");
}

// -- Per-verifier pseudonyms and blind issuance -------------------------------

BbsCommitment bbs_commit_with_nym(const std::vector<Bytes>& committed_msgs, const std::vector<Bytes>& prover_nyms) {
  const engine::Views c(committed_msgs);
  const engine::Views n(prover_nyms);
  engine::Buffer blind;
  engine::Buffer commitment;
  engine::check(cipherbird_bbs_commit_with_nym(c.data.data(), c.sizes.data(), c.count(), n.data.data(),
                                               n.sizes.data(), n.count(), blind.out(), commitment.out()),
                "bbs_commit_with_nym");
  return BbsCommitment{engine::take(*commitment), engine::take(*blind)};
}

Bytes bbs_blind_sign_with_nym(ByteView sk, ByteView pk, ByteView commitment, ByteView header,
                              const std::vector<Bytes>& msgs, ByteView signer_nym_entropy,
                              std::uint64_t length_nym_vector) {
  const engine::Views m(msgs);
  return engine::bytes("bbs_blind_sign_with_nym", cipherbird_bbs_blind_sign_with_nym, sk.data(), sk.size(), pk.data(),
                       pk.size(), commitment.data(), commitment.size(), header.data(), header.size(), m.data.data(),
                       m.sizes.data(), m.count(), signer_nym_entropy.data(), signer_nym_entropy.size(),
                       length_nym_vector);
}

std::vector<Bytes> bbs_finalize_nym_secrets(const std::vector<Bytes>& prover_nyms, ByteView signer_nym_entropy) {
  const engine::Views n(prover_nyms);
  return split_scalars(engine::bytes("bbs_finalize_nym_secrets", cipherbird_bbs_finalize_nym_secrets, n.data.data(),
                                     n.sizes.data(), n.count(), signer_nym_entropy.data(),
                                     signer_nym_entropy.size()));
}

Bytes bbs_calculate_pseudonym(ByteView context_id, const std::vector<Bytes>& nym_secrets) {
  const engine::Views n(nym_secrets);
  return engine::bytes("bbs_calculate_pseudonym", cipherbird_bbs_calculate_pseudonym, context_id.data(),
                       context_id.size(), n.data.data(), n.sizes.data(), n.count());
}

BbsPseudonymProof bbs_proof_gen_with_pseudonym(
    ByteView pk, ByteView signature, ByteView header, ByteView ph, ByteView context_id,
    const std::vector<Bytes>& signer_msgs, const std::vector<Bytes>& committed_msgs, ByteView secret_prover_blind,
    const std::vector<Bytes>& nym_secrets, const std::vector<std::uint64_t>& disclosed_signer_indexes,
    const std::vector<std::uint64_t>& disclosed_committed_indexes) {
  const engine::Views s(signer_msgs);
  const engine::Views c(committed_msgs);
  const engine::Views n(nym_secrets);
  engine::Buffer pseudonym;
  engine::Buffer proof;
  engine::check(cipherbird_bbs_proof_gen_with_pseudonym(
                    pk.data(), pk.size(), signature.data(), signature.size(), header.data(), header.size(), ph.data(),
                    ph.size(), context_id.data(), context_id.size(), s.data.data(), s.sizes.data(), s.count(),
                    c.data.data(), c.sizes.data(), c.count(), secret_prover_blind.data(), secret_prover_blind.size(),
                    n.data.data(), n.sizes.data(), n.count(), disclosed_signer_indexes.data(),
                    disclosed_signer_indexes.size(), disclosed_committed_indexes.data(),
                    disclosed_committed_indexes.size(), pseudonym.out(), proof.out()),
                "bbs_proof_gen_with_pseudonym");
  return BbsPseudonymProof{engine::take(*proof), engine::take(*pseudonym)};
}

bool bbs_proof_verify_with_pseudonym(ByteView pk, ByteView proof, ByteView header, ByteView ph, ByteView context_id,
                                     ByteView pseudonym, std::uint64_t L, std::uint64_t length_nym_vector,
                                     const std::vector<Bytes>& disclosed_msgs,
                                     const std::vector<std::uint64_t>& disclosed_indexes) {
  const engine::Views d(disclosed_msgs);
  return engine::verified(
      cipherbird_bbs_proof_verify_with_pseudonym(
          pk.data(), pk.size(), proof.data(), proof.size(), header.data(), header.size(), ph.data(), ph.size(),
          context_id.data(), context_id.size(), pseudonym.data(), pseudonym.size(), L, length_nym_vector,
          d.data.data(), d.sizes.data(), d.count(), disclosed_indexes.data(), disclosed_indexes.size()),
      "bbs_proof_verify_with_pseudonym");
}

BbsCommitment bbs_blind_commit(const std::vector<Bytes>& committed_msgs) {
  const engine::Views c(committed_msgs);
  engine::Buffer blind;
  engine::Buffer commitment;
  engine::check(cipherbird_bbs_blind_commit(c.data.data(), c.sizes.data(), c.count(), blind.out(), commitment.out()),
                "bbs_blind_commit");
  return BbsCommitment{engine::take(*commitment), engine::take(*blind)};
}

Bytes bbs_blind_sign(ByteView sk, ByteView pk, ByteView commitment, ByteView header, const std::vector<Bytes>& msgs) {
  const engine::Views m(msgs);
  return engine::bytes("bbs_blind_sign", cipherbird_bbs_blind_sign, sk.data(), sk.size(), pk.data(), pk.size(),
                       commitment.data(), commitment.size(), header.data(), header.size(), m.data.data(),
                       m.sizes.data(), m.count());
}

bool bbs_verify_blind_sign(ByteView pk, ByteView signature, ByteView header, const std::vector<Bytes>& msgs,
                           const std::vector<Bytes>& committed_msgs, ByteView secret_prover_blind) {
  const engine::Views m(msgs);
  const engine::Views c(committed_msgs);
  return engine::verified(cipherbird_bbs_verify_blind_sign(pk.data(), pk.size(), signature.data(), signature.size(),
                                                           header.data(), header.size(), m.data.data(),
                                                           m.sizes.data(), m.count(), c.data.data(), c.sizes.data(),
                                                           c.count(), secret_prover_blind.data(),
                                                           secret_prover_blind.size()),
                          "bbs_verify_blind_sign");
}

Bytes bbs_hash_to_scalar(ByteView msg, ByteView dst) {
  return engine::bytes("bbs_hash_to_scalar", cipherbird_bbs_hash_to_scalar, msg.data(), msg.size(), dst.data(),
                       dst.size());
}

Bytes bbs_random_scalar() { return engine::bytes("bbs_random_scalar", cipherbird_bbs_random_scalar); }

}  // namespace aviary::crypto
