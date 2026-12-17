part of '../aviary_native.dart';

/// Single validator chain nodes and custodial key stores.
/// {@category Ledger}
extension AviaryNodes on Aviary {
  /// Creates an in memory single validator chain.
  Node createNode(int chainId) {
    final h = lib.fn<_NodeNewC>('aviary_node_new').asFunction<_NodeNewD>()(
      chainId,
    );
    return Node._(this, _requireHandle(h, 'node creation'));
  }

  /// Alias of [createNode].
  Node newNode(int chainId) => createNode(chainId);

  /// Creates a custodial key store protected by [passphrase], unlocked.
  KeyStore createKeyStore(String passphrase) => _withUtf8(passphrase, (cp) {
    final h = lib.fn<_KsNewC>('aviary_keystore_new').asFunction<_KsNewD>()(cp);
    return KeyStore._(this, _requireHandle(h, 'keystore creation'));
  });

  /// Loads a serialised key store. It comes back locked.
  KeyStore loadKeyStore(Uint8List blob) => _scoped([blob], (p) {
    final h = lib.fn<_KsLoadC>('aviary_keystore_load').asFunction<_KsLoadD>()(
      p[0],
      blob.length,
    );
    return KeyStore._(this, _requireHandle(h, 'keystore load'));
  });
}

/// Durable state: the whole chain as one blob, and files around it.
/// {@category Ledger}
extension NodeStorage on Node {
  /// The chain id, the genesis credits and every finalized block with its
  /// certificate as one blob. Pending mempool transactions are not included.
  Uint8List snapshot() => _bufOfNode('aviary_node_snapshot', 'snapshot');

  /// The encoded finalized block at [height], 1 based. Throws when absent.
  Uint8List blockAt(int height) => _bc._take(
    _lib
        .fn<_ChainProposeC>('aviary_node_block_at')
        .asFunction<_ChainProposeD>()(
      _h,
      height,
    ),
    'block_at',
  );

  /// Drops the finalized blocks below [height], but never the newest, and
  /// returns how many. A node keeps every block in memory until this is
  /// called. A snapshot taken afterwards still restores, but not with replay.
  int prune(int height) => _lib
      .fn<_TreeU64IdC>('aviary_node_prune')
      .asFunction<_TreeU64IdD>()(_h, height);

  /// Writes [snapshot] to [path] atomically: a sibling temporary file is
  /// written and flushed, then renamed over [path].
  Future<void> saveTo(String path) async {
    final bytes = snapshot();
    final tmp = File('$path.tmp');
    await tmp.writeAsBytes(bytes, flush: true);
    await tmp.rename(path);
  }
}

/// Rebuilding nodes from durable state.
/// {@category Ledger}
extension AviaryNodeStorage on Aviary {
  /// A node rebuilt from [snapshot]. A current snapshot carries the ledger
  /// state and resumes from the tip at once; [replay] forces every block
  /// through consensus instead, verifying each certificate, which is slow but
  /// audits the archive. A malformed blob throws with [AviaryStatus.badInput].
  Node restoreNode(Uint8List snapshot, {bool replay = false}) =>
      _scoped([snapshot], (p) {
        final symbol = replay
            ? 'aviary_node_restore_replay'
            : 'aviary_node_restore';
        final h = lib.fn<_KsLoadC>(symbol).asFunction<_KsLoadD>()(
          p[0],
          snapshot.length,
        );
        return Node._(this, _requireHandle(h, 'node restore'));
      });

  /// [restoreNode] from the file at [path], or null when there is no file.
  Future<Node?> restoreNodeFrom(String path) async {
    final file = File(path);
    if (!await file.exists()) return null;
    return restoreNode(await file.readAsBytes());
  }
}
