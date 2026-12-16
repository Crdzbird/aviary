'use strict';
const assert = require('node:assert');
const aviary = require('../index.js');

const garbage = Buffer.from([1, 2, 3]);
const is = (code, reason) => (e) => e instanceof aviary.AviaryError && e.code === code && reason.test(e.message);

const node = aviary.newNode(7n);
assert.throws(() => node.blockAt(9), is('AVIARY_NOT_FOUND', /no block at height/));
assert.throws(() => aviary.restoreNode(garbage), is('AVIARY_BAD_INPUT', /node restore: ./));
assert.throws(() => aviary.loadKeyStore(garbage), is('AVIARY_BAD_INPUT', /keystore load: ./));
for (let i = 1; i <= 5; i += 1) node.produceBlock(i);
assert.throws(() => node.credit(Buffer.alloc(32), 1), is('AVIARY_GENESIS_SEALED', /sealed/));

assert.strictEqual(node.prune(4), 3);
assert.throws(() => node.blockAt(3), is('AVIARY_NOT_FOUND', /no block at height/));
assert.strictEqual(node.prune(100), 1);
const snapshot = node.snapshot();
const back = aviary.restoreNode(snapshot);
assert.strictEqual(back.height(), 5);
assert.deepStrictEqual(back.stateRoot(), node.stateRoot());
assert.throws(() => aviary.restoreNode(snapshot, { replay: true }), is('AVIARY_FAILED', /pruned/));
back.free();
node.free();
assert.throws(() => node.stateRoot(), is('AVIARY_BAD_INPUT', /null/));
