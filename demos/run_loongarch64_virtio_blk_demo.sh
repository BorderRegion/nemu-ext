#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
NEMU_HOME="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
NEMU_BIN="${NEMU_BIN:-$NEMU_HOME/build/loongarch64-nemu-hybrid_dbt}"
OUT_DIR="$(mktemp -d "${TMPDIR:-/tmp}/nemu-la64-virtio.XXXXXX")"
IMG="$OUT_DIR/virtio.img"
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
    echo "virtio-blk check failed: $desc" >&2
    echo "--- captured output ---" >&2
    cat "$file" >&2
    exit 1
  fi
}

[ -x "$NEMU_BIN" ] || { echo "Missing NEMU binary: $NEMU_BIN" >&2; exit 1; }

truncate -s 1M "$IMG"
printf 'LINUXBLKDEMO1234' | dd of="$IMG" bs=1 seek=0 conv=notrunc status=none

printf '%b' \
  'mr 4 0xa0001000\n'\
  'mr 4 0xa0001004\n'\
  'mr 4 0xa0001008\n'\
  'mr 8 0xa0001100\n'\
  'mr 4 0xa0001114\n'\
  'mw 4 0x0c00000c 1\n'\
  'mw 4 0x0c002000 8\n'\
  'mw 4 0x0c200000 0\n'\
  'mw 4 0xa0001070 0\n'\
  'mw 4 0xa0001030 0\n'\
  'mw 4 0xa0001038 8\n'\
  'mw 4 0xa0001080 0x80002000\n'\
  'mw 4 0xa0001084 0\n'\
  'mw 4 0xa0001090 0x80002100\n'\
  'mw 4 0xa0001094 0\n'\
  'mw 4 0xa00010a0 0x80002200\n'\
  'mw 4 0xa00010a4 0\n'\
  'mw 4 0xa0001044 1\n'\
  'mw 4 0xa0001070 4\n'\
  'mw 4 0x80002300 0\n'\
  'mw 4 0x80002304 0\n'\
  'mw 8 0x80002308 0\n'\
  'mw 8 0x80002000 0x80002300\n'\
  'mw 4 0x80002008 16\n'\
  'mw 2 0x8000200c 1\n'\
  'mw 2 0x8000200e 1\n'\
  'mw 8 0x80002010 0x80002400\n'\
  'mw 4 0x80002018 512\n'\
  'mw 2 0x8000201c 3\n'\
  'mw 2 0x8000201e 2\n'\
  'mw 8 0x80002020 0x80002500\n'\
  'mw 4 0x80002028 1\n'\
  'mw 2 0x8000202c 2\n'\
  'mw 2 0x8000202e 0\n'\
  'mw 2 0x80002100 0\n'\
  'mw 2 0x80002102 1\n'\
  'mw 2 0x80002104 0\n'\
  'mw 2 0x80002200 0\n'\
  'mw 2 0x80002202 0\n'\
  'mw 1 0x80002500 0xff\n'\
  'mw 4 0xa0001050 0\n'\
  'mr 4 0xa0001060\n'\
  'mr 4 0x0c001000\n'\
  'mr 4 0x0c200004\n'\
  'mr 1 0x80002500\n'\
  'x 4 0x80002400\n'\
  'mr 2 0x80002202\n'\
  'mr 4 0x80002204\n'\
  'mr 4 0x80002208\n'\
  'mw 4 0x0c200004 3\n'\
  'mw 4 0xa0001064 1\n'\
  'mr 4 0xa0001060\n'\
  'q\n' | NEMU_DISK_IMG="$IMG" "$NEMU_BIN" >"$RUN_OUT" 2>&1

cat "$RUN_OUT"

require_match '0xa0001000: 0x0000000074726976' "$RUN_OUT" "virtio magic value"
require_match '0xa0001004: 0x0000000000000002' "$RUN_OUT" "virtio version"
require_match '0xa0001008: 0x0000000000000002' "$RUN_OUT" "virtio block device id"
require_match '0xa0001100: 0x0000000000000800' "$RUN_OUT" "virtio block capacity"
require_match '0xa0001114: 0x0000000000000200' "$RUN_OUT" "virtio block size"
require_match '0xa0001060: 0x0000000000000001' "$RUN_OUT" "virtio interrupt status set"
require_match '0x0c001000: 0x0000000000000008' "$RUN_OUT" "PLIC pending bit for virtio-blk"
require_match '0x0c200004: 0x0000000000000003' "$RUN_OUT" "PLIC claim returns virtio irq"
require_match '0x80002500: 0x0000000000000000' "$RUN_OUT" "virtio status byte OK"
require_match '0x80002400: 0x00000000554e494c' "$RUN_OUT" "DMA payload word 0"
require_match '0x80002404: 0x000000004b4c4258' "$RUN_OUT" "DMA payload word 1"
require_match '0x80002408: 0x000000004f4d4544' "$RUN_OUT" "DMA payload word 2"
require_match '0x8000240c: 0x0000000034333231' "$RUN_OUT" "DMA payload word 3"
require_match '0x80002202: 0x0000000000000001' "$RUN_OUT" "used ring index advanced"
require_match '0x80002204: 0x0000000000000000' "$RUN_OUT" "used ring head id"
require_match '0x80002208: 0x0000000000000200' "$RUN_OUT" "used ring reported length"
require_match '0xa0001060: 0x0000000000000000' "$RUN_OUT" "virtio interrupt acked"

echo
echo "LoongArch64 virtio-blk demo: PASS"
