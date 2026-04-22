#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
NEMU_HOME="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
NEMU_BIN="$NEMU_HOME/build/riscv32-nemu-interpreter"

[ -x "$NEMU_BIN" ] || { echo "Missing NEMU binary: $NEMU_BIN" >&2; exit 1; }

printf '%b' \
  'mw 1 0xa00003f9 1\n'\
  'mw 4 0x0c000004 1\n'\
  'mw 4 0x0c002000 2\n'\
  'mw 4 0x0c200000 0\n'\
  'serial abc\n'\
  'mr 1 0xa00003fd\n'\
  'mr 4 0x0c200004\n'\
  'mr 1 0xa00003f8\n'\
  'mw 4 0x0c200004 1\n'\
  'mr 4 0x0c200004\n'\
  'mr 1 0xa00003f8\n'\
  'mw 4 0x0c200004 1\n'\
  'mr 4 0x0c200004\n'\
  'mr 1 0xa00003f8\n'\
  'q\n' | "$NEMU_BIN"
