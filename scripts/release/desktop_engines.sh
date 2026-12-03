#!/usr/bin/env bash
# The Linux and Windows engines aviary_dart pins. They are never committed:
# bridge/bindings/dart/native/desktop_engines.sha256 pins their SHA-256 and
# desktop_engines.run names the Desktop engines workflow run that built,
# tested and attested them.
#
#   desktop_engines.sh pin <run-id>   record the run and the SHA-256 of its
#                                     attested engines (before a release)
#   desktop_engines.sh stage <dir>    download the pinned run's engines into
#                                     <dir> under their asset names and refuse
#                                     any that is not attested or not pinned
#                                     (the release job, and packaging)
# Requires gh with access to the repository. Run artifacts live 90 days: pin
# and release within that window.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
REPO="${GITHUB_REPOSITORY:-Crdzbird/aviary}"
NATIVE="$ROOT/bridge/bindings/dart/native"
PINS="$NATIVE/desktop_engines.sha256"
RUNFILE="$NATIVE/desktop_engines.run"
ARTIFACTS=(engine-linux-x64 engine-linux-arm64 engine-windows-x64)
ASSETS=(libaviary_c-linux-x64.so libaviary_c-linux-arm64.so aviary_c-windows-x64.dll)

die() { echo "ERROR: $*" >&2; exit 1; }
sha256() { if command -v sha256sum > /dev/null 2>&1; then sha256sum; else shasum -a 256; fi < "$1" | cut -d' ' -f1; }

fetch() {
  local run="$1" dir="$2" work i
  work="$(mktemp -d)"
  mkdir -p "$dir"
  for i in "${!ARTIFACTS[@]}"; do
    gh run download "$run" --repo "$REPO" --name "${ARTIFACTS[$i]}" --dir "$work/${ARTIFACTS[$i]}" \
      || die "run $run has no artifact ${ARTIFACTS[$i]} (expired or never built)"
    cp "$work/${ARTIFACTS[$i]}/${ASSETS[$i]}" "$dir/${ASSETS[$i]}"
    gh attestation verify "$dir/${ASSETS[$i]}" --repo "$REPO" > /dev/null \
      || die "${ASSETS[$i]} from run $run carries no attestation from $REPO"
    echo "attested  ${ASSETS[$i]} (run $run)"
  done
  rm -rf "$work"
}

case "${1:-}" in
  pin)
    run="${2:?usage: desktop_engines.sh pin <run-id>}"
    work="$(mktemp -d)"
    fetch "$run" "$work"
    {
      echo "# The SHA-256 of each Linux and Windows engine this version accepts, in"
      echo "# sha256sum format, written by scripts/release/desktop_engines.sh pin from"
      echo "# Desktop engines run $run."
      for asset in "${ASSETS[@]}"; do printf '%s  %s\n' "$(sha256 "$work/$asset")" "$asset"; done
    } > "$PINS.new"
    mv "$PINS.new" "$PINS"
    echo "$run" > "$RUNFILE"
    rm -rf "$work"
    cat "$PINS"
    ;;
  stage)
    dir="${2:?usage: desktop_engines.sh stage <dir>}"
    [[ -f "$RUNFILE" ]] || die "no pinned engines: run desktop_engines.sh pin <run-id> first"
    fetch "$(tr -d '[:space:]' < "$RUNFILE")" "$dir"
    for asset in "${ASSETS[@]}"; do
      want="$(awk -v a="$asset" '$2 == a {print $1}' "$PINS")"
      have="$(sha256 "$dir/$asset")"
      [[ -n "$want" && "$have" == "$want" ]] || die "$asset is $have, but the package pins ${want:-nothing}"
      echo "pinned    $asset $have"
    done
    ;;
  *)
    die "usage: desktop_engines.sh pin <run-id> | stage <dir>"
    ;;
esac
