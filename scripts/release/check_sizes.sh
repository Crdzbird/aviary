#!/usr/bin/env bash
# Fails when an engine is larger than scripts/release/engine_budgets.txt allows.
# Usage: check_sizes.sh          every engine in the repository
#        check_sizes.sh <file>   one desktop engine, by its asset name
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ONLY="${1:-}"
status=0
checked=0
while read -r budget name; do
  name="${name%$'\r'}"
  [[ -n "$budget" && "$budget" != \#* ]] || continue
  if [[ -n "$ONLY" ]]; then
    [[ "$name" == "$(basename "$ONLY")" ]] || continue
    file="$ONLY"
  else
    [[ "$name" == */* ]] || continue
    file="$ROOT/$name"
  fi
  [[ -f "$file" ]] || { echo "ERROR: $file does not exist"; status=1; continue; }
  size="$(wc -c < "$file" | tr -d ' ')"
  checked=$((checked + 1))
  if (( size > budget )); then
    echo "ERROR: $name takes $size bytes, its budget is $budget"
    status=1
  else
    echo "ok: $name $size of $budget bytes"
  fi
done < "$ROOT/scripts/release/engine_budgets.txt"
(( checked > 0 )) || { echo "ERROR: no budget for ${ONLY:-the repository}"; exit 1; }
exit "$status"
