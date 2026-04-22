#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
NEMU_HOME="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"
BIN="${NEMU_BIN:-$NEMU_HOME/build/loongarch64-nemu-hybrid_dbt}"
OUT_DIR="$(mktemp -d "${TMPDIR:-/tmp}/nemu-la64-linux-boot.XXXXXX")"
IMG="$OUT_DIR/linux-boot-demo.bin"
DTB="$OUT_DIR/linux-boot-demo.dtb"
INITRD="$OUT_DIR/linux-boot-demo.initrd"
RUN_OUT="$OUT_DIR/run.out"
CMDLINE='console=ttyS0 root=/dev/ram0 rw'

cleanup() {
  rm -rf "$OUT_DIR"
}
trap cleanup EXIT

python3 - "$IMG" "$DTB" "$INITRD" "$CMDLINE" <<'PY'
import struct
import sys

img_path, dtb_path, initrd_path, cmdline = sys.argv[1:]

MBASE = 0x80000000
MSIZE = 0x08000000
LOAD_OFFSET = 0x00200000
LOAD_ADDR = MBASE + LOAD_OFFSET
ENTRY = LOAD_ADDR + 0x40
LINUX_PE_MAGIC = 0x818223CD
EFI_SYSTEM_TABLE_SIGNATURE = 0x5453595320494249
EFI_SIG_LO = EFI_SYSTEM_TABLE_SIGNATURE & 0xffffffff
EFI_SIG_HI = (EFI_SYSTEM_TABLE_SIGNATURE >> 32) & 0xffffffff
EFI_DESC_SIZE = 40
EFI_LOADER_DATA = 2

def align_up(value, align):
    return (value + align - 1) // align * align

def be32(x):
    return struct.pack(">I", x)

def be64(x):
    return struct.pack(">Q", x)

def le32(x):
    return struct.pack("<I", x & 0xffffffff)

def le64(x):
    return struct.pack("<Q", x & 0xffffffffffffffff)

def enc_pcaddu12i(rd, imm20):
    return (0x0E << 25) | ((imm20 & 0xFFFFF) << 5) | (rd & 0x1F)

def enc_addi_w(rd, rj, imm12):
    return (0x02 << 26) | ((imm12 & 0xFFF) << 10) | ((rj & 0x1F) << 5) | (rd & 0x1F)

def enc_ld_w(rd, rj, imm12):
    return (0x0A2 << 22) | ((imm12 & 0xFFF) << 10) | ((rj & 0x1F) << 5) | (rd & 0x1F)

def enc_ld_d(rd, rj, imm12):
    return (0x0A3 << 22) | ((imm12 & 0xFFF) << 10) | ((rj & 0x1F) << 5) | (rd & 0x1F)

def enc_ld_wu(rd, rj, imm12):
    return (0x0AA << 22) | ((imm12 & 0xFFF) << 10) | ((rj & 0x1F) << 5) | (rd & 0x1F)

def enc_add_w(rd, rj, rk):
    return ((0x20 & 0x1FFFF) << 15) | ((rk & 0x1F) << 10) | ((rj & 0x1F) << 5) | (rd & 0x1F)

def enc_add_d(rd, rj, rk):
    return ((0x21 & 0x1FFFF) << 15) | ((rk & 0x1F) << 10) | ((rj & 0x1F) << 5) | (rd & 0x1F)

def enc_sub_d(rd, rj, rk):
    return ((0x23 & 0x1FFFF) << 15) | ((rk & 0x1F) << 10) | ((rj & 0x1F) << 5) | (rd & 0x1F)

def enc_beqz(rj, off_bytes):
    off = (off_bytes >> 2) & 0x1FFFFF
    return (0x10 << 26) | ((off & 0xFFFF) << 10) | ((rj & 0x1F) << 5) | ((off >> 16) & 0x1F)

def enc_bne(rj, rd, off_bytes):
    off = (off_bytes >> 2) & 0xFFFF
    return (0x17 << 26) | ((off & 0xFFFF) << 10) | ((rj & 0x1F) << 5) | (rd & 0x1F)

def enc_break(code):
    return 0x002A0000 | (code & 0x7FFF)

def enc_st_d(rd, rj, imm12):
    return (0x0A7 << 22) | ((imm12 & 0xFFF) << 10) | ((rj & 0x1F) << 5) | (rd & 0x1F)

initrd_blob = b"INITRDBLOB"
with open(initrd_path, "wb") as f:
    f.write(initrd_blob)

def build_dtb(cmdline_str, initrd_addr, initrd_size):
    strings = bytearray()
    str_off = {}

    def add_str(s):
      if s in str_off:
        return str_off[s]
      off = len(strings)
      strings.extend(s.encode() + b"\0")
      str_off[s] = off
      return off

    struct_blk = bytearray()

    def align4(buf):
      while len(buf) % 4:
        buf.append(0)

    def begin_node(name):
      struct_blk.extend(be32(1))
      struct_blk.extend(name.encode() + b"\0")
      align4(struct_blk)

    def end_node():
      struct_blk.extend(be32(2))

    def prop(name, data):
      struct_blk.extend(be32(3))
      struct_blk.extend(be32(len(data)))
      struct_blk.extend(be32(add_str(name)))
      struct_blk.extend(data)
      align4(struct_blk)

    begin_node("")
    prop("#address-cells", be32(2))
    prop("#size-cells", be32(2))
    prop("compatible", b"nemu,loongarch64\0")

    begin_node("chosen")
    prop("bootargs", cmdline_str.encode() + b"\0")
    prop("linux,initrd-start", be32(initrd_addr))
    prop("linux,initrd-end", be32(initrd_addr + initrd_size))
    end_node()

    begin_node("memory@80000000")
    prop("device_type", b"memory\0")
    prop("reg", be32(0) + be32(MBASE) + be32(0) + be32(MSIZE))
    end_node()

    end_node()
    struct_blk.extend(be32(9))

    mem_rsvmap = be64(0) + be64(0)
    off_mem_rsvmap = 40
    off_dt_struct = off_mem_rsvmap + len(mem_rsvmap)
    off_dt_strings = off_dt_struct + len(struct_blk)
    totalsize = off_dt_strings + len(strings)

    hdr = b"".join([
      be32(0xD00DFEED),
      be32(totalsize),
      be32(off_dt_struct),
      be32(off_dt_strings),
      be32(off_mem_rsvmap),
      be32(17),
      be32(16),
      be32(0),
      be32(len(strings)),
      be32(len(struct_blk)),
    ])

    return hdr + mem_rsvmap + struct_blk + strings

dummy_dtb = build_dtb(cmdline, 0, len(initrd_blob))
dtb_size = len(dummy_dtb)
cmdline_size = len(cmdline.encode()) + 1
vendor_bytes = (len("NEMU") + 1) * 2
memmap_bytes = 40 + 2 * 40
config_tables_bytes = 3 * 24
systemtable_bytes = 120
initrd_info_bytes = 16

# Build the code first so the kernel file size is stable before computing handoff addresses.
code = []
patches = []
labels = {}

def emit(inst):
    code.append(inst)

def emit_branch(op, *args):
    patches.append((len(code), op, args))
    code.append(0)

def label(name):
    labels[name] = len(code) * 4

t0 = 12
t1 = 13
t2 = 14
t3 = 15
t4 = 16
t5 = 17
t6 = 18
t7 = 19
t8 = 20
u0 = 21
fp = 22
s0 = 23
s1 = 24
s2 = 25
s3 = 26
s4 = 27
s5 = 28
s6 = 29
s7 = 30
s8 = 31
a0 = 4
a1 = 5
a2 = 6
zero = 0

emit_branch("beqz", a0, "bad")
emit_branch("beqz", a1, "bad")
emit_branch("beqz", a2, "bad")
emit(enc_pcaddu12i(t0, 0))
emit(enc_pcaddu12i(t7, 1))
emit(enc_ld_w(t1, t0, 0))      # patched: expected a2 low32
emit(enc_add_w(t6, a2, zero))
emit_branch("bne", t6, t1, "bad")
emit(enc_ld_w(t1, t7, 0))      # systab sig lo
emit(enc_ld_w(t2, t0, 0))      # patched: sig lo
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t7, 0))      # systab sig hi
emit(enc_ld_w(t2, t0, 0))      # patched: sig hi
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t7, 0))      # nr_tables
emit(enc_ld_w(t2, t0, 0))      # patched: nr_tables expected
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t7, 0))      # config tables ptr low32
emit(enc_ld_w(t2, t0, 0))      # patched: config addr low32
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t7, 0))      # dtb table ptr low32
emit(enc_ld_w(t2, t0, 0))      # patched: dtb addr low32
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t0, 0))      # dtb magic actual
emit(enc_ld_w(t2, t0, 0))      # patched: dtb magic expected
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t7, 0))      # initrd info ptr low32
emit(enc_ld_w(t2, t0, 0))      # patched: initrd info addr low32
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t7, 0))      # initrd base low32
emit(enc_ld_w(t2, t0, 0))      # patched: initrd addr low32
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t7, 0))      # initrd first word actual
emit(enc_ld_w(t2, t0, 0))      # patched: initrd first word expected
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t7, 0))      # memmap table ptr low32
emit(enc_ld_w(t2, t0, 0))      # patched: memmap addr low32
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t7, 0))      # memmap desc_size
emit(enc_ld_w(t2, t0, 0))      # patched: desc_size expected
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_w(t1, t7, 0))      # first mem desc type
emit(enc_ld_w(t2, t0, 0))      # patched: loader_data expected
emit_branch("bne", t1, t2, "bad")
emit(enc_ld_d(t1, t0, 0))      # patched: expected system table addr
emit(enc_sub_d(t2, a2, t1))
emit_branch("bne", t2, zero, "bad")
emit(enc_st_d(a2, t0, 0))      # patched: scratch roundtrip slot
emit(enc_ld_d(t3, t0, 0))      # patched: scratch roundtrip slot
emit(enc_sub_d(t4, t3, t1))
emit_branch("bne", t4, zero, "bad")
emit(enc_ld_d(t5, a2, 0))      # systab signature actual
emit(enc_ld_d(t6, t0, 0))      # patched: expected systab signature
emit_branch("bne", t5, t6, "bad")
emit(enc_ld_d(t5, a2, 120))    # config tables ptr actual
emit(enc_ld_d(t6, t0, 0))      # patched: expected config tables ptr
emit_branch("bne", t5, t6, "bad")
emit(enc_ld_d(t7, t5, 16))     # dtb ptr actual
emit(enc_ld_d(t8, t0, 0))      # patched: expected dtb ptr
emit_branch("bne", t7, t8, "bad")
emit(enc_ld_wu(u0, t7, 0))     # dtb magic actual, zero-extended
emit(enc_ld_d(fp, t0, 0))      # patched: expected dtb magic
emit_branch("bne", u0, fp, "bad")
emit(enc_ld_d(s0, t5, 40))     # initrd info ptr actual
emit(enc_ld_d(s1, t0, 0))      # patched: expected initrd info ptr
emit_branch("bne", s0, s1, "bad")
emit(enc_ld_d(s2, s0, 0))      # initrd base actual
emit(enc_ld_d(s3, t0, 0))      # patched: expected initrd base
emit_branch("bne", s2, s3, "bad")
emit(enc_ld_d(s4, s0, 8))      # initrd end actual
emit(enc_ld_d(s5, t0, 0))      # patched: expected initrd size
emit(enc_sub_d(s6, s4, s2))
emit_branch("bne", s6, s5, "bad")
emit(enc_add_d(s7, s2, s5))
emit_branch("bne", s7, s4, "bad")
emit(enc_ld_d(s8, t5, 64))     # boot memmap ptr actual
emit(enc_ld_d(t1, t0, 0))      # patched: expected boot memmap ptr
emit_branch("bne", s8, t1, "bad")
emit(enc_addi_w(a0, zero, 0))
emit(enc_break(0))
label("bad")
emit(enc_break(1))

code_bytes = len(code) * 4
const_off = align_up(0x40 + code_bytes, 16) - 0x40

data32_count = 13
data64_count = 10
data32_off = const_off
data64_off = align_up(data32_off + data32_count * 4, 8)
kernel_size = 0x40 + data64_off + data64_count * 8
boot_cursor = LOAD_ADDR + align_up(kernel_size, 16)
cmdline_addr = align_up(boot_cursor, 16)
boot_cursor = cmdline_addr + cmdline_size
dtb_addr = align_up(boot_cursor, 16)
boot_cursor = dtb_addr + dtb_size
initrd_addr = align_up(boot_cursor, 4096)
boot_cursor = initrd_addr + len(initrd_blob)
vendor_addr = align_up(boot_cursor, 8)
boot_cursor = vendor_addr + vendor_bytes
initrd_info_addr = align_up(boot_cursor, 8)
boot_cursor = initrd_info_addr + initrd_info_bytes
memmap_addr = align_up(boot_cursor, 8)
boot_cursor = memmap_addr + memmap_bytes
config_tables_addr = align_up(boot_cursor, 8)
boot_cursor = config_tables_addr + config_tables_bytes
systemtable_addr = align_up(boot_cursor, 8)
boot_cursor = systemtable_addr + systemtable_bytes
reserved_end = align_up(boot_cursor, 4096)

dtb_blob = build_dtb(cmdline, initrd_addr, len(initrd_blob))
with open(dtb_path, "wb") as f:
    f.write(dtb_blob)
dtb_size = len(dtb_blob)

assert dtb_size == len(dummy_dtb)

t0_base = ENTRY + 3 * 4
t7_base = ENTRY + 4 * 4 + 0x1000

def rel12(from_addr, target):
    off = target - from_addr
    assert -2048 <= off <= 2047, (hex(from_addr), hex(target), off)
    return off

data_values = [
    systemtable_addr & 0xffffffff,
    EFI_SIG_LO,
    EFI_SIG_HI,
    3,
    config_tables_addr & 0xffffffff,
    dtb_addr & 0xffffffff,
    0xEDFE0DD0,
    initrd_info_addr & 0xffffffff,
    initrd_addr & 0xffffffff,
    struct.unpack("<I", initrd_blob[:4])[0],
    memmap_addr & 0xffffffff,
    EFI_DESC_SIZE,
    EFI_LOADER_DATA,
]

data_addrs = [LOAD_ADDR + data32_off + i * 4 for i in range(len(data_values))]
data64_values = [
    systemtable_addr,
    EFI_SYSTEM_TABLE_SIGNATURE,
    config_tables_addr,
    dtb_addr,
    0x00000000EDFE0DD0,
    initrd_info_addr,
    initrd_addr,
    len(initrd_blob),
    memmap_addr,
    0,
]
data64_addrs = [LOAD_ADDR + data64_off + i * 8 for i in range(len(data64_values))]
assert len(data_values) == data32_count
assert len(data64_values) == data64_count

ld_patch_targets = [
    ("t0", data_addrs[0]),            # expected a2 low32
    ("t7", systemtable_addr + 0),     # systab sig lo
    ("t0", data_addrs[1]),            # expected sig lo
    ("t7", systemtable_addr + 4),     # systab sig hi
    ("t0", data_addrs[2]),            # expected sig hi
    ("t7", systemtable_addr + 112),   # nr_tables
    ("t0", data_addrs[3]),            # expected nr_tables
    ("t7", systemtable_addr + 120),   # tables low32
    ("t0", data_addrs[4]),            # expected config low32
    ("t7", config_tables_addr + 16),  # dtb ptr low32
    ("t0", data_addrs[5]),            # expected dtb low32
    ("t0", dtb_addr),                 # actual dtb magic
    ("t0", data_addrs[6]),            # expected dtb magic
    ("t7", config_tables_addr + 40),  # initrd info ptr low32
    ("t0", data_addrs[7]),            # expected initrd info low32
    ("t7", initrd_info_addr + 0),     # initrd base low32
    ("t0", data_addrs[8]),            # expected initrd addr low32
    ("t7", initrd_addr),              # actual initrd first word
    ("t0", data_addrs[9]),            # expected initrd first word
    ("t7", config_tables_addr + 64),  # memmap ptr low32
    ("t0", data_addrs[10]),           # expected memmap low32
    ("t7", memmap_addr + 8),          # desc_size
    ("t0", data_addrs[11]),           # expected desc_size
    ("t7", memmap_addr + 40),         # first desc type
    ("t0", data_addrs[12]),           # expected loader_data
    ("t0", data64_addrs[0]),          # expected systemtable addr
    ("t0", data64_addrs[9]),          # scratch roundtrip slot
    ("t0", data64_addrs[9]),          # scratch roundtrip slot
    ("t0", data64_addrs[1]),          # expected systab signature
    ("t0", data64_addrs[2]),          # expected config tables addr
    ("t0", data64_addrs[3]),          # expected dtb addr
    ("t0", data64_addrs[4]),          # expected dtb magic
    ("t0", data64_addrs[5]),          # expected initrd info addr
    ("t0", data64_addrs[6]),          # expected initrd base
    ("t0", data64_addrs[7]),          # expected initrd size
    ("t0", data64_addrs[8]),          # expected boot memmap addr
]

ld_patch_indices = [5, 8, 9, 11, 12, 14, 15, 17, 18, 20, 21, 23, 24, 26, 27, 29, 30, 32, 33, 35, 36, 38, 39, 41, 42, 43, 46, 47, 50, 53, 56, 59, 62, 65, 68, 74]
ld_patch_kinds = ["ld.w"] * 25 + ["ld.d", "st.d", "ld.d", "ld.d", "ld.d", "ld.d", "ld.d", "ld.d", "ld.d", "ld.d", "ld.d"]

assert len(ld_patch_targets) == len(ld_patch_indices)
assert len(ld_patch_targets) == len(ld_patch_kinds)

for idx, kind, (base_name, target) in zip(ld_patch_indices, ld_patch_kinds, ld_patch_targets):
    base = t0_base if base_name == "t0" else t7_base
    rd = code[idx] & 0x1F
    rj = (code[idx] >> 5) & 0x1F
    imm = rel12(base, target)
    if kind == "ld.w":
        code[idx] = enc_ld_w(rd, rj, imm)
    elif kind == "ld.d":
        code[idx] = enc_ld_d(rd, rj, imm)
    elif kind == "st.d":
        code[idx] = enc_st_d(rd, rj, imm)
    else:
        raise ValueError(kind)

for idx, op, args in patches:
    pc = ENTRY + idx * 4
    if op == "beqz":
        (rj, target_label) = args
        code[idx] = enc_beqz(rj, labels[target_label] - idx * 4)
    elif op == "bne":
        rj, rd, target_label = args
        code[idx] = enc_bne(rj, rd, labels[target_label] - idx * 4)
    else:
        raise ValueError(op)

payload = bytearray()
payload.extend(struct.pack("<IIQQQQQQII",
    0x5A4D,
    0,
    ENTRY,
    kernel_size,
    LOAD_OFFSET,
    0,
    0,
    0,
    LINUX_PE_MAGIC,
    0x40,
))
for inst in code:
    payload.extend(struct.pack("<I", inst))
while len(payload) < 0x40 + data32_off:
    payload.append(0)
for value in data_values:
    payload.extend(le32(value))
while len(payload) < 0x40 + data64_off:
    payload.append(0)
for value in data64_values:
    payload.extend(le64(value))

assert len(payload) == kernel_size

with open(img_path, "wb") as f:
    f.write(payload)
PY

printf 'c\nq\n' | "$BIN" --linux --append="$CMDLINE" --dtb="$DTB" --initrd="$INITRD" "$IMG" >"$RUN_OUT" 2>&1
cat "$RUN_OUT"

grep -q 'Linux/LoongArch image loaded:' "$RUN_OUT"
grep -q 'efi_boot=1' "$RUN_OUT"
grep -Eq 'systemtable=0x[0-9a-fA-F]+' "$RUN_OUT"
grep -Eq 'dtb=0x[0-9a-fA-F]+' "$RUN_OUT"
grep -Eq 'initrd=0x[0-9a-fA-F]+' "$RUN_OUT"
grep -q 'HIT GOOD TRAP' "$RUN_OUT"

echo "LoongArch64 Linux boot shim demo: PASS"
