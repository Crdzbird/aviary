// Real BFT consensus over real TCP sockets - first plaintext, then over the
// mutually-authenticated, PQ-hybrid SecureSession (encrypted + identity-pinned).
// Validators run one-per-thread with their own ledgers on loopback ports, dial a
// fully-connected mesh, and run the poll-reactor transport until they commit.
// Bytes cross the kernel; nothing is an in-memory relay.
#include <cstdio>
#include <memory>
#include <optional>
#include <thread>
#include <vector>

#include "aviary/account_state.hpp"
#include "aviary/assurance.hpp"
#include "aviary/ledger.hpp"
#include "aviary/networked_node.hpp"
#include "aviary/bft_engine.hpp"
#include "aviary/genesis.hpp"
#include "aviary/subchain.hpp"
#include "aviary/tcp_transport.hpp"
#include "aviary/version.hpp"
#include "check.hpp"

using namespace aviary;
using namespace aviary::consensus;
using p2p::NetworkedNode;
using p2p::PeerAddr;
using p2p::SecureConfig;
using p2p::SecureSession;

namespace {
codec::ByteView view(const Bytes& b) { return codec::ByteView(b.data(), b.size()); }
crypto::KeyPair bls(std::uint8_t s) { Bytes ikm(32, s); return crypto::bls_keygen_from_ikm(view(ikm)); }
crypto::KeyPair ed(std::uint8_t s) { Bytes seed(32, s); return crypto::ed25519_keygen_from_seed(view(seed)); }
constexpr std::uint64_t kChain = 42;

ValidatorSet make_vset(std::uint32_t n) {
  std::vector<Validator> vs;
  for (std::uint32_t i = 0; i < n; ++i) vs.push_back(Validator{bls(static_cast<std::uint8_t>(0x60 + i)).public_key, 1});
  return ValidatorSet(std::move(vs));
}

// Build n whole validators (each its own ledger from the same genesis). With
// full_mesh, every node gossip-peers with every other; otherwise the caller
// wires the topology itself.
std::vector<std::unique_ptr<NetworkedNode>> build_nodes(std::uint32_t n, const Hash& alice_addr,
                                                        const ValidatorSet& vset, bool full_mesh = true) {
  std::vector<std::unique_ptr<NetworkedNode>> nodes;
  for (std::uint32_t i = 0; i < n; ++i) {
    auto g = std::make_unique<AccountStateMachine>();
    g->credit_genesis(alice_addr, 1000);
    auto ledger = std::make_unique<Ledger>(ChainSpec{kChain, StateModel::kAccount}, std::move(g));
    nodes.push_back(std::make_unique<NetworkedNode>(kChain, vset, i, bls(static_cast<std::uint8_t>(0x60 + i)),
                                                    std::move(ledger), /*timestamp=*/1));
    if (full_mesh)
      for (std::uint32_t j = 0; j < n; ++j)
        if (j != i) nodes[i]->add_peer(j);
  }
  return nodes;
}

// Run a fully-connected mesh, one reactor thread per node. secure[i] (if present)
// encrypts + authenticates node i's links. Returns per-node committed flags.
// Ports stay below 32768: Linux hands out the ones above to outgoing connections,
// and one of those still closing makes the listener fail.
std::vector<char> run_mesh(std::vector<std::unique_ptr<NetworkedNode>>& nodes, std::uint16_t base_port,
                           const std::vector<SecureConfig>* secure) {
  const std::uint32_t n = static_cast<std::uint32_t>(nodes.size());
  std::vector<char> committed(n, 0);
  std::vector<std::thread> threads;
  for (std::uint32_t i = 0; i < n; ++i) {
    std::vector<PeerAddr> peers;
    for (std::uint32_t j = 0; j < n; ++j)
      if (j != i) peers.push_back(PeerAddr{j, "127.0.0.1", static_cast<std::uint16_t>(base_port + j)});
    const SecureConfig* sc = secure ? &(*secure)[i] : nullptr;
    threads.emplace_back([&, i, peers, sc] {
      committed[i] = p2p::run_tcp_bft_node(*nodes[i], static_cast<std::uint16_t>(base_port + i), peers,
                                           /*deadline_ms=*/8000, sc)
                         ? 1
                         : 0;
    });
  }
  for (auto& t : threads) t.join();
  return committed;
}
}  // namespace

int main() {
  init();  // crypto init once, on the main thread, before any node thread starts
  const Hash alice_addr = crypto::address_of(view(ed(1).public_key));
  const std::uint32_t n = 4;
  const ValidatorSet vset = make_vset(n);

  std::printf("== BFT over PLAINTEXT TCP: %u validators, fully-connected loopback mesh ==\n", n);
  {
    auto nodes = build_nodes(n, alice_addr, vset);
    auto committed = run_mesh(nodes, 17610, /*secure=*/nullptr);
    for (std::uint32_t i = 0; i < n; ++i) {
      CHECK_MSG(committed[i] == 1, "validator committed a block over TCP");
      CHECK(nodes[i]->ledger().tip().height == 1);
    }
    const Hash tip = nodes[0]->ledger().tip().hash();
    for (std::uint32_t i = 1; i < n; ++i)
      CHECK_MSG(nodes[i]->ledger().tip().hash() == tip, "all validators agree on the block hash");
  }

  // Long-term transport identities (independent of the BLS consensus keys). The
  // committed block is signed by the BLS keys + genesis, so it stays byte-
  // identical regardless of which ephemeral session keys encrypt the wire.
  std::vector<SecureSession::Identity> ids;
  for (std::uint32_t i = 0; i < n; ++i) ids.push_back(SecureSession::generate_identity());

  std::printf("== BFT over ENCRYPTED + AUTHENTICATED TCP (SecureSession) ==\n");
  {
    std::vector<SecureConfig> cfgs(n);
    for (std::uint32_t i = 0; i < n; ++i) {
      cfgs[i].identity = ids[i];
      for (std::uint32_t j = 0; j < n; ++j) {
        if (j == i) continue;
        cfgs[i].peer_kem_pk[j] = ids[j].kem.public_key;
        cfgs[i].peer_sig_pk[j] = ids[j].sig.public_key;  // truthful allow-list
      }
    }
    auto nodes = build_nodes(n, alice_addr, vset);
    auto committed = run_mesh(nodes, 17630, &cfgs);
    for (std::uint32_t i = 0; i < n; ++i) {
      CHECK_MSG(committed[i] == 1, "validator committed over the encrypted channel");
    }
    const Hash tip = nodes[0]->ledger().tip().hash();
    for (std::uint32_t i = 1; i < n; ++i)
      CHECK_MSG(nodes[i]->ledger().tip().hash() == tip, "encrypted validators agree on the block hash");
  }

  std::printf("== BFT over the RATCHETED tier (ArmoredChannel: FS + PCS) ==\n");
  {
    // Each node publishes a ratchet prekey; peers dial to it. Same identities +
    // allow-list as the SIGMA run, but tier = kRatcheted.
    std::vector<crypto::KeyPair> prekeys;
    for (std::uint32_t i = 0; i < n; ++i) prekeys.push_back(crypto::Ratchet::generate_prekey());

    std::vector<SecureConfig> cfgs(n);
    for (std::uint32_t i = 0; i < n; ++i) {
      cfgs[i].tier = p2p::TransportTier::kRatcheted;
      cfgs[i].identity = ids[i];
      cfgs[i].ratchet_prekey = prekeys[i];  // this node's prekey (to accept)
      for (std::uint32_t j = 0; j < n; ++j) {
        if (j == i) continue;
        cfgs[i].peer_sig_pk[j] = ids[j].sig.public_key;
        cfgs[i].peer_prekey[j] = prekeys[j].public_key;  // dial to peer j's prekey
      }
    }
    auto nodes = build_nodes(n, alice_addr, vset);
    auto committed = run_mesh(nodes, 17690, &cfgs);
    for (std::uint32_t i = 0; i < n; ++i)
      CHECK_MSG(committed[i] == 1, "validator committed over the ratcheted channel");
    const Hash tip = nodes[0]->ledger().tip().hash();
    for (std::uint32_t i = 1; i < n; ++i)
      CHECK_MSG(nodes[i]->ledger().tip().hash() == tip, "ratcheted validators agree on the block hash");
  }

  std::printf("== BFT over the NOISE XX tier (standards-based channel + PQ identity proof) ==\n");
  {
    // No peer static keys up front: Noise XX learns them in-band; the sig
    // allow-list is the only shared knowledge. Fresh X25519 static per boot.
    std::vector<SecureConfig> cfgs(n);
    for (std::uint32_t i = 0; i < n; ++i) {
      cfgs[i].tier = p2p::TransportTier::kNoiseXX;
      cfgs[i].identity = ids[i];
      cfgs[i].noise_prologue = Bytes{'b', 'c', '-', 't', 'e', 's', 't'};
      for (std::uint32_t j = 0; j < n; ++j)
        if (j != i) cfgs[i].peer_sig_pk[j] = ids[j].sig.public_key;
    }
    auto nodes = build_nodes(n, alice_addr, vset);
    auto committed = run_mesh(nodes, 17700, &cfgs);
    for (std::uint32_t i = 0; i < n; ++i)
      CHECK_MSG(committed[i] == 1, "validator committed over the Noise XX channel");
    const Hash tip = nodes[0]->ledger().tip().hash();
    for (std::uint32_t i = 1; i < n; ++i)
      CHECK_MSG(nodes[i]->ledger().tip().hash() == tip, "Noise XX validators agree on the block hash");
  }

  std::printf("== Noise XX allow-list: a mis-pinned node is excluded, the quorum still commits ==\n");
  {
    // Node 3 presents an identity nobody allow-listed (and it pins the others
    // wrongly) -> every link to it fails the proof check; 0-1-2 still commit.
    auto stranger = SecureSession::generate_identity();
    std::vector<SecureConfig> cfgs(n);
    for (std::uint32_t i = 0; i < n; ++i) {
      cfgs[i].tier = p2p::TransportTier::kNoiseXX;
      cfgs[i].identity = (i == 3) ? stranger : ids[i];
      for (std::uint32_t j = 0; j < n; ++j)
        if (j != i) cfgs[i].peer_sig_pk[j] = ids[j].sig.public_key;
    }
    auto nodes = build_nodes(n, alice_addr, vset);
    auto committed = run_mesh(nodes, 17720, &cfgs);
    for (std::uint32_t i = 0; i < 3; ++i)
      CHECK_MSG(committed[i] == 1, "allow-listed Noise XX validator committed");
    CHECK_MSG(committed[3] == 0, "the unlisted node never joined the Noise XX mesh");
  }

  std::printf("== SUBCHAINS over TCP: a 4-validator PARENT anchors a BFT child; all four commit the same block ==\n");
  {
    // The child: a 3-validator BFT chain finalizing two blocks in-process.
    GenesisSpec cg;
    cg.chain_id = 900; cg.timestamp = 1;
    std::vector<crypto::KeyPair> ck;
    for (std::uint8_t i = 0; i < 3; ++i) { ck.push_back(bls(static_cast<std::uint8_t>(0x90 + i))); cg.validators.push_back(Validator{ck.back().public_key, 1}); }
    ChildRegistration reg;
    reg.chain_id = 900; reg.genesis_header = ledger_from_genesis(cg)->tip(); reg.validators = cg.validators;
    consensus::BftEngine child(cg.validator_set(), ledger_from_genesis(cg));
    Anchor anchor; anchor.child_chain_id = 900;
    for (std::uint64_t t = 2; t <= 3; ++t) {
      Block b = child.propose({}, t);
      std::vector<consensus::Vote> votes;
      for (std::uint32_t i = 0; i < 3; ++i) votes.push_back(child.precommit(b, i, ck[i]));
      auto cert = child.try_commit(b, votes);
      CHECK(cert && child.finalize(b, *cert).ok);
      anchor.headers.push_back(CertifiedHeader{b.header, cert->encode()});
    }
    // The parent: same genesis (with the child registered) on every validator.
    GenesisSpec pg;
    pg.chain_id = 901; pg.timestamp = 1;
    for (std::uint32_t i = 0; i < n; ++i) pg.validators.push_back(Validator{bls(static_cast<std::uint8_t>(0x60 + i)).public_key, 1});
    SubchainPolicy pp; pp.max_children = 1; pp.max_depth = 1; pp.children = {reg};
    pp.commit_to(pg);
    std::vector<std::unique_ptr<NetworkedNode>> nodes;
    for (std::uint32_t i = 0; i < n; ++i) {
      nodes.push_back(std::make_unique<NetworkedNode>(901, pg.validator_set(), i, bls(static_cast<std::uint8_t>(0x60 + i)),
                                                      ledger_from_genesis(pg), /*timestamp=*/1));
      nodes[i]->set_anchors({anchor});  // whoever proposes anchors the same segment
      for (std::uint32_t j = 0; j < n; ++j) if (j != i) nodes[i]->add_peer(j);
    }
    auto committed = run_mesh(nodes, 17750, /*secure=*/nullptr);
    for (std::uint32_t i = 0; i < n; ++i) {
      CHECK_MSG(committed[i] == 1, "parent validator committed the anchoring block");
      CHECK(nodes[i]->ledger().tip().version == 3);
      CHECK_MSG(nodes[i]->ledger().subchains()->tip_of(900)->height == 2, "every validator recorded the child's tip");
    }
    const Hash tip = nodes[0]->ledger().tip().hash();
    for (std::uint32_t i = 1; i < n; ++i)
      CHECK_MSG(nodes[i]->ledger().tip().hash() == tip, "non-proposers validated the anchors identically");
  }

  std::printf("== VALIDATOR ROTATION over TCP: 0-1-2 schedule dropping node 3; node 3 refuses to vote but follows ==\n");
  {
    std::vector<Validator> smaller;
    for (std::uint32_t i = 0; i < 3; ++i) smaller.push_back(Validator{bls(static_cast<std::uint8_t>(0x60 + i)).public_key, 1});
    ValidatorSet new_set(smaller);
    auto nodes = build_nodes(n, alice_addr, vset);
    for (std::uint32_t i = 0; i < 3; ++i) nodes[i]->schedule_validator_set(new_set);   // node 3 did not agree
    auto committed = run_mesh(nodes, 17760, /*secure=*/nullptr);
    for (std::uint32_t i = 0; i < n; ++i) {
      CHECK_MSG(committed[i] == 1, "every node committed the rotation block (node 3 followed the certificate)");
      CHECK_MSG(nodes[i]->validators().hash() == new_set.hash(), "the new set is in force on every node");
    }
    const Hash tip = nodes[0]->ledger().tip().hash();
    for (std::uint32_t i = 1; i < n; ++i) CHECK(nodes[i]->ledger().tip().hash() == tip);
  }

  std::printf("== boot wiring: a profile's transport tier builds the config from records ==\n");
  {
    using aviary::AssuranceProfile;
    // The address book of peer records the transport reads (kem + sig + prekey).
    std::vector<crypto::KeyPair> prekeys;
    for (std::uint32_t i = 0; i < n; ++i) prekeys.push_back(crypto::Ratchet::generate_prekey());
    std::vector<p2p::PeerRecord> records;
    for (std::uint32_t i = 0; i < n; ++i)
      records.push_back(p2p::PeerRecord{i, "127.0.0.1", static_cast<std::uint16_t>(17730 + i),
                                        ids[i].kem.public_key, ids[i].sig.public_key,
                                        prekeys[i].public_key, {}});

    auto tier_of = [](const AssuranceProfile& p) {
      return p.transport() == AssuranceProfile::Transport::kRatcheted ? p2p::TransportTier::kRatcheted
                                                                      : p2p::TransportTier::kMutual;
    };
    // standard -> kMutual (KEM keys wired, no prekeys); hardened -> kRatcheted.
    p2p::SecureConfig std_cfg = p2p::secure_config_from_records(
        tier_of(AssuranceProfile::standard()), ids[0], prekeys[0], /*self=*/0, records);
    CHECK(std_cfg.tier == p2p::TransportTier::kMutual);
    CHECK(std_cfg.peer_kem_pk.size() == n - 1 && std_cfg.peer_prekey.empty());
    CHECK(std_cfg.peer_sig_pk.at(1) == ids[1].sig.public_key);

    p2p::SecureConfig hard_cfg = p2p::secure_config_from_records(
        tier_of(AssuranceProfile::hardened()), ids[0], prekeys[0], /*self=*/0, records);
    CHECK(hard_cfg.tier == p2p::TransportTier::kRatcheted);
    CHECK(hard_cfg.peer_prekey.size() == n - 1 && hard_cfg.peer_kem_pk.empty());
    CHECK(hard_cfg.peer_prekey.at(2) == prekeys[2].public_key);

    // And a mesh built from those hardened configs actually commits.
    std::vector<p2p::SecureConfig> cfgs;
    for (std::uint32_t i = 0; i < n; ++i)
      cfgs.push_back(p2p::secure_config_from_records(tier_of(AssuranceProfile::hardened()), ids[i],
                                                     prekeys[i], i, records));
    auto nodes = build_nodes(n, alice_addr, vset);
    auto committed = run_mesh(nodes, 17730, &cfgs);
    for (std::uint32_t i = 0; i < n; ++i)
      CHECK_MSG(committed[i] == 1, "a mesh wired from hardened-profile records commits");
  }

  std::printf("== reconnect: a severed link heals by redial; consensus recovers via round change ==\n");
  {
    // A LINE 0-1-2-3 so the 1-2 link is a genuine cut vertex: severing it
    // partitions {0,1} from {2,3} - neither side is a quorum, so consensus can
    // ONLY finish if the dialer-side redial heals the link (messages lost on the
    // dead socket are not replayed; the round machinery recovers).
    const std::vector<std::pair<std::uint32_t, std::uint32_t>> edges = {{0, 1}, {1, 2}, {2, 3}};
    auto nodes = build_nodes(n, alice_addr, vset, /*full_mesh=*/false);
    for (auto [a, b] : edges) {
      nodes[a]->add_peer(b);
      nodes[b]->add_peer(a);
    }
    // Node 1 severs its link to node 2 after the first frame it receives from it.
    // Node 1 is the dialer of 2 (lower id dials higher), so redial is its job.
    const p2p::ChaosConfig chaos{/*peer=*/2, /*after_frames=*/1};

    std::vector<char> committed(n, 0);
    std::vector<std::thread> threads;
    for (std::uint32_t i = 0; i < n; ++i) {
      std::vector<PeerAddr> peers;
      for (auto [a, b] : edges) {
        if (a == i) peers.push_back(PeerAddr{b, "127.0.0.1", static_cast<std::uint16_t>(17670 + b)});
        if (b == i) peers.push_back(PeerAddr{a, "127.0.0.1", static_cast<std::uint16_t>(17670 + a)});
      }
      const p2p::ChaosConfig* ch = (i == 1) ? &chaos : nullptr;
      threads.emplace_back([&, i, peers, ch] {
        committed[i] = p2p::run_tcp_bft_node(*nodes[i], static_cast<std::uint16_t>(17670 + i), peers,
                                             /*deadline_ms=*/8000, /*secure=*/nullptr, ch)
                           ? 1
                           : 0;
      });
    }
    for (auto& t : threads) t.join();

    for (std::uint32_t i = 0; i < n; ++i)
      CHECK_MSG(committed[i] == 1, "every validator committed despite the mid-consensus link drop");
    const Hash tip = nodes[0]->ledger().tip().hash();
    for (std::uint32_t i = 1; i < n; ++i)
      CHECK_MSG(nodes[i]->ledger().tip().hash() == tip, "all agree on the block after the link healed");
  }

  std::printf("== allow-list rejection: a mis-pinned identity is excluded; the honest quorum still commits ==\n");
  {
    // Everyone holds the truthful keys EXCEPT: nodes 0,1,2 have the wrong signing
    // key pinned for node 3. When they dial node 3, its real (authenticated)
    // identity won't match what they expect -> they drop the link. Node 3 is thus
    // excluded, but 0-1-2 are a quorum (3 of 4) and finalize without it.
    const SecureSession::Identity wrong = SecureSession::generate_identity();
    std::vector<SecureConfig> cfgs(n);
    for (std::uint32_t i = 0; i < n; ++i) {
      cfgs[i].identity = ids[i];
      for (std::uint32_t j = 0; j < n; ++j) {
        if (j == i) continue;
        cfgs[i].peer_kem_pk[j] = ids[j].kem.public_key;
        const bool mispin = (i < 3 && j == 3);
        cfgs[i].peer_sig_pk[j] = mispin ? wrong.sig.public_key : ids[j].sig.public_key;
      }
    }
    auto nodes = build_nodes(n, alice_addr, vset);
    auto committed = run_mesh(nodes, 17650, &cfgs);
    for (std::uint32_t i = 0; i < 3; ++i)
      CHECK_MSG(committed[i] == 1, "the honest quorum finalized without the mis-pinned peer");
    const Hash tip = nodes[0]->ledger().tip().hash();
    CHECK(nodes[1]->ledger().tip().hash() == tip);
    CHECK(nodes[2]->ledger().tip().hash() == tip);
    CHECK_MSG(committed[3] == 0, "the mis-pinned validator was excluded and did not commit");
  }

  return bctest::summary();
}
