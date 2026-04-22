#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
NEMU_HOME="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
TMP_ROOT="$(mktemp -d "${TMPDIR:-/tmp}/nemu-la64-difftest.XXXXXX")"
REF_ROOT="$TMP_ROOT/ref"
DUT_ROOT="$TMP_ROOT/dut"

cleanup() {
  rm -rf "$TMP_ROOT"
}
trap cleanup EXIT

echo "Using temporary build roots under $TMP_ROOT"

cp -a "$NEMU_HOME" "$REF_ROOT"
cp -a "$NEMU_HOME" "$DUT_ROOT"
rm -rf "$REF_ROOT/build" "$DUT_ROOT/build"

echo
echo "== Build reference (.so, interpreter) =="
make -C "$REF_ROOT" loongarch64-ref-so_defconfig
make -C "$REF_ROOT" -j"${NPROC:-4}"
REF_SO="$REF_ROOT/build/loongarch64-nemu-interpreter-so"
[ -f "$REF_SO" ] || { echo "Missing reference shared object: $REF_SO" >&2; exit 1; }

echo
echo "== Build DUT (native, hybrid_dbt + difftest) =="
make -C "$DUT_ROOT" loongarch64-hybrid-difftest_defconfig
make -C "$DUT_ROOT" -j"${NPROC:-4}"
DUT_BIN="$DUT_ROOT/build/loongarch64-nemu-hybrid_dbt"
[ -x "$DUT_BIN" ] || { echo "Missing DUT binary: $DUT_BIN" >&2; exit 1; }

echo
echo "== Run hybrid DBT against interpreter reference =="
"$DUT_BIN" -b -d "$REF_SO"
