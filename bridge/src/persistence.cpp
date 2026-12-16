#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "chain_box.hpp"
#include "aviary/bft_engine.hpp"
#include "aviary/block_store.hpp"
#include "aviary/chain_snapshot.hpp"
#include "aviary/crypto.hpp"
#include "aviary/genesis.hpp"

using namespace aviary::abi;

// -- Persistence ---------------------------------------------------------------

AviaryBufferResult aviary_chain_tip(AviaryChain c) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    return bytes_result(as_chain(c)->engine->tip().encode());
  });
}

AviaryBufferResult aviary_chain_snapshot(AviaryChain c) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    ChainBox* box = as_box(c);
    return bytes_result(aviary::node::snapshot_chain(box->genesis_hash, box->chain, box->archive ? &*box->archive : nullptr));
  });
}

AviaryChain aviary_chain_restore(const uint8_t* genesis, size_t genesis_len, uint32_t me,
                                 const uint8_t* bls_pub, size_t pub_len, const uint8_t* bls_sec, size_t sec_len,
                                 const uint8_t* snapshot, size_t snapshot_len) {
  return value_call<AviaryChain>(nullptr, [&]() -> AviaryChain {
    if (!genesis || !snapshot) return nullptr;
    aviary::GenesisSpec g = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len));
    aviary::crypto::KeyPair key{owned(bls_pub, pub_len),
                                owned(bls_sec, sec_len)};
    aviary::node::RestoredChain restored = aviary::node::restore_chain(g, me, key, cbv(snapshot, snapshot_len));
    auto box = std::make_unique<ChainBox>(std::move(restored.chain), me, std::move(key), g.hash());
    box->archive = std::move(restored.archive);
    return box.release();
  });
}

AviaryBufferResult aviary_chain_snapshot_error(const uint8_t* genesis, size_t genesis_len,
                                               const uint8_t* snapshot, size_t snapshot_len) {
  std::string reason;
  try {
    if (!genesis || !snapshot) throw std::invalid_argument("null genesis or snapshot");
    aviary::GenesisSpec g = aviary::GenesisSpec::decode_all(cbv(genesis, genesis_len));
    (void)aviary::node::restore_chain(g, 0, aviary::crypto::KeyPair{}, cbv(snapshot, snapshot_len));
  } catch (const std::exception& e) {
    reason = e.what();
    if (reason.empty()) reason = "rejected";
  } catch (...) {
    reason = "rejected";
  }
  return bytes_result(reinterpret_cast<const std::uint8_t*>(reason.data()), reason.size());
}

int aviary_chain_archive_enable(AviaryChain c) {
  return value_call<int>(0, [&]() -> int {
    if (!c) return 0;
    if (!dynamic_cast<aviary::consensus::BftEngine*>(as_chain(c)->engine.get())) return 0;
    if (!as_box(c)->archive) as_box(c)->archive.emplace();
    return 1;
  });
}

int aviary_chain_archive_range(AviaryChain c, uint64_t* first, uint64_t* last) {
  return value_call<int>(0, [&]() -> int {
    if (!c || !first || !last) return 0;
    const std::optional<aviary::BlockStore>& archive = as_box(c)->archive;
    if (!archive || archive->empty()) return 0;
    *first = archive->first_height();
    *last = archive->tip_height();
    return 1;
  });
}

AviaryBufferResult aviary_chain_archived_block(AviaryChain c, uint64_t height) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    const std::optional<aviary::BlockStore>& archive = as_box(c)->archive;
    if (!archive) return error_result("chain: the archive is not enabled");
    return bytes_result(archive->by_height(height).block.encode());
  });
}

AviaryBufferResult aviary_chain_archived_certificate(AviaryChain c, uint64_t height) {
  return buffer_call([&] {
    if (!c) return error_result("null chain");
    const std::optional<aviary::BlockStore>& archive = as_box(c)->archive;
    if (!archive) return error_result("chain: the archive is not enabled");
    return bytes_result(archive->by_height(height).commit.encode());
  });
}

uint64_t aviary_chain_archive_prune(AviaryChain c, uint64_t height) {
  return value_call<uint64_t>(0, [&]() -> uint64_t {
    if (!c || !as_box(c)->archive) return 0;
    return static_cast<uint64_t>(as_box(c)->archive->prune_below(height));
  });
}
