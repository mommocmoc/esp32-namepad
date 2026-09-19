#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

DATA_DIR="${ROOT_DIR}/data"
SRC="${DATA_DIR}/index.html"
DST="${DATA_DIR}/index.html.gz"

if [ ! -f "$SRC" ]; then
  echo "Error: $SRC not found"
  exit 1
fi

gzip -c -9 "$SRC" > "$DST"
ORIG_SIZE=$(wc -c < "$SRC" | tr -d ' ')
GZ_SIZE=$(wc -c < "$DST" | tr -d ' ')

echo "Packed: $SRC ($ORIG_SIZE bytes) -> $DST ($GZ_SIZE bytes)"
