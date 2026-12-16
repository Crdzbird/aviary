#!/usr/bin/env bash
# Packs the npm package, installs the archive into an empty project and runs a
# program with it, as a consumer does.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
unset AVIARY_DYLIB
(cd "$ROOT/bridge/bindings/aviary-node" && npm pack --silent --pack-destination "$(if command -v cygpath > /dev/null; then cygpath -m "$WORK"; else echo "$WORK"; fi)")
mkdir "$WORK/app"
cd "$WORK/app"
npm init -y > /dev/null
npm install --no-audit --no-fund --silent ../aviary-ledger-*.tgz
cat > main.js <<'JS'
const aviary = require('aviary-ledger');
const digest = Buffer.from(aviary.hash(Buffer.from('abc'))).toString('hex');
const node = aviary.newNode(1n);
const alice = node.newAccount();
node.credit(alice.address, 100n);
node.submitTransfer(alice.secret, Buffer.alloc(32), 40n, 0n);
console.log(digest, String(node.produceBlock(1n)), String(node.balance(alice.address)));
JS
GOT="$(node main.js | tr -d '\r')"
WANT="6437b3ac38465133ffb63b75273a8db548c558465d79db03fd359c6cd5bd9d85 1 60"
[[ "$GOT" == "$WANT" ]] || { echo "ERROR: the program printed '$GOT'" >&2; exit 1; }
echo "npm package installed and run ($(wc -c < "$(ls ../aviary-ledger-*.tgz)" | tr -d ' ') bytes packed)"
