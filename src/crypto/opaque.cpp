#include "cipherbird_call.hpp"

namespace aviary::crypto {

KeyPair oprf_derive_keypair(ByteView seed, ByteView info) {
  return engine::key_pair("oprf_derive_keypair", cipherbird_oprf_derive_keypair, seed.data(), seed.size(),
                          info.data(), info.size());
}

OpaqueRegRequest opaque_registration_request(ByteView password) {
  engine::Owned<CryptoOprfBlind, cipherbird_oprf_blind_free> b;
  engine::check(cipherbird_opaque_registration_request(password.data(), password.size(), b.out()),
                "opaque_registration_request");
  return OpaqueRegRequest{engine::take(b->blind), engine::take(b->blinded_element)};
}

Bytes opaque_registration_response(ByteView request, ByteView server_public_key, ByteView credential_id,
                                   ByteView oprf_seed) {
  return engine::bytes("opaque_registration_response", cipherbird_opaque_registration_response, request.data(),
                       request.size(), server_public_key.data(), server_public_key.size(), credential_id.data(),
                       credential_id.size(), oprf_seed.data(), oprf_seed.size());
}

OpaqueRecord opaque_finalize_request(ByteView password, ByteView blind, ByteView response, ByteView server_identity,
                                     ByteView client_identity) {
  engine::Owned<CryptoOpaqueRecord, cipherbird_opaque_record_free> r;
  engine::check(cipherbird_opaque_finalize_request(password.data(), password.size(), blind.data(), blind.size(),
                                                   response.data(), response.size(), server_identity.data(),
                                                   server_identity.size(), client_identity.data(),
                                                   client_identity.size(), r.out()),
                "opaque_finalize_request");
  return OpaqueRecord{engine::take(r->record), engine::take(r->export_key)};
}

OpaqueKe1 opaque_client_init(ByteView password) {
  engine::Owned<CryptoOpaqueKe1, cipherbird_opaque_ke1_free> k;
  engine::check(cipherbird_opaque_client_init(password.data(), password.size(), k.out()), "opaque_client_init");
  return OpaqueKe1{engine::take(k->ke1), engine::take(k->client_state)};
}

OpaqueKe2 opaque_server_respond(ByteView context, ByteView server_private_key, ByteView server_public_key,
                                ByteView record, ByteView credential_id, ByteView oprf_seed, ByteView ke1,
                                ByteView server_identity, ByteView client_identity) {
  engine::Owned<CryptoOpaqueKe2, cipherbird_opaque_ke2_free> k;
  engine::check(cipherbird_opaque_server_respond(
                    context.data(), context.size(), server_private_key.data(), server_private_key.size(),
                    server_public_key.data(), server_public_key.size(), record.data(), record.size(),
                    credential_id.data(), credential_id.size(), oprf_seed.data(), oprf_seed.size(), ke1.data(),
                    ke1.size(), server_identity.data(), server_identity.size(), client_identity.data(),
                    client_identity.size(), k.out()),
                "opaque_server_respond");
  return OpaqueKe2{engine::take(k->ke2), engine::take(k->server_state)};
}

OpaqueLogin opaque_client_finish(ByteView client_state, ByteView ke2, ByteView context, ByteView server_identity,
                                 ByteView client_identity) {
  engine::Owned<CryptoOpaqueKe3, cipherbird_opaque_ke3_free> k;
  engine::check(cipherbird_opaque_client_finish(client_state.data(), client_state.size(), ke2.data(), ke2.size(),
                                                context.data(), context.size(), server_identity.data(),
                                                server_identity.size(), client_identity.data(),
                                                client_identity.size(), k.out()),
                "opaque_client_finish (wrong password?)");
  return OpaqueLogin{engine::take(k->ke3), engine::take(k->session_key), engine::take(k->export_key)};
}

Bytes opaque_server_finish(ByteView server_state, ByteView ke3) {
  return engine::bytes("opaque_server_finish (client auth failed)", cipherbird_opaque_server_finish,
                       server_state.data(), server_state.size(), ke3.data(), ke3.size());
}

}  // namespace aviary::crypto
