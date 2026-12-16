#!/usr/bin/env bash
# The Linux and Windows engines the packages carry: shared libraries for
# aviary_dart, npm and the JVM jar, static archives for the Go module. None is
# built by hand. desktop_engines.run names the Desktop engines workflow run
# that built, tested and attested them, desktop_engines.sha256 their content.
#
#   desktop_engines.sh pin <run-id>   download the run's engines, refuse any
#                                     without an attestation, put them in the
#                                     packages and record them here
#   desktop_engines.sh check          fail unless every copy in the repository
#                                     is the recorded one (no network)
# pin requires gh with access to the repository; run artifacts live 90 days.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
REPO="${GITHUB_REPOSITORY:-Crdzbird/aviary}"
PINS="$ROOT/scripts/release/desktop_engines.sha256"
RUNFILE="$ROOT/scripts/release/desktop_engines.run"
GO=bridge/bindings/go/aviary
DART=bridge/bindings/dart/native
NODE=bridge/bindings/aviary-node/prebuilds
# artifact, file in it, the copies of it in the repository
ENGINES=(
  "engine-linux-x64 libaviary_c-linux-x64.so $DART/linux-x64/libaviary_c.so $NODE/linux-x64/libaviary_c.so"
  "engine-linux-x64 libaviary_c_linux_amd64.a $GO/libaviary_c_linux_amd64.a"
  "engine-linux-arm64 libaviary_c-linux-arm64.so $DART/linux-arm64/libaviary_c.so $NODE/linux-arm64/libaviary_c.so"
  "engine-linux-arm64 libaviary_c_linux_arm64.a $GO/libaviary_c_linux_arm64.a"
  "engine-windows-x64 aviary_c-windows-x64.dll $DART/windows-x64/aviary_c.dll $NODE/win32-x64/aviary_c.dll"
  "engine-windows-x64 libaviary_c_windows_amd64.a $GO/libaviary_c_windows_amd64.a"
)

die() { echo "ERROR: $*" >&2; exit 1; }
sha256() { if command -v sha256sum > /dev/null 2>&1; then sha256sum; else shasum -a 256; fi < "$1" | cut -d' ' -f1; }

pin() {
  local run="$1" work entry artifact file copies copy
  work="$(mktemp -d)"
  trap 'rm -rf "$work"' EXIT
  for artifact in engine-linux-x64 engine-linux-arm64 engine-windows-x64; do
    gh run download "$run" --repo "$REPO" --name "$artifact" --dir "$work/$artifact" \
      || die "run $run has no artifact $artifact (expired or never built)"
  done
  {
    echo "# The SHA-256 of the Linux and Windows engines in the packages, written by"
    echo "# desktop_engines.sh pin from Desktop engines run $run."
  } > "$work/pins"
  for entry in "${ENGINES[@]}"; do
    read -r artifact file copies <<< "$entry"
    gh attestation verify "$work/$artifact/$file" --repo "$REPO" > /dev/null \
      || die "$file from run $run carries no attestation from $REPO"
    printf '%s  %s\n' "$(sha256 "$work/$artifact/$file")" "$file" >> "$work/pins"
    for copy in $copies; do
      mkdir -p "$ROOT/$(dirname "$copy")"
      cp "$work/$artifact/$file" "$ROOT/$copy"
    done
    echo "attested and placed: $file"
  done
  cp "$work/pins" "$PINS"
  echo "$run" > "$RUNFILE"
}

check() {
  local entry file copies copy want status=0
  for entry in "${ENGINES[@]}"; do
    read -r _ file copies <<< "$entry"
    want="$(awk -v f="$file" '$2 == f {print $1}' "$PINS")"
    for copy in $copies; do
      if [[ -n "$want" && -f "$ROOT/$copy" && "$(sha256 "$ROOT/$copy")" == "$want" ]]; then
        echo "ok: $copy"
      else
        echo "ERROR: $copy is not the pinned $file"
        status=1
      fi
    done
  done
  return "$status"
}

case "${1:-}" in
  pin) pin "${2:?usage: desktop_engines.sh pin <run-id>}"; check ;;
  check) check ;;
  *) die "usage: desktop_engines.sh pin <run-id> | check" ;;
esac
