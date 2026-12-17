#include <stdexcept>
#include <vector>

#include "abi.hpp"
#include "aviary/foreign_engine.hpp"
#include "aviary/types.hpp"

using namespace aviary::abi;

// -- Foreign components (C callbacks -> registry) -------------------------------

int aviary_registry_add_engine(const char* id, AviaryJustifyFn justify,
                                     AviaryVerifyFn verify, void* ctx, int grind_proof) {
  return value_call<int>(0, [&]() -> int {
    require(id && *id && justify && verify, "null engine id or callback");
    aviary::node::register_foreign_engine(
        id,
        [justify, ctx](const aviary::Block& b) -> aviary::crypto::Bytes {
          const aviary::crypto::Bytes enc = b.encode();
          std::vector<std::uint8_t> out(AVIARY_MAX_JUSTIFICATION);
          size_t n = 0;
          if (justify(ctx, enc.data(), enc.size(), out.data(), out.size(), &n) != 1 || n > out.size())
            throw std::runtime_error("foreign justify refused");
          out.resize(n);
          return out;
        },
        [verify, ctx](const aviary::Block& b, aviary::crypto::ByteView j) -> bool {
          const aviary::crypto::Bytes enc = b.encode();
          return verify(ctx, enc.data(), enc.size(), j.data(), j.size()) == 1;
        },
        grind_proof != 0);
    return 1;
  });
}

int aviary_registry_add_proposer(const char* id, AviaryProposerFn fn, void* ctx) {
  return value_call<int>(0, [&]() -> int {
    require(id && *id && fn, "null proposer id or callback");
    aviary::node::register_foreign_proposer(
        id, [fn, ctx](std::uint64_t height, std::uint32_t n) { return fn(ctx, height, n); });
    return 1;
  });
}
