#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>

#include "aviary/consensus.hpp"

namespace aviary::consensus {

/// Verifies commit certificates and remembers the ones that passed, because a
/// chain shows each of them twice: next to the block it finalizes and again as
/// the last commit inside the following block. Validity depends only on the
/// chain, the validator set and the certificate, all part of what is
/// remembered, so a hit never changes a result.
class CommitVerifier {
 public:
  using Signatures = std::map<std::uint32_t, Bytes>;

  explicit CommitVerifier(std::uint64_t chain_id) : chain_id_(chain_id) {}

  /// The result of verify_commit(chain_id, validators, certificate).
  CommitError verify(const ValidatorSet& validators, const CommitCertificate& certificate);

  /// Records that [certificate] is valid under [validators]. Only for one whose
  /// votes the caller verified itself.
  void trust(const ValidatorSet& validators, const CommitCertificate& certificate);

  /// Records [votes], each already verified, for the block [certificate] is
  /// about. Another certificate for that block and round built from any of them
  /// is then recognized without a signature check: a BLS signature has one
  /// valid encoding, so equal aggregates are equally valid.
  void trust_votes(const ValidatorSet& validators, const CommitCertificate& certificate, Signatures votes);

 private:
  struct KnownVotes {
    Hash validators{};
    std::uint64_t height = 0;
    std::uint32_t round = 0;
    Hash block_id{};
    Signatures signatures;
  };

  Hash key(const ValidatorSet& validators, const CommitCertificate& certificate) const;
  bool remembered(const Hash& key) const;
  void remember(const Hash& key);
  bool built_from_known_votes(const ValidatorSet& validators, const CommitCertificate& certificate) const;

  std::uint64_t chain_id_;
  std::array<std::optional<Hash>, 4> recent_{};
  std::size_t next_ = 0;
  std::optional<KnownVotes> votes_;
};

}  // namespace aviary::consensus
