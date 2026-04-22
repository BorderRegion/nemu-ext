#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
CC="${RISCV_CC:-riscv64-unknown-elf-gcc}"
OBJCOPY="${RISCV_OBJCOPY:-riscv64-unknown-elf-objcopy}"
LINK_SCRIPT="$SCRIPT_DIR/link.ld"

command -v "$CC" >/dev/null 2>&1 || { echo "Missing compiler: $CC" >&2; exit 1; }
command -v "$OBJCOPY" >/dev/null 2>&1 || { echo "Missing objcopy: $OBJCOPY" >&2; exit 1; }

cd "$SCRIPT_DIR"

for demo in demo1_run demo2_serial demo3_compute demo4_interrupt; do
  echo "Building $demo..."
  "$CC" -march=rv32i -mabi=ilp32 -nostdlib -static -T "$LINK_SCRIPT" \
    -o "${demo}.elf" "${demo}.S"
  "$OBJCOPY" -O binary "${demo}.elf" "${demo}.bin"
done

echo
echo "Built demo binaries:"
ls -1 *.bin
