#!/usr/bin/env bash
# Installs the Go module of this checkout's HEAD commit into an empty project,
# as `go get` does, and builds and runs a program with it: no engine is built,
# no build tag and no cgo flag is set. Then the same with a vendor folder. The
# repository's GitHub address is redirected to this checkout, so the go command
# packs the module itself, with the files it would give a consumer.
# Usage: go_module_test.sh   (tests the commit, not uncommitted changes)
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
MODULE="$(sed -n 's/^module //p' "$ROOT/bridge/bindings/go/go.mod")"
die() { echo "ERROR: $*" >&2; exit 1; }
native() { if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else echo "$1"; fi; }

WORK="$(mktemp -d)"
trap 'GOMODCACHE="$(native "$WORK/mod")" go clean -modcache; rm -rf "$WORK"' EXIT
unset CGO_CFLAGS CGO_LDFLAGS DYLD_LIBRARY_PATH LD_LIBRARY_PATH
repo="$(native "$ROOT")"
GOMODCACHE="$(native "$WORK/mod")"
export GOMODCACHE GOFLAGS="" GOPROXY=direct GOPRIVATE="github.com/Crdzbird/*"
export GIT_CONFIG_COUNT=2
export GIT_CONFIG_KEY_0="url.file:///${repo#/}.insteadOf" GIT_CONFIG_VALUE_0="https://github.com/Crdzbird/aviary"
export GIT_CONFIG_KEY_1="safe.directory" GIT_CONFIG_VALUE_1="*"

mkdir "$WORK/app"
cd "$WORK/app"
cat > main.go <<GO
package main

import (
	"encoding/hex"
	"fmt"
	"log"

	"$MODULE/aviary"
)

func main() {
	digest, err := aviary.Hash([]byte("abc"))
	if err != nil {
		log.Fatal(err)
	}
	node := aviary.NewNode(1)
	defer node.Free()
	secret, _, alice, err := node.NewAccount()
	if err != nil {
		log.Fatal(err)
	}
	if err := node.Credit(alice, 100); err != nil {
		log.Fatal(err)
	}
	if _, err := node.SubmitTransfer(secret, make([]byte, 32), 40, 0); err != nil {
		log.Fatal(err)
	}
	height, err := node.ProduceBlock(1)
	if err != nil {
		log.Fatal(err)
	}
	fmt.Println(hex.EncodeToString(digest), height, node.Balance(alice))
}
GO
# BLAKE3-256 of "abc", the height, and what is left of 100 after sending 40.
WANT="6437b3ac38465133ffb63b75273a8db548c558465d79db03fd359c6cd5bd9d85 1 60"
run() {
  local got
  go build "$@" -o "app$(go env GOEXE)" .
  got="$("./app$(go env GOEXE)" | tr -d '\r')"
  [[ "$got" == "$WANT" ]] || die "the program printed '$got'"
}

go mod init example.test/app > /dev/null 2>&1
go get "$MODULE/aviary@$(git -C "$ROOT" rev-parse HEAD)"
grep -q "$MODULE v" go.mod || die "go.mod does not require the module"
[[ -f "$(go list -m -f '{{.Dir}}' "$MODULE")/LICENSE" ]] || die "the module carries no LICENSE"
run
echo "installed and run: $(go list -m "$MODULE")"
case "$(uname -s)" in
  Darwin) libraries="$(otool -L app)" ;;
  Linux) libraries="$(ldd app)" ;;
  *) libraries="" ;;
esac
if grep -qiE 'aviary_c|cipherbird' <<< "$libraries"; then die "the program needs an engine library at run time"; fi
go mod vendor
run -mod=vendor
echo "vendored and run"
