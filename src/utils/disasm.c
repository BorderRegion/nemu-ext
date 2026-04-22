/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <dlfcn.h>
#include <capstone/capstone.h>
#include <common.h>

#if defined(__APPLE__)
#define CS_LIB_SUFFIX "5.dylib"
#elif defined(__linux__)
#define CS_LIB_SUFFIX "so.5"
#else
#error "Unsupported platform"
#endif

static size_t (*cs_disasm_dl)(csh handle, const uint8_t *code,
    size_t code_size, uint64_t address, size_t count, cs_insn **insn);
static void (*cs_free_dl)(cs_insn *insn, size_t count);

static csh handle;
static bool disasm_ready = false;

#ifdef CS_ARCH_LOONGARCH
#define CAPSTONE_ARCH_LOONGARCH CS_ARCH_LOONGARCH
#else
#define CAPSTONE_ARCH_LOONGARCH ((cs_arch)-1)
#endif

#ifdef CS_MODE_LOONGARCH32
#define CAPSTONE_MODE_LOONGARCH32 CS_MODE_LOONGARCH32
#else
#define CAPSTONE_MODE_LOONGARCH32 ((cs_mode)-1)
#endif

#ifdef CS_MODE_LOONGARCH64
#define CAPSTONE_MODE_LOONGARCH64 CS_MODE_LOONGARCH64
#else
#define CAPSTONE_MODE_LOONGARCH64 ((cs_mode)-1)
#endif

#if defined(CONFIG_ISA_loongarch64)
static const char *la64_reg_name(int idx) {
  static const char *regs[] = {
    "$0", "ra", "tp", "sp", "a0", "a1", "a2", "a3",
    "a4", "a5", "a6", "a7", "t0", "t1", "t2", "t3",
    "t4", "t5", "t6", "t7", "t8", "u0", "fp", "s0",
    "s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8"
  };
  return (idx >= 0 && idx < ARRLEN(regs)) ? regs[idx] : "r?";
}

static const char *la64_csr_name(int idx) {
  switch (idx) {
    case 0x0: return "crmd";
    case 0x1: return "prmd";
    case 0x4: return "ecfg";
    case 0x5: return "estat";
    case 0x6: return "era";
    case 0x7: return "badv";
    case 0x0c: return "eentry";
    case 0x44: return "ticlr";
    case 0x88: return "tlbrentry";
    case 0x180: return "dmw0";
    case 0x181: return "dmw1";
    case 0x182: return "dmw2";
    case 0x183: return "dmw3";
    default: return NULL;
  }
}

static bool disassemble_loongarch64_fallback(char *str, int size, uint32_t inst) {
  uint32_t top10 = BITS(inst, 31, 22);
  uint32_t top7 = BITS(inst, 31, 25);
  uint32_t top6 = BITS(inst, 31, 26);
  uint32_t top17 = BITS(inst, 31, 15);
  int rd = BITS(inst, 4, 0);
  int rj = BITS(inst, 9, 5);
  int rk = BITS(inst, 14, 10);
  sword_t imm12 = SEXT(BITS(inst, 21, 10), 12);
  sword_t imm16 = SEXT(BITS(inst, 25, 10), 16) << 2;
  sword_t imm21 = SEXT(BITS(inst, 25, 10) | (BITS(inst, 4, 0) << 16), 21) << 2;
  sword_t imm26 = SEXT(BITS(inst, 25, 10) | (BITS(inst, 9, 0) << 16), 26) << 2;
  sword_t imm20 = SEXT(BITS(inst, 24, 5), 20);
  uint32_t csr_num = BITS(inst, 23, 10);
  const char *csr_name = la64_csr_name((int)csr_num);

  if ((inst & 0xff000000u) == 0x04000000u) {
    if (rj == 0) {
      if (csr_name != NULL) snprintf(str, size, "csrrd\t%s, %s", la64_reg_name(rd), csr_name);
      else snprintf(str, size, "csrrd\t%s, 0x%x", la64_reg_name(rd), csr_num);
      return true;
    }
    if (rj == 1) {
      if (csr_name != NULL) snprintf(str, size, "csrwr\t%s, %s", la64_reg_name(rd), csr_name);
      else snprintf(str, size, "csrwr\t%s, 0x%x", la64_reg_name(rd), csr_num);
      return true;
    }
    if (csr_name != NULL) snprintf(str, size, "csrxchg\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), csr_name);
    else snprintf(str, size, "csrxchg\t%s, %s, 0x%x", la64_reg_name(rd), la64_reg_name(rj), csr_num);
    return true;
  }
  if (inst == 0x06483800u) {
    snprintf(str, size, "ertn");
    return true;
  }
  if ((inst & 0xffff8000u) == 0x002a0000u) {
    snprintf(str, size, "break\t0x%x", (unsigned int)BITS(inst, 14, 0));
    return true;
  }
  if ((inst & 0xffff8000u) == 0x002b0000u) {
    snprintf(str, size, "syscall\t0x%x", (unsigned int)BITS(inst, 14, 0));
    return true;
  }

  switch (top17) {
    case 0x20:
      snprintf(str, size, "add.w\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x21:
      snprintf(str, size, "add.d\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x22:
      snprintf(str, size, "sub.w\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x23:
      snprintf(str, size, "sub.d\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x24:
      snprintf(str, size, "slt\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x25:
      snprintf(str, size, "sltu\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x29:
      snprintf(str, size, "and\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x2a:
      snprintf(str, size, "or\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x2b:
      snprintf(str, size, "xor\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x2e:
      snprintf(str, size, "sll.w\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x2f:
      snprintf(str, size, "srl.w\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    case 0x30:
      snprintf(str, size, "sra.w\t%s, %s, %s", la64_reg_name(rd), la64_reg_name(rj), la64_reg_name(rk));
      return true;
    default:
      break;
  }
  if (top6 == 0x02) {
    snprintf(str, size, "addi.w\t%s, %s, %d", la64_reg_name(rd), la64_reg_name(rj), (int)imm12);
    return true;
  }
  if (top6 == 0x0b) {
    snprintf(str, size, "addi.d\t%s, %s, %d", la64_reg_name(rd), la64_reg_name(rj), (int)imm12);
    return true;
  }
  if (top7 == 0x0e) {
    snprintf(str, size, "pcaddu12i\t%s, %d", la64_reg_name(rd), (int)imm20);
    return true;
  }
  if (top10 == 0x0a2) {
    snprintf(str, size, "ld.w\t%s, %d(%s)", la64_reg_name(rd), (int)imm12, la64_reg_name(rj));
    return true;
  }
  if (top10 == 0x0a3) {
    snprintf(str, size, "ld.d\t%s, %d(%s)", la64_reg_name(rd), (int)imm12, la64_reg_name(rj));
    return true;
  }
  if (top10 == 0x0a6) {
    snprintf(str, size, "st.w\t%s, %d(%s)", la64_reg_name(rd), (int)imm12, la64_reg_name(rj));
    return true;
  }
  if (top10 == 0x0a7) {
    snprintf(str, size, "st.d\t%s, %d(%s)", la64_reg_name(rd), (int)imm12, la64_reg_name(rj));
    return true;
  }
  if (top10 == 0x0aa) {
    snprintf(str, size, "ld.wu\t%s, %d(%s)", la64_reg_name(rd), (int)imm12, la64_reg_name(rj));
    return true;
  }
  if (top6 == 0x10) {
    snprintf(str, size, "beqz\t%s, %d", la64_reg_name(rj), (int)imm21);
    return true;
  }
  if (top6 == 0x11) {
    snprintf(str, size, "bnez\t%s, %d", la64_reg_name(rj), (int)imm21);
    return true;
  }
  if (top6 == 0x13) {
    snprintf(str, size, "jirl\t%s, %s, %d", la64_reg_name(rd), la64_reg_name(rj), (int)imm16);
    return true;
  }
  if (top6 == 0x14) {
    snprintf(str, size, "b\t%d", (int)imm26);
    return true;
  }
  if (top6 == 0x15) {
    snprintf(str, size, "bl\t%d", (int)imm26);
    return true;
  }
  if (top6 == 0x16) {
    snprintf(str, size, "beq\t%s, %s, %d", la64_reg_name(rj), la64_reg_name(rd), (int)imm16);
    return true;
  }
  if (top6 == 0x17) {
    snprintf(str, size, "bne\t%s, %s, %d", la64_reg_name(rj), la64_reg_name(rd), (int)imm16);
    return true;
  }
  if (top6 == 0x18) {
    snprintf(str, size, "blt\t%s, %s, %d", la64_reg_name(rj), la64_reg_name(rd), (int)imm16);
    return true;
  }
  if (top6 == 0x19) {
    snprintf(str, size, "bge\t%s, %s, %d", la64_reg_name(rj), la64_reg_name(rd), (int)imm16);
    return true;
  }
  if (top6 == 0x1a) {
    snprintf(str, size, "bltu\t%s, %s, %d", la64_reg_name(rj), la64_reg_name(rd), (int)imm16);
    return true;
  }
  if (top6 == 0x1b) {
    snprintf(str, size, "bgeu\t%s, %s, %d", la64_reg_name(rj), la64_reg_name(rd), (int)imm16);
    return true;
  }
  return false;
}
#endif

void init_disasm() {
  void *dl_handle;
  dl_handle = dlopen("tools/capstone/repo/libcapstone." CS_LIB_SUFFIX, RTLD_LAZY);
  if (dl_handle == NULL) {
    dl_handle = dlopen(NEMU_HOME "/tools/capstone/repo/libcapstone." CS_LIB_SUFFIX, RTLD_LAZY);
  }
  assert(dl_handle);

  cs_err (*cs_open_dl)(cs_arch arch, cs_mode mode, csh *handle) = NULL;
  cs_open_dl = dlsym(dl_handle, "cs_open");
  assert(cs_open_dl);

  cs_disasm_dl = dlsym(dl_handle, "cs_disasm");
  assert(cs_disasm_dl);

  cs_free_dl = dlsym(dl_handle, "cs_free");
  assert(cs_free_dl);

  cs_arch arch = MUXDEF(CONFIG_ISA_x86,      CS_ARCH_X86,
                   MUXDEF(CONFIG_ISA_mips32, CS_ARCH_MIPS,
                   MUXDEF(CONFIG_ISA_riscv,  CS_ARCH_RISCV,
                   MUXDEF(CONFIG_ISA_loongarch64,  CAPSTONE_ARCH_LOONGARCH,
                   MUXDEF(CONFIG_ISA_loongarch32r, CAPSTONE_ARCH_LOONGARCH, -1)))));
  cs_mode mode = MUXDEF(CONFIG_ISA_x86,      CS_MODE_32,
                   MUXDEF(CONFIG_ISA_mips32, CS_MODE_MIPS32,
                   MUXDEF(CONFIG_ISA_riscv,  MUXDEF(CONFIG_ISA64, CS_MODE_RISCV64, CS_MODE_RISCV32) | CS_MODE_RISCVC,
                   MUXDEF(CONFIG_ISA_loongarch64, CAPSTONE_MODE_LOONGARCH64,
                   MUXDEF(CONFIG_ISA_loongarch32r, CAPSTONE_MODE_LOONGARCH32, -1)))));
  if (arch == (cs_arch)-1 || mode == (cs_mode)-1) {
    return;
  }

	int ret = cs_open_dl(arch, mode, &handle);
  if (ret != CS_ERR_OK) {
    return;
  }
  disasm_ready = true;

#ifdef CONFIG_ISA_x86
  cs_err (*cs_option_dl)(csh handle, cs_opt_type type, size_t value) = NULL;
  cs_option_dl = dlsym(dl_handle, "cs_option");
  assert(cs_option_dl);

  ret = cs_option_dl(handle, CS_OPT_SYNTAX, CS_OPT_SYNTAX_ATT);
  assert(ret == CS_ERR_OK);
#endif
}

void disassemble(char *str, int size, uint64_t pc, uint8_t *code, int nbyte) {
  if (!disasm_ready) {
#if defined(CONFIG_ISA_loongarch64)
    if (nbyte >= 4 && disassemble_loongarch64_fallback(str, size, *(uint32_t *)code)) {
      return;
    }
#endif
    snprintf(str, size, "unknown");
    return;
  }
	cs_insn *insn;
	size_t count = cs_disasm_dl(handle, code, nbyte, pc, 0, &insn);
  if (count != 1) {
#if defined(CONFIG_ISA_loongarch64)
    if (nbyte >= 4 && disassemble_loongarch64_fallback(str, size, *(uint32_t *)code)) {
      return;
    }
#endif
    snprintf(str, size, "unknown");
    return;
  }
  int ret = snprintf(str, size, "%s", insn->mnemonic);
  if (insn->op_str[0] != '\0') {
    snprintf(str + ret, size - ret, "\t%s", insn->op_str);
  }
  cs_free_dl(insn, count);
}
