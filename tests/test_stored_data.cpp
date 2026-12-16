#include <algorithm>
#include <string_view>

#include "aviary/crypto.hpp"
#include "aviary/keyring.hpp"
#include "aviary/threshold.hpp"
#include "aviary/version.hpp"
#include "check.hpp"
#include "stored_vectors.hpp"

using namespace aviary;
using crypto::Bytes;

namespace {
crypto::ByteView view(const Bytes& b) { return {b.data(), b.size()}; }

int nibble(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

Bytes hex(std::string_view text) {
  Bytes out;
  out.reserve(text.size() / 2);
  for (std::size_t i = 0; i + 1 < text.size(); i += 2)
    out.push_back(static_cast<std::uint8_t>(nibble(text[i]) * 16 + nibble(text[i + 1])));
  return out;
}

Bytes flipped(Bytes bytes) {
  bytes.back() ^= 1;
  return bytes;
}
}  // namespace

int main() {
  init();
  const Bytes seed(32, 7);
  const crypto::KeyPair key = crypto::ed25519_keygen_from_seed(view(seed));
  const crypto::Hash address = crypto::address_of(view(key.public_key));
  const std::string_view passphrase = "correct horse";

  std::printf("== a key store written by 1.1.1 ==\n");
  {
    const Bytes blob = hex(stored_vectors::kKeyStore);
    custody::KeyStore by_passphrase = custody::KeyStore::load(view(blob));
    CHECK_THROWS(by_passphrase.unlock_with_passphrase("wrong"));
    CHECK(!by_passphrase.unlocked());
    by_passphrase.unlock_with_passphrase(passphrase);
    CHECK(by_passphrase.reveal_secret(address) == key.secret_key);

    custody::KeyStore by_device = custody::KeyStore::load(view(blob));
    const Bytes factor(32, 9);
    by_device.unlock_with_device(view(factor));
    CHECK(by_device.reveal_secret(address) == key.secret_key);
  }

  std::printf("== portable backups written by 1.1.1 ==\n");
  {
    const Bytes backup = hex(stored_vectors::kPassphraseBackup);
    CHECK(custody::PortableAccount::open_passphrase(view(backup), passphrase).secret == key.secret_key);
    CHECK_THROWS(custody::PortableAccount::open_passphrase(view(backup), "wrong"));
    CHECK_THROWS(custody::PortableAccount::open_passphrase(view(flipped(backup)), passphrase));

    custody::KeyStore store = custody::KeyStore::create_with_passphrase("another one");
    CHECK(store.import_account(view(hex(stored_vectors::kAccountExport)), passphrase) == address);

    const Bytes kem_secret = hex(stored_vectors::kRecipientKemSecret);
    const Bytes signer = hex(stored_vectors::kSenderSigPublic);
    const Bytes sealed = hex(stored_vectors::kRecipientBackup);
    const Bytes signed_backup = hex(stored_vectors::kSignedBackup);
    CHECK(custody::PortableAccount::open_to(view(sealed), view(kem_secret)).secret == key.secret_key);
    CHECK_THROWS(custody::PortableAccount::open_to(view(flipped(sealed)), view(kem_secret)));
    CHECK(custody::PortableAccount::open_signed_from(view(signed_backup), view(kem_secret), view(signer)).secret ==
          key.secret_key);
    CHECK_THROWS(
        custody::PortableAccount::open_signed_from(view(signed_backup), view(kem_secret), view(flipped(signer))));
  }

  std::printf("== a threshold share and a hybrid signature made by 1.1.1 ==\n");
  {
    const custody::ShareCard share = custody::ShareCard::unseal(view(hex(stored_vectors::kShare)), passphrase);
    CHECK(share.group_public_key == hex(stored_vectors::kShareGroupKey));

    const Bytes message(5, 1);
    const Bytes signature = hex(stored_vectors::kHybridSignature);
    const Bytes signer = hex(stored_vectors::kSenderSigPublic);
    CHECK(crypto::hybrid_sig_verify(view(message), view(signature), view(signer)));
    CHECK(!crypto::hybrid_sig_verify(view(message), view(flipped(signature)), view(signer)));
  }

  return bctest::summary();
}
