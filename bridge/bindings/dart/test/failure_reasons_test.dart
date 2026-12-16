import 'dart:typed_data';

import 'package:aviary_dart/aviary.dart';
import 'package:test/test.dart';

Matcher fails(AviaryStatus status, String reason) => throwsA(
  isA<AviaryException>()
      .having((e) => e.status, 'status', status)
      .having((e) => e.message, 'message', contains(reason)),
);

void main() {
  final bc = Aviary.instance;
  final garbage = Uint8List.fromList([1, 2, 3]);

  test('a failure carries its kind and the reason', () {
    final node = bc.createNode(7);
    expect(
      () => node.blockAt(9),
      fails(AviaryStatus.notFound, 'no block at height'),
    );
    expect(() => bc.restoreNode(garbage), fails(AviaryStatus.badInput, ':'));
    node
      ..fundAccount(5)
      ..produceBlock(1);
    expect(
      () => node.credit(Uint8List(32), 1),
      fails(AviaryStatus.genesisSealed, 'sealed'),
    );
    node.dispose();
  });

  test('a pruned node keeps its newest block and still restores', () {
    final node = bc.createNode(8);
    for (var i = 1; i <= 5; i++) {
      node.produceBlock(i);
    }
    expect(node.prune(4), 3);
    expect(
      () => node.blockAt(3),
      fails(AviaryStatus.notFound, 'no block at height'),
    );
    expect(node.prune(100), 1);
    final snapshot = node.snapshot();
    final back = bc.restoreNode(snapshot);
    expect(back.height(), 5);
    expect(back.stateRoot(), node.stateRoot());
    expect(
      () => bc.restoreNode(snapshot, replay: true),
      fails(AviaryStatus.failure, 'pruned'),
    );
    back.dispose();
    node.dispose();
  });

  test('refused sessions and books say so', () {
    final me = bc.generateSecureIdentity();
    expect(
      () => bc.acceptSecureSession(me, garbage),
      fails(AviaryStatus.badInput, 'secure accept failed: '),
    );
    final dialing = bc.initiateSecureSession(me.kem.public, me.sig);
    expect(
      () => dialing.complete(garbage),
      fails(AviaryStatus.badInput, 'secure complete failed: '),
    );
    final book = bc.newAddressBook();
    expect(
      () => book.add(garbage),
      fails(AviaryStatus.badInput, 'address book add failed: '),
    );
    expect(
      () => book.merge(garbage),
      fails(AviaryStatus.badInput, 'address book merge failed: '),
    );
  });
}
