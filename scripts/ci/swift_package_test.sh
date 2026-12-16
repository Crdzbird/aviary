#!/usr/bin/env bash
# Builds and runs a program in an empty package that depends on the Aviary
# Swift package, then compiles the package for iOS.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
export AVIARY_LOCAL_XCFRAMEWORKS=1
bash "$ROOT/scripts/apple/stage_swift.sh" > /dev/null
ln -s "$ROOT" "$WORK/aviary"
mkdir -p "$WORK/app/Sources/App"
cd "$WORK/app"
cat > Package.swift <<'SWIFT'
// swift-tools-version: 5.10
import PackageDescription

let package = Package(
    name: "App",
    platforms: [.macOS(.v12)],
    dependencies: [.package(path: "../aviary")],
    targets: [.executableTarget(name: "App", dependencies: [.product(name: "Aviary", package: "aviary")])]
)
SWIFT
cat > Sources/App/main.swift <<'SWIFT'
import Aviary
import Foundation

let digest = try Aviary.hash(Data("abc".utf8)).map { String(format: "%02x", $0) }.joined()
let node = try Aviary.makeNode(chainID: 1)
let alice = try node.newAccount()
try node.credit(address: alice.address, amount: 100)
_ = try node.submitTransfer(secret: alice.secret, to: Data(count: 32), amount: 40, nonce: 0)
let height = try node.produceBlock(timestamp: 1)
print(digest, height, node.balance(address: alice.address))
SWIFT
swift build -c release > build.log 2>&1 || { tail -40 build.log >&2; exit 1; }
GOT="$(swift run -c release --skip-build App 2> /dev/null)"
WANT="6437b3ac38465133ffb63b75273a8db548c558465d79db03fd359c6cd5bd9d85 1 60"
[[ "$GOT" == "$WANT" ]] || { echo "ERROR: the program printed '$GOT'" >&2; exit 1; }
echo "Swift package run"
cd "$ROOT"
xcodebuild -scheme Aviary -destination "generic/platform=iOS" -derivedDataPath "$WORK/ios" build > "$WORK/ios.log" 2>&1 \
  || { tail -40 "$WORK/ios.log" >&2; exit 1; }
echo "Swift package compiled for iOS"
