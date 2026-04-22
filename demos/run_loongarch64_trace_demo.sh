#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
NEMU_HOME="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
BIN="$NEMU_HOME/build/loongarch64-nemu-hybrid_dbt"

if [ ! -x "$BIN" ]; then
  echo "Missing binary: $BIN" >&2
  echo "Build it first with: make -C $NEMU_HOME -j\${NPROC:-4}" >&2
  exit 1
fi

printf 'c\nengine\ntrace 0x8000000c\ntrace 0x80000018\ntb 0x8000000c\ntb 0x80000018\nq\n' | "$BIN"
