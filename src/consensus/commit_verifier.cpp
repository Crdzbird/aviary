#include "aviary/commit_verifier.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include "aviary/crypto.hpp"

namespace aviary::consensus {

namespace {
codec::ByteView view(const Hash& h) { return codec::ByteView(h.data(), h.size()); }
codec::ByteView view(const Bytes& b) { return codec::ByteView(b.data(), b.size()); }
}  // namespace

CommitError CommitVerifier::verify(const ValidatorSet& validators, const CommitCertificate& certificate) {
  const Hash id = key(validators, certificate);
  if (remembered(id)) return CommitError::success();
  if (!built_from_known_votes(validators, certificate)) {
    if (CommitError e = verify_commit(chain_id_, validators, certificate); !e.ok) return e;
  }
  remember(id);
  return CommitError::success();
}

void CommitVerifier::trust(const ValidatorSet& validators, const CommitCertificate& certificate) {
  remember(key(validators, certificate));
}

void CommitVerifier::trust_votes(const ValidatorSet& validators, const CommitCertificate& certificate,
                                 Signatures votes) {
  votes_ = KnownVotes{validators.hash(), certificate.height, certificate.round, certificate.block_id, std::move(votes)};
}

Hash CommitVerifier::key(const ValidatorSet& validators, const CommitCertificate& certificate) const {
  const Hash set = validators.hash();
  codec::CodecWriter w;
  w.write_fixed_bytes(view(set), set.size());
  w.write_bytes(view(certificate.encode()));
  const Bytes bytes = w.take();
  return crypto::blake3_256(bytes.data(), bytes.size());
}

bool CommitVerifier::remembered(const Hash& key) const {
  return std::find(recent_.begin(), recent_.end(), std::optional<Hash>(key)) != recent_.end();
}

void CommitVerifier::remember(const Hash& key) {
  if (remembered(key)) return;
  recent_[next_] = key;
  next_ = (next_ + 1) % recent_.size();
}

bool CommitVerifier::built_from_known_votes(const ValidatorSet& validators,
                                            const CommitCertificate& certificate) const {
  if (!votes_ || votes_->height != certificate.height || votes_->round != certificate.round ||
      votes_->block_id != certificate.block_id || votes_->validators != validators.hash())
    return false;
  if (!check_signers(validators, certificate).ok) return false;
  std::vector<Bytes> signatures;
  signatures.reserve(certificate.signers.size());
  for (std::uint32_t signer : certificate.signers) {
    const auto it = votes_->signatures.find(signer);
    if (it == votes_->signatures.end()) return false;
    signatures.push_back(it->second);
  }
  return crypto::bls_aggregate(signatures) == certificate.agg_signature;
}

}  // namespace aviary::consensus
