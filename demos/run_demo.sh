#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
NEMU_HOME="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
NEMU_BIN="$NEMU_HOME/build/riscv32-nemu-interpreter"

[ -x "$NEMU_BIN" ] || { echo "Missing NEMU binary: $NEMU_BIN" >&2; exit 1; }

run_demo() {
  local name="$1"
  local image="$2"
  local input="$3"

  echo
  echo "== $name =="
  printf '%b' "$input" | "$NEMU_BIN" "$SCRIPT_DIR/$image"
}

run_demo "Demo 1: basic execution" "demo1_run.bin" "c\nq\n"
run_demo "Demo 2: serial output" "demo2_serial.bin" "c\nq\n"
run_demo "Demo 3: compute and register dump" "demo3_compute.bin" "c\ninfo r\nq\n"
run_demo "Demo 4: exception handling" "demo4_interrupt.bin" "si 6\ninfo r\nq\n"
