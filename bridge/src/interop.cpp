#include <cstring>

#include "abi.hpp"
#include "aviary/interop/abi.hpp"
#include "aviary/interop/bitcoin.hpp"
#include "aviary/interop/evm.hpp"
#include "aviary/interop/solana.hpp"

using namespace aviary::abi;

// -- Interop addresses ---------------------------------------------------------

AviaryBufferResult aviary_eth_address(const uint8_t* secret32) {
  return buffer_call([&] {
    auto a = aviary::interop::evm::address_from_secret(cbv(secret32, 32));
    return string_result(aviary::interop::evm::to_checksum_address(a));
  });
}
AviaryBufferResult aviary_btc_address(const uint8_t* secret32) {
  return buffer_call([&] {
    return string_result(aviary::interop::bitcoin::p2wpkh_address_from_secret(
        cbv(secret32, 32)));
  });
}
AviaryBufferResult aviary_sol_address(const uint8_t* ed_secret64) {
  return buffer_call([&] {
    require(ed_secret64 != nullptr, "null secret");
    aviary::interop::solana::Pubkey pk{};
    std::memcpy(pk.data(), ed_secret64 + 32, 32);  // libsodium sk = seed||pub
    return string_result(aviary::interop::solana::to_address(pk));
  });
}

// -- EVM smart-contract interaction --------------------------------------------

namespace {
aviary::interop::evm::Address evm_address(const uint8_t* p) {
  require(p != nullptr, "null address");
  aviary::interop::evm::Address a{};
  std::memcpy(a.data(), p, a.size());
  return a;
}
}  // namespace

AviaryBufferResult aviary_eth_erc20_transfer(const uint8_t* to20, uint64_t amount) {
  return buffer_call([&] {
    namespace abi = aviary::interop::abi;
    const aviary::interop::evm::Address to = evm_address(to20);
    auto data = abi::encode_call("transfer(address,uint256)",
                                 {abi::encode_address(to),
                                  abi::encode_uint(static_cast<aviary::codec::u128>(amount))});
    return bytes_result(data);
  });
}

AviaryBufferResult aviary_eth_selector(const char* signature) {
  return buffer_call([&] {
    require(signature != nullptr, "null signature");
    return bytes_result(aviary::interop::abi::selector(signature));
  });
}

AviaryBufferResult aviary_eth_sign_legacy(
    uint64_t nonce, uint64_t gas_price, uint64_t gas_limit, const uint8_t* to20,
    int has_to, uint64_t value, const uint8_t* data, size_t data_len,
    uint64_t chain_id, const uint8_t* secret32) {
  return buffer_call([&] {
    aviary::interop::evm::LegacyTx tx;
    tx.nonce = nonce;
    tx.gas_price = static_cast<aviary::codec::u128>(gas_price);
    tx.gas_limit = gas_limit;
    if (has_to) {
      tx.to = evm_address(to20);
    }
    tx.value = static_cast<aviary::codec::u128>(value);
    if (data != nullptr && data_len > 0) tx.data = owned(data, data_len);
    tx.chain_id = chain_id;
    auto st = aviary::interop::evm::sign(tx, cbv(secret32, 32));
    return bytes_result(st.raw);
  });
}
