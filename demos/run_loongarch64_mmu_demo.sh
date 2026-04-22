#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
NEMU_HOME="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
NEMU_BIN="${NEMU_BIN:-$NEMU_HOME/build/loongarch64-nemu-hybrid_dbt}"
OUT_DIR="$(mktemp -d "${TMPDIR:-/tmp}/nemu-la64-mmu.XXXXXX")"
RUN_OUT="$OUT_DIR/run.out"

cleanup() {
  rm -rf "$OUT_DIR"
}
trap cleanup EXIT

require_match() {
  local pattern="$1"
  local file="$2"
  local desc="$3"
  if ! grep -Eq "$pattern" "$file"; then
    echo "loongarch64 mmu check failed: $desc" >&2
    echo "--- captured output ---" >&2
    cat "$file" >&2
    exit 1
  fi
}

[ -x "$NEMU_BIN" ] || { echo "Missing NEMU binary: $NEMU_BIN" >&2; exit 1; }

printf '%b' \
  'csr 0\n'\
  'csr 0x180\n'\
  'csr 0 0x10\n'\
  'csr 0x180 0x9000000000000001\n'\
  'vw 4 0x9000000080003000 0x12345678\n'\
  'mr 4 0x80003000\n'\
  'vr 4 0x9000000080003000\n'\
  'q\n' | "$NEMU_BIN" >"$RUN_OUT" 2>&1

cat "$RUN_OUT"

require_match 'csr\[0\] = 0x0000000000000008' "$RUN_OUT" "reset CRMD has DA=1"
require_match 'csr\[0x180\] = 0x0000000000000000' "$RUN_OUT" "reset DMW0 disabled"
require_match 'csr\[0\] <= 0x0000000000000010' "$RUN_OUT" "CRMD switched to PG=1 DA=0"
require_match 'csr\[0x180\] <= 0x9000000000000001' "$RUN_OUT" "DMW0 configured for PLV0 VSEG=9"
require_match '0x9000000080003000 <= 0x0000000012345678' "$RUN_OUT" "virtual write completed"
require_match '0x80003000: 0x0000000012345678' "$RUN_OUT" "physical alias updated"
require_match '0x9000000080003000: 0x0000000012345678' "$RUN_OUT" "virtual read alias works"

echo
echo "LoongArch64 MMU direct-map demo: PASS"
