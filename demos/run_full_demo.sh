#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
NEMU_HOME="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
NEMU_BIN="$NEMU_HOME/build/riscv32-nemu-interpreter"
DEMO_BIN="$SCRIPT_DIR/full_demo.bin"

[ -x "$NEMU_BIN" ] || { echo "Missing NEMU binary: $NEMU_BIN" >&2; exit 1; }
[ -f "$DEMO_BIN" ] || "$SCRIPT_DIR/build_demo.sh"

printf 'c\nq\n' | "$NEMU_BIN" "$DEMO_BIN"
