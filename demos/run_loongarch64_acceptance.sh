#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
NEMU_HOME="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
BIN="$NEMU_HOME/build/loongarch64-nemu-hybrid_dbt"
OUT_DIR="$(mktemp -d "${TMPDIR:-/tmp}/nemu-la64-acceptance.XXXXXX")"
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
    echo "acceptance check failed: $desc" >&2
    echo "--- captured output ---" >&2
    cat "$file" >&2
    exit 1
  fi
}

echo "== Build loongarch64 hybrid DBT =="
rm -rf "$NEMU_HOME/build"
make -C "$NEMU_HOME" loongarch64-hybrid_defconfig >/dev/null
make -C "$NEMU_HOME" -j"${NPROC:-4}" >/dev/null

[ -x "$BIN" ] || { echo "Missing binary: $BIN" >&2; exit 1; }

echo
echo "== Run built-in LoongArch64 smoke workload =="
printf 'c\nengine\ntrace 0x8000000c\ntb 0x80000018\nmr 4 0x80000128\nmr 4 0x8000012c\nq\n' | "$BIN" >"$RUN_OUT" 2>&1
cat "$RUN_OUT"

require_match 'HIT GOOD TRAP' "$RUN_OUT" "good trap"
require_match 'engine: hybrid_dbt' "$RUN_OUT" "engine stats"
require_match 'compiled_trace_count=[1-9][0-9]*' "$RUN_OUT" "compiled trace count"
require_match 'compiled_trace_execs=[1-9][0-9]*' "$RUN_OUT" "compiled trace execution"
require_match 'compiled_trace_flushes=[1-9][0-9]*' "$RUN_OUT" "compiled trace flush accounting"
require_match 'trace 0x000000008000000c: .*compiled=yes' "$RUN_OUT" "compiled trace dump"
require_match 'host_slots=[1-9][0-9]*' "$RUN_OUT" "host slot mapping"
require_match 'trace 0x000000008000000c: .*flush_all=no .*live_out_slots=0x[1-9a-fA-F][0-9a-fA-F]*' "$RUN_OUT" "selective live-out flush policy"
require_match 'tb 0x0000000080000018: .*preferred_trace=0x000000008000000c .*preferred_entry=1' "$RUN_OUT" "non-head trace binding"
require_match '0x(00000000)?80000128: 0x0*1' "$RUN_OUT" "interrupt handler flag"
require_match '0x(00000000)?8000012c: 0x0*1' "$RUN_OUT" "syscall handler flag"

echo
echo "== Run Linux-oriented virtio-blk peripheral smoke test =="
NEMU_BIN="$BIN" "$SCRIPT_DIR/run_loongarch64_virtio_blk_demo.sh"

echo
echo "== Run LoongArch64 MMU direct-map smoke test =="
NEMU_BIN="$BIN" "$SCRIPT_DIR/run_loongarch64_mmu_demo.sh"

echo
echo "== Run Linux/LoongArch boot-shim smoke test =="
NEMU_BIN="$BIN" "$SCRIPT_DIR/run_loongarch64_linux_boot_demo.sh"

echo
echo "== Run interpreter-backed self-difftest =="
"$SCRIPT_DIR/run_loongarch64_self_difftest.sh"

echo
echo "LoongArch64 hybrid acceptance: PASS"
