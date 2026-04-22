#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
CC="${RISCV_CC:-riscv64-unknown-elf-gcc}"
OBJCOPY="${RISCV_OBJCOPY:-riscv64-unknown-elf-objcopy}"
OBJDUMP="${RISCV_OBJDUMP:-riscv64-unknown-elf-objdump}"

command -v "$CC" >/dev/null 2>&1 || { echo "Missing compiler: $CC" >&2; exit 1; }
command -v "$OBJCOPY" >/dev/null 2>&1 || { echo "Missing objcopy: $OBJCOPY" >&2; exit 1; }

cd "$SCRIPT_DIR"

echo "Building full_demo..."
"$CC" -march=rv32i -mabi=ilp32 -nostdlib -static -T link.ld -o full_demo.elf full_demo.S
"$OBJCOPY" -O binary full_demo.elf full_demo.bin

echo
echo "Built full_demo.bin"
if command -v "$OBJDUMP" >/dev/null 2>&1; then
  echo
  "$OBJDUMP" -d full_demo.elf | head -20
fi
