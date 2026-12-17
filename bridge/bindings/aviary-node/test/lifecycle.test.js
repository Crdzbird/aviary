'use strict';
const assert = require('node:assert');
const v8 = require('node:v8');
const vm = require('node:vm');
const aviary = require('../index.js');

const node = aviary.newNode(5n);
let events = 0;
node.onEvent(() => { events += 1; });
node.produceBlock(1n);
assert.ok(events > 0);
const before = events;
node.onEvent(() => { throw new Error('from the hook'); });
const warnings = [];
process.on('warning', (w) => warnings.push(w.message));
assert.strictEqual(node.produceBlock(2n), 2);
assert.strictEqual(events, before);
node.onEvent(null);
node.free();
node.free();
assert.strictEqual(node.height(), 0);
assert.throws(() => node.stateRoot());

const store = new aviary.KeyStore('passphrase');
store.free();
store.free();
assert.throws(() => store.reveal(Buffer.alloc(32)));

const pool = new aviary.SealedMempool(4);
pool.free();
pool.free();
assert.strictEqual(pool.size, 0);

v8.setFlagsFromString('--expose-gc');
const gc = vm.runInNewContext('gc');
let collected = 0;
const watch = new FinalizationRegistry(() => { collected += 1; });
(function create() {
  for (let i = 0; i < 100; i++) watch.register(aviary.newNode(BigInt(i + 1)), i);
})();
setImmediate(() => {
  gc();
  setTimeout(() => {
    assert.ok(collected > 50, `only ${collected} of 100 dropped nodes were collected`);
    assert.ok(warnings.includes('from the hook'));
    console.log('lifecycle OK');
  }, 50);
});
