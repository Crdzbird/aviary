#include <stdexcept>
#include <vector>

#include "abi.hpp"
#include "aviary/assurance.hpp"
#include "aviary/codec.hpp"
#include "aviary/sealed_mempool.hpp"
#include "aviary/types.hpp"

using namespace aviary::abi;

// -- AssuranceProfile ----------------------------------------------------------

AviaryBufferResult aviary_assurance_describe(uint16_t level) {
  return buffer_call([&] {
    aviary::AssuranceProfile p = [level]() {
      switch (level) {
        case 1: return aviary::AssuranceProfile::standard();
        case 2: return aviary::AssuranceProfile::hardened();
        case 3: return aviary::AssuranceProfile::fortress();
        default: throw std::runtime_error("assurance: unknown profile level");
      }
    }();
    std::vector<std::uint8_t> out;
    out.push_back(p.transport() == aviary::AssuranceProfile::Transport::kRatcheted ? 1 : 0);
    out.push_back(p.consensus() == aviary::AssuranceProfile::Consensus::kVrf ? 1 : 0);
    out.push_back(p.threshold_custody() ? 1 : 0);
    out.push_back(p.sealed_mempool() ? 1 : 0);
    const auto algos = p.required_sig_algos();
    out.push_back(static_cast<std::uint8_t>(algos.size()));
    out.insert(out.end(), algos.begin(), algos.end());
    return bytes_result(out);
  });
}

// -- Transaction encoding ------------------------------------------------------

AviaryBufferResult aviary_tx_encode(uint8_t version, uint64_t chain_id, uint8_t sig_algo,
                                                uint64_t fee, const uint8_t* body, size_t body_len,
                                                const uint8_t* author, size_t author_len,
                                                const uint8_t* signature, size_t sig_len) {
  return buffer_call([&] {
    aviary::Transaction tx;
    tx.version = version;
    tx.chain_id = chain_id;
    tx.sig_algo = sig_algo;
    tx.fee = static_cast<aviary::codec::u128>(fee);
    tx.body = owned(body, body_len);
    tx.author = owned(author, author_len);
    tx.signature = owned(signature, sig_len);
    return bytes_result(tx.encode());
  });
}

// -- SealedMempool -------------------------------------------------------------

namespace {
aviary::p2p::SealedMempool* as_pool(AviarySealedMempool m) {
  return object<aviary::p2p::SealedMempool>(m);
}
}  // namespace

AviaryBufferResult aviary_sealed_tx_seal(const uint8_t* tx_encoded, size_t tx_len,
                                                     const uint8_t* proposer_kem_public,
                                                     size_t pk_len) {
  return buffer_call([&] {
    aviary::Transaction tx = aviary::Transaction::decode_all(cbv(tx_encoded, tx_len));
    aviary::p2p::SealedTx sealed =
        aviary::p2p::SealedTx::seal(tx, cbv(proposer_kem_public, pk_len));
    return bytes_result(sealed.encode());
  });
}

AviarySealedMempool aviary_sealed_mempool_new(size_t capacity) {
  return value_call<AviarySealedMempool>(nullptr, [&]() -> AviarySealedMempool {
    return new aviary::p2p::SealedMempool(capacity);
  });
}

int aviary_sealed_mempool_add(AviarySealedMempool m, const uint8_t* sealed_tx,
                                    size_t len) {
  return value_call<int>(0, [&]() -> int {
    return as_pool(m)->add(aviary::p2p::SealedTx::decode(cbv(sealed_tx, len))) ? 1 : 0;
  });
}

size_t aviary_sealed_mempool_size(AviarySealedMempool m) {
  return value_call<size_t>(0, [&]() -> size_t {
    return as_pool(m)->size();
  });
}

AviaryBufferResult aviary_sealed_mempool_reveal(AviarySealedMempool m,
                                                            const uint8_t* proposer_kem_secret,
                                                            size_t sk_len, size_t max) {
  return buffer_call([&] {
    std::vector<aviary::Transaction> txs =
        as_pool(m)->reveal(cbv(proposer_kem_secret, sk_len), max);
    aviary::codec::CodecWriter w;
    w.write_list(txs, [](aviary::codec::CodecWriter& ww, const aviary::Transaction& tx) { ww.write_bytes(tx.encode()); });
    return bytes_result(w.take());
  });
}

void aviary_sealed_mempool_free(AviarySealedMempool m) { delete static_cast<aviary::p2p::SealedMempool*>(m); }
