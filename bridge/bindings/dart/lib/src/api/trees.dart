part of '../aviary_native.dart';

/// Chain trees: a declared family of chains built and driven together.
/// {@category Subchains and trees}
extension AviaryTrees on Aviary {
  /// Canonically encodes a tree node, children first.
  Uint8List encodeTreeNode(TreeNode n) {
    final bp =
        (n.blueprint ?? makeBlueprint(consensus: 'bft', stateModel: 'account'))
            .encoded;
    final secrets = _concat(n.validators.map((v) => v.secret ?? Uint8List(32)));
    final pks = _concat(n.validators.map((v) => v.publicKey));
    final kids = _blobList([for (final c in n.children) encodeTreeNode(c)]);
    return _withU64s(
      [for (final a in n.accounts) a.balance],
      (bal) => _withU64s(
        [for (final v in n.validators) v.power],
        (pw) => _scoped(
          [bp, _concat(n.accounts.map((a) => a.address)), pks, secrets, kids],
          (p) => _take(
            lib
                .fn<_TreeNodeC>('aviary_chain_tree_node_encode')
                .asFunction<_TreeNodeD>()(
              n.chainId,
              p[0],
              bp.length,
              n.assuranceLevel,
              p[1],
              bal,
              n.accounts.length,
              p[2],
              p[3],
              pw,
              n.validators.length,
              n.maxAnchorsPerBlock,
              n.maxHeadersPerAnchor,
              p[4],
              kids.length,
            ),
            'chain_tree_node_encode',
          ),
        ),
      ),
    );
  }

  /// Why a spec is structurally invalid; empty means valid.
  String chainTreeSpecError(Uint8List spec) =>
      String.fromCharCodes(_bufOp('aviary_chain_tree_spec_error', spec));

  /// Builds a family from [root]. Throws with the engine's reason when the
  /// spec is malformed, or the registry or posture refuses it.
  ChainTree buildChainTree(TreeNode root) {
    final spec = encodeTreeNode(root);
    return _scoped([spec], (p) {
      final h = lib
          .fn<_TreeBuildC>('aviary_chain_tree_build')
          .asFunction<_TreeBuildD>()(p[0], spec.length);
      return ChainTree._(this, _requireHandle(h, 'chain tree'));
    });
  }
}
