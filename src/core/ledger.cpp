#include "aviary/ledger.hpp"

#include <memory>
#include <optional>
#include <stdexcept>

namespace aviary {

namespace {
// Total encoded size of a block's transactions - the quantity ChainSpec bounds.
std::uint64_t total_tx_bytes(const std::vector<Transaction>& txs) {
  std::uint64_t n = 0;
  for (const auto& tx : txs) n += tx.encoded_size();
  return n;
}

// Whether [txs] fits the chain's block ceilings. Empty message = fits.
std::string block_limit_error(const ChainSpec& spec, const std::vector<Transaction>& txs) {
  if (spec.max_block_txs != 0 && txs.size() > spec.max_block_txs) {
    return "block exceeds max tx count";
  }
  if (spec.max_block_bytes != 0 && total_tx_bytes(txs) > spec.max_block_bytes) {
    return "block exceeds max byte size";
  }
  return {};
}

// Whether two headers on the same tip describe the same execution. The
// timestamp and the consensus data do not take part in it.
bool same_execution(const BlockHeader& a, const BlockHeader& b) {
  return a.version == b.version && a.height == b.height && a.parent_hash == b.parent_hash &&
         a.tx_root == b.tx_root && a.state_root == b.state_root && a.receipt_root == b.receipt_root &&
         a.anchor_root == b.anchor_root && a.ops_root == b.ops_root && a.subchain_root == b.subchain_root;
}
}  // namespace

Ledger::Ledger(ChainSpec spec, std::unique_ptr<StateMachine> genesis_state,
               std::uint64_t genesis_timestamp)
    : spec_(spec), state_(std::move(genesis_state)) {
  const crypto::ByteView policy(spec_.subchain_policy.data(), spec_.subchain_policy.size());
  const std::uint8_t format = subchain_policy_format(policy);
  if (format == 1) {
    // A parent chain: an invalid policy is a boot failure, never a silent
    // "anchors nothing" (std::invalid_argument propagates).
    registry_ = SubchainRegistry::from_policy(spec_.chain_id, SubchainPolicy::decode_all(policy));
  }
  if (format == 2) {
    dynamic_ = DynamicSubchainRegistry::from_policy(spec_.chain_id, spec_.genesis_hash,
                                                    DynamicSubchainPolicy::decode_all(policy));
  }
  if (format > 2) throw std::invalid_argument("subchain policy: unknown format");
  tip_.version = dynamic_ ? 4 : registry_ ? 3 : 1;
  tip_.chain_id = spec_.chain_id;
  tip_.height = 0;
  tip_.parent_hash = crypto::zero_hash();
  tip_.timestamp = genesis_timestamp;
  tip_.tx_root = compute_tx_root({});
  tip_.state_root = state_->state_root();
  if (registry_) tip_.subchain_root = registry_->root();  // anchor_root = zero (no anchors)
  if (dynamic_) tip_.subchain_root = dynamic_->root();
}

BlockError Ledger::check_header(const BlockHeader& h) const {
  if (h.chain_id != spec_.chain_id) return BlockError::failure("chain_id mismatch");
  // Version fence (docs/design/SUBCHAINS.md I2): anchor-carrying headers only
  // on a parent chain, and a parent chain only accepts anchor-carrying headers
  // (a lower version would skip the subchain_root commitment).
  if (h.version >= 3 && !registry_ && !dynamic_)
    return BlockError::failure("version-3 header on a chain with no subchain policy");
  if (h.version < 3 && registry_) return BlockError::failure("parent chain requires version-3 headers");
  if (h.version > 3 && registry_)
    return BlockError::failure("a version 1 subchain policy takes exactly version-3 headers");
  if (h.version != 4 && dynamic_)
    return BlockError::failure("a dynamic subchain policy takes exactly version-4 headers");
  if (h.height != tip_.height + 1) return BlockError::failure("non-sequential height");
  if (h.parent_hash != tip_.hash()) return BlockError::failure("parent hash mismatch");
  if (h.timestamp < tip_.timestamp) return BlockError::failure("non-monotonic timestamp");
  return BlockError::success();
}

Block Ledger::build_block(std::vector<Transaction> txs, std::uint64_t timestamp,
                          std::vector<Anchor> anchors, std::vector<SubchainOp> ops) {
  if (std::string e = block_limit_error(spec_, txs); !e.empty()) {
    throw std::runtime_error("build_block: " + e);
  }
  if (!anchors.empty() && !registry_ && !dynamic_)
    throw std::runtime_error("build_block: anchors on a non-parent chain");
  if (!ops.empty() && !dynamic_)
    throw std::runtime_error("build_block: registry operations on a chain with no dynamic subchain policy");
  std::optional<SubchainRegistry> reg = registry_;  // working copy
  if (reg) {
    if (std::string e = reg->apply_anchors(anchors); !e.empty()) throw std::runtime_error("build_block: invalid anchor: " + e);
  }
  std::optional<DynamicSubchainRegistry> dyn = dynamic_;
  if (dyn) {
    if (std::string e = dyn->apply(tip_.height + 1, ops, anchors); !e.empty())
      throw std::runtime_error("build_block: " + e);
  }
  const bool with_receipts =
      spec_.produce_receipts || registry_.has_value() || dynamic_.has_value();  // v3 implies v2's receipts
  auto working = state_->clone();
  std::vector<Receipt> receipts;
  std::vector<Hash> leaves;
  leaves.reserve(txs.size());
  for (const auto& tx : txs) {
    if (tx.chain_id != spec_.chain_id) {
      throw std::runtime_error("build_block: tx chain_id mismatch");
    }
    if (!spec_.accepts(tx.algo())) {
      throw std::runtime_error("build_block: signature scheme not accepted by chain");
    }
    leaves.push_back(tx_leaf_hash(tx.encode()));
    if (!sig_cache_->verify(tx, leaves.back())) {
      throw std::runtime_error("build_block: bad signature");
    }
    const ValidationResult vr = working->validate(tx);
    if (!vr.ok) throw std::runtime_error("build_block: invalid tx: " + vr.error);
    if (with_receipts) receipts.push_back(Receipt{1, working->tx_fee(tx)});  // pre-apply
    working->apply(tx);
  }

  Block block;
  block.header.version = dynamic_ ? 4 : registry_ ? 3 : (spec_.produce_receipts ? 2 : 1);
  block.header.chain_id = spec_.chain_id;
  block.header.height = tip_.height + 1;
  block.header.parent_hash = tip_.hash();
  block.header.timestamp = timestamp;
  block.header.tx_root = tx_root_from_leaves(leaves);
  block.header.state_root = working->state_root();
  if (with_receipts) block.header.receipt_root = compute_receipt_root(receipts);
  if (reg) {
    block.header.anchor_root = compute_anchor_root(anchors);
    block.header.subchain_root = reg->root();
    block.anchors = std::move(anchors);
  }
  if (dyn) {
    block.header.anchor_root = compute_anchor_root(anchors);
    block.header.ops_root = compute_ops_root(ops);
    block.header.subchain_root = dyn->root();
    block.anchors = std::move(anchors);
    block.ops = std::move(ops);
  }
  block.transactions = std::move(txs);
  prepared_ = Prepared{block.header, Worked{std::move(working), std::move(receipts), std::move(reg), std::move(dyn)}};
  return block;
}

BlockError Ledger::check_contents(const Block& block, const std::vector<Hash>& leaves) const {
  if (tx_root_from_leaves(leaves) != block.header.tx_root) return BlockError::failure("tx_root mismatch");
  if (!block.anchors.empty() && !registry_ && !dynamic_)
    return BlockError::failure("anchors on a chain with no subchain policy");
  if (!block.ops.empty() && !dynamic_)
    return BlockError::failure("registry operations on a chain with no dynamic subchain policy");
  if ((registry_ || dynamic_) && compute_anchor_root(block.anchors) != block.header.anchor_root)
    return BlockError::failure("anchor_root mismatch");
  if (dynamic_ && compute_ops_root(block.ops) != block.header.ops_root)
    return BlockError::failure("ops_root mismatch");
  return BlockError::success();
}

// Runs the block on a working copy: the subchain anchors first
// (docs/design/SUBCHAINS.md section 6), then each transaction, then the roots.
BlockError Ledger::execute(const Block& block, const std::vector<Hash>& leaves, Worked& out) const {
  out.dynamic = dynamic_;
  if (out.dynamic) {
    if (std::string e = out.dynamic->apply(block.header.height, block.ops, block.anchors); !e.empty())
      return BlockError::failure("invalid subchain content: " + e);
  }
  out.registry = registry_;
  if (out.registry) {
    if (std::string e = out.registry->apply_anchors(block.anchors); !e.empty())
      return BlockError::failure("invalid anchor: " + e);
  }

  out.state = state_->clone();
  const bool with_receipts = block.header.version >= 2;
  for (std::size_t i = 0; i < block.transactions.size(); ++i) {
    const Transaction& tx = block.transactions[i];
    if (tx.chain_id != spec_.chain_id) return BlockError::failure("tx chain_id mismatch");
    if (!spec_.accepts(tx.algo())) return BlockError::failure("signature scheme not accepted by chain");
    if (!sig_cache_->verify(tx, leaves[i])) return BlockError::failure("invalid tx signature");
    const ValidationResult vr = out.state->validate(tx);
    if (!vr.ok) return BlockError::failure("invalid tx: " + vr.error);
    if (with_receipts) out.receipts.push_back(Receipt{1, out.state->tx_fee(tx)});  // pre-apply
    out.state->apply(tx);
  }

  if (out.state->state_root() != block.header.state_root) return BlockError::failure("state_root mismatch");
  if (with_receipts && compute_receipt_root(out.receipts) != block.header.receipt_root)
    return BlockError::failure("receipt_root mismatch");
  if (out.registry && out.registry->root() != block.header.subchain_root)
    return BlockError::failure("subchain_root mismatch");
  if (out.dynamic && out.dynamic->root() != block.header.subchain_root)
    return BlockError::failure("subchain_root mismatch");
  return BlockError::success();
}

// Every check of a block on the current tip. On success prepared_ holds its
// result. The size limits come before any work per transaction, so a peer
// cannot force much of it with one message.
BlockError Ledger::prepare(const Block& block) const {
  if (BlockError e = check_header(block.header); !e.ok) return e;
  if (std::string e = block_limit_error(spec_, block.transactions); !e.empty()) return BlockError::failure(e);
  std::vector<Hash> leaves;
  leaves.reserve(block.transactions.size());
  for (const auto& tx : block.transactions) leaves.push_back(tx_leaf_hash(tx.encode()));
  if (BlockError e = check_contents(block, leaves); !e.ok) return e;
  if (prepared_ && same_execution(prepared_->header, block.header)) return BlockError::success();
  Worked result;
  if (BlockError e = execute(block, leaves, result); !e.ok) return e;
  prepared_ = Prepared{block.header, std::move(result)};
  return BlockError::success();
}

BlockError Ledger::validate_block(const Block& block) const { return prepare(block); }

BlockError Ledger::process_block(const Block& block) {
  if (BlockError e = prepare(block); !e.ok) return e;
  Worked result = std::move(prepared_->result);
  prepared_.reset();
  state_ = std::move(result.state);
  last_receipts_ = std::move(result.receipts);
  if (result.registry) registry_ = std::move(result.registry);
  if (result.dynamic) {
    dynamic_ = std::move(result.dynamic);
    dynamic_->compact();
  }
  tip_ = block.header;
  return BlockError::success();
}

Bytes Ledger::snapshot() const {
  codec::CodecWriter w;
  const Bytes tip_bytes = tip_.encode();
  const Bytes state_bytes = state_->serialize();
  w.write_bytes(codec::ByteView(tip_bytes.data(), tip_bytes.size()));
  w.write_bytes(codec::ByteView(state_bytes.data(), state_bytes.size()));
  if (registry_) {  // parent chains append their child tips; others are byte-identical to before
    const Bytes reg_bytes = registry_->serialize_tips();
    w.write_bytes(codec::ByteView(reg_bytes.data(), reg_bytes.size()));
  }
  if (dynamic_) {
    const Bytes reg_bytes = dynamic_->serialize();
    w.write_bytes(codec::ByteView(reg_bytes.data(), reg_bytes.size()));
  }
  return w.take();
}

std::unique_ptr<Ledger> Ledger::restore(ChainSpec spec, codec::ByteView snapshot) {
  codec::CodecReader r(snapshot);
  const Bytes tip_bytes = r.read_bytes();
  const Bytes state_bytes = r.read_bytes();
  Bytes reg_bytes;
  if (!spec.subchain_policy.empty()) reg_bytes = r.read_bytes();
  r.assert_fully_consumed();

  BlockHeader tip = BlockHeader::decode_all(codec::ByteView(tip_bytes.data(), tip_bytes.size()));
  auto state = deserialize_state(spec.state_model, codec::ByteView(state_bytes.data(), state_bytes.size()));

  // The public constructor seeds a genesis tip; overwrite it with the restored
  // tip so the chain resumes at the snapshotted height.
  auto ledger = std::make_unique<Ledger>(spec, std::move(state), tip.timestamp);
  ledger->tip_ = tip;
  if (ledger->registry_) {
    ledger->registry_->restore_tips(codec::ByteView(reg_bytes.data(), reg_bytes.size()));
    if (ledger->registry_->root() != tip.subchain_root) throw std::invalid_argument("snapshot: subchain_root mismatch");
  }
  if (ledger->dynamic_) {
    ledger->dynamic_->restore(codec::ByteView(reg_bytes.data(), reg_bytes.size()));
    if (ledger->dynamic_->root() != tip.subchain_root) throw std::invalid_argument("snapshot: subchain_root mismatch");
  }
  return ledger;
}

std::unique_ptr<Ledger> Ledger::restore(ChainSpec spec, codec::ByteView snapshot,
                                        std::vector<Receipt> tip_receipts) {
  std::unique_ptr<Ledger> ledger = restore(std::move(spec), snapshot);
  const BlockHeader& tip = ledger->tip_;
  const bool commits_receipts = tip.version >= 2 && tip.height > 0;
  if (!commits_receipts && !tip_receipts.empty())
    throw std::invalid_argument("snapshot: receipts for a tip that commits none");
  if (commits_receipts && compute_receipt_root(tip_receipts) != tip.receipt_root)
    throw std::invalid_argument("snapshot: receipt_root mismatch");
  ledger->last_receipts_ = std::move(tip_receipts);
  return ledger;
}

}  // namespace aviary
