/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

/***************************************************************************************
* LoongArch64 decoded instruction executor.
*
* The current implementation intentionally supports a small but valid baseline
* subset that is enough for bring-up and hybrid TB execution:
*   - pcaddu12i
*   - addi.w / addi.d
*   - add.w / add.d / sub.w / sub.d
*   - slt / sltu
*   - and / or / xor
*   - sll.w / srl.w / sra.w
*   - ld.w / ld.wu / ld.d
*   - st.w / st.d
*   - beqz / bnez / beq / bne / blt / bge / bltu / bgeu
*   - b / bl / jirl
*   - csrrd / csrwr / csrxchg / ertn
*   - break / syscall
*
* More instructions can be added incrementally once the DBT pipeline grows
* beyond the current block-cache skeleton.
***************************************************************************************/

#include "local-include/csr.h"
#include "local-include/reg.h"
#include "exec.h"
#include <cpu/cpu.h>
#include <cpu/decode.h>
#include <memory/vaddr.h>
#include <sim/perf.h>

#define R(i) gpr(i)
#define Mr vaddr_read
#define Mw vaddr_write

enum {
  TYPE_1RI21,
  TYPE_1RI16,
  TYPE_2RI12,
  TYPE_2RI16,
  TYPE_I26,
  TYPE_3R,
  TYPE_1RI20,
  TYPE_N,
};

#define src1R()  do { *src1 = R(rj); } while (0)
#define src2R()  do { *src2 = R(rk); } while (0)
#define bimm21() do { uint32_t imm21 = BITS(i, 25, 10) | (BITS(i, 4, 0) << 16); *imm = SEXT(imm21, 21) << 2; } while (0)
#define bimm16() do { *imm = SEXT(BITS(i, 25, 10), 16) << 2; } while (0)
#define bimm26() do { uint32_t imm26 = BITS(i, 25, 10) | (BITS(i, 9, 0) << 16); *imm = SEXT(imm26, 26) << 2; } while (0)
#define simm12() do { *imm = SEXT(BITS(i, 21, 10), 12); } while (0)
#define simm20() do { *imm = SEXT(BITS(i, 24, 5), 20) << 12; } while (0)

static void decode_operand(Decode *s, int *rd_, word_t *src1, word_t *src2, word_t *imm, int type) {
  uint32_t i = s->isa.inst;
  int rj = BITS(i, 9, 5);
  int rk = BITS(i, 14, 10);
  *rd_ = BITS(i, 4, 0);
  *src2 = 0;

  switch (type) {
    case TYPE_1RI21: bimm21(); src1R(); *rd_ = 0; break;
    case TYPE_1RI16: bimm16(); src1R(); break;
    case TYPE_1RI20: simm20(); src1R(); break;
    case TYPE_2RI16: bimm16(); src1R(); *src2 = R(*rd_); break;
    case TYPE_2RI12: simm12(); src1R(); break;
    case TYPE_I26: bimm26(); *rd_ = 0; *src1 = 0; break;
    case TYPE_3R: src1R(); src2R(); break;
    case TYPE_N: break;
    default: panic("unsupported LoongArch64 operand type = %d", type);
  }
}

enum {
  LA64_3R_ADD_W = 0x20,
  LA64_3R_ADD_D = 0x21,
  LA64_3R_SUB_W = 0x22,
  LA64_3R_SUB_D = 0x23,
  LA64_3R_SLT   = 0x24,
  LA64_3R_SLTU  = 0x25,
  LA64_3R_AND   = 0x29,
  LA64_3R_OR    = 0x2a,
  LA64_3R_XOR   = 0x2b,
  LA64_3R_SLL_W = 0x2e,
  LA64_3R_SRL_W = 0x2f,
  LA64_3R_SRA_W = 0x30,
};

static inline bool loongarch64_is_break(uint32_t inst) {
  return (inst & 0xffff8000u) == 0x002a0000u;
}

static inline bool loongarch64_is_syscall(uint32_t inst) {
  return (inst & 0xffff8000u) == 0x002b0000u;
}

static inline bool loongarch64_is_ertn(uint32_t inst) {
  return inst == 0x06483800u;
}

static inline bool loongarch64_is_csr_op(uint32_t inst) {
  return (inst & 0xff000000u) == 0x04000000u;
}

static inline bool loongarch64_is_plv0(void) {
  return (loongarch64_csr_read(LOONGARCH_CSR_CRMD) & LOONGARCH_CRMD_PLV_MASK) == 0;
}

static int loongarch64_raise_sync_exception(Decode *s, uint32_t ecode) {
  s->dnpc = isa_raise_intr(ecode, s->pc);
  R(0) = 0;
  return 0;
}

static int loongarch64_exec_csr_op(Decode *s, uint32_t inst) {
  if (!loongarch64_is_plv0()) {
    return loongarch64_raise_sync_exception(s, LOONGARCH_ECODE_IPE);
  }

  int rd = BITS(inst, 4, 0);
  int rj = BITS(inst, 9, 5);
  int csr_num = BITS(inst, 23, 10);
  word_t old = loongarch64_csr_read(csr_num);

  if (rj == 0) {
    R(rd) = old;
  } else if (rj == 1) {
    loongarch64_csr_write(csr_num, R(rd));
    R(rd) = old;
  } else {
    word_t mask = R(rj);
    word_t new_val = (old & ~mask) | (R(rd) & mask);
    loongarch64_csr_write(csr_num, new_val);
    R(rd) = old;
  }

  s->dnpc = s->snpc;
  R(0) = 0;
  return 0;
}

static int loongarch64_exec_ertn(Decode *s) {
  if (!loongarch64_is_plv0()) {
    return loongarch64_raise_sync_exception(s, LOONGARCH_ECODE_IPE);
  }

  word_t crmd = loongarch64_csr_read(LOONGARCH_CSR_CRMD);
  word_t prmd = loongarch64_csr_read(LOONGARCH_CSR_PRMD);
  crmd &= ~(LOONGARCH_CRMD_PLV_MASK | LOONGARCH_CRMD_IE);
  crmd |= (prmd & LOONGARCH_PRMD_PPLV_MASK);
  if ((prmd & LOONGARCH_PRMD_PIE) != 0) {
    crmd |= LOONGARCH_CRMD_IE;
  }
  loongarch64_csr_write(LOONGARCH_CSR_CRMD, crmd);
  s->dnpc = loongarch64_csr_read(LOONGARCH_CSR_ERA);
  R(0) = 0;
  return 0;
}

int loongarch64_exec_decoded(Decode *s) {
  uint32_t inst = s->isa.inst;
  uint32_t top6 = BITS(inst, 31, 26);
  uint32_t top10 = BITS(inst, 31, 22);
  uint32_t top17 = BITS(inst, 31, 15);
  s->dnpc = s->snpc;

  if (loongarch64_is_break(inst)) {
    if (BITS(inst, 14, 0) == 0) {
      NEMUTRAP(s->pc, R(4));
      R(0) = 0;
      return 0;
    }
    return loongarch64_raise_sync_exception(s, LOONGARCH_ECODE_BRK);
  }

  if (loongarch64_is_syscall(inst)) {
    return loongarch64_raise_sync_exception(s, LOONGARCH_ECODE_SYS);
  }

  if (loongarch64_is_ertn(inst)) {
    return loongarch64_exec_ertn(s);
  }

  if (loongarch64_is_csr_op(inst)) {
    return loongarch64_exec_csr_op(s, inst);
  }

  /*
   * Keep bring-up arithmetic/control instructions on an explicit decode path.
   * This avoids relying on pattern strings while the LoongArch subset is still
   * small and makes TB execution/debugging deterministic.
   */
  switch (top17) {
    case LA64_3R_ADD_W: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = SEXT((uint32_t)(src1 + src2), 32);
      R(0) = 0;
      return 0;
    }
    case LA64_3R_ADD_D: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = src1 + src2;
      R(0) = 0;
      return 0;
    }
    case LA64_3R_SUB_W: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = SEXT((uint32_t)(src1 - src2), 32);
      R(0) = 0;
      return 0;
    }
    case LA64_3R_SUB_D: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = src1 - src2;
      R(0) = 0;
      return 0;
    }
    case LA64_3R_SLT: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = ((sword_t)src1 < (sword_t)src2) ? 1 : 0;
      R(0) = 0;
      return 0;
    }
    case LA64_3R_SLTU: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = (src1 < src2) ? 1 : 0;
      R(0) = 0;
      return 0;
    }
    case LA64_3R_AND: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = src1 & src2;
      R(0) = 0;
      return 0;
    }
    case LA64_3R_OR: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = src1 | src2;
      R(0) = 0;
      return 0;
    }
    case LA64_3R_XOR: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = src1 ^ src2;
      R(0) = 0;
      return 0;
    }
    case LA64_3R_SLL_W: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = SEXT((uint32_t)src1 << (src2 & 0x1f), 32);
      R(0) = 0;
      return 0;
    }
    case LA64_3R_SRL_W: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = SEXT((uint32_t)src1 >> (src2 & 0x1f), 32);
      R(0) = 0;
      return 0;
    }
    case LA64_3R_SRA_W: {
      int rd = 0;
      word_t src1 = 0, src2 = 0, imm = 0;
      decode_operand(s, &rd, &src1, &src2, &imm, TYPE_3R);
      R(rd) = SEXT((uint32_t)((int32_t)src1 >> (src2 & 0x1f)), 32);
      R(0) = 0;
      return 0;
    }
    default:
      break;
  }

  if (top6 == 0x02) {
    int rd = 0;
    word_t src1 = 0, src2 = 0, imm = 0;
    decode_operand(s, &rd, &src1, &src2, &imm, TYPE_2RI12);
    R(rd) = SEXT((uint32_t)(src1 + imm), 32);
    R(0) = 0;
    return 0;
  }

  if (top6 == 0x0b) {
    int rd = 0;
    word_t src1 = 0, src2 = 0, imm = 0;
    decode_operand(s, &rd, &src1, &src2, &imm, TYPE_2RI12);
    R(rd) = src1 + imm;
    R(0) = 0;
    return 0;
  }

  if (top6 == 0x10 || top6 == 0x11) {
    int rd = 0;
    word_t src1 = 0, src2 = 0, imm = 0;
    decode_operand(s, &rd, &src1, &src2, &imm, TYPE_1RI21);
    bool taken = (top6 == 0x10) ? (src1 == 0) : (src1 != 0);
    vaddr_t target = s->pc + imm;
    perf_note_branch(s->pc, taken, target, s->snpc);
    if (taken) {
      s->dnpc = target;
    }
    R(0) = 0;
    return 0;
  }

  if (top6 == 0x13) {
    int rd = 0;
    word_t src1 = 0, src2 = 0, imm = 0;
    decode_operand(s, &rd, &src1, &src2, &imm, TYPE_1RI16);
    vaddr_t target = src1 + imm;
    word_t retpc = s->snpc;
    perf_note_branch(s->pc, true, target, s->snpc);
    if (rd != 0) {
      R(rd) = retpc;
    }
    s->dnpc = target;
    R(0) = 0;
    return 0;
  }

  if (top6 == 0x14 || top6 == 0x15) {
    int rd = 0;
    word_t src1 = 0, src2 = 0, imm = 0;
    decode_operand(s, &rd, &src1, &src2, &imm, TYPE_I26);
    vaddr_t target = s->pc + imm;
    perf_note_branch(s->pc, true, target, s->snpc);
    if (top6 == 0x15) {
      R(1) = s->snpc;
    }
    s->dnpc = target;
    R(0) = 0;
    return 0;
  }

  if (top6 >= 0x16 && top6 <= 0x1b) {
    int rd = 0;
    word_t src1 = 0, src2 = 0, imm = 0;
    decode_operand(s, &rd, &src1, &src2, &imm, TYPE_2RI16);
    bool taken = false;
    switch (top6) {
      case 0x16: taken = (src1 == src2); break;
      case 0x17: taken = (src1 != src2); break;
      case 0x18: taken = ((sword_t)src1 <  (sword_t)src2); break;
      case 0x19: taken = ((sword_t)src1 >= (sword_t)src2); break;
      case 0x1a: taken = (src1 < src2); break;
      case 0x1b: taken = (src1 >= src2); break;
      default: panic("unsupported LoongArch64 compare branch top6 = 0x%x", top6);
    }
    vaddr_t target = s->pc + imm;
    perf_note_branch(s->pc, taken, target, s->snpc);
    if (taken) {
      s->dnpc = target;
    }
    R(0) = 0;
    return 0;
  }

  if (top10 == 0x0aa) {
    int rd = 0;
    word_t src1 = 0, src2 = 0, imm = 0;
    decode_operand(s, &rd, &src1, &src2, &imm, TYPE_2RI12);
    R(rd) = (uint32_t)Mr(src1 + imm, 4);
    R(0) = 0;
    return 0;
  }

  if (top10 == 0x0a3) {
    int rd = 0;
    word_t src1 = 0, src2 = 0, imm = 0;
    decode_operand(s, &rd, &src1, &src2, &imm, TYPE_2RI12);
    R(rd) = Mr(src1 + imm, 8);
    R(0) = 0;
    return 0;
  }

  if (top10 == 0x0a7) {
    int rd = 0;
    word_t src1 = 0, src2 = 0, imm = 0;
    decode_operand(s, &rd, &src1, &src2, &imm, TYPE_2RI12);
    Mw(src1 + imm, 8, R(rd));
    R(0) = 0;
    return 0;
  }

#define INSTPAT_INST(s) ((s)->isa.inst)
#define INSTPAT_MATCH(s, name, type, ... /* execute body */ ) { \
  int rd = 0; \
  word_t src1 = 0, src2 = 0, imm = 0; \
  decode_operand(s, &rd, &src1, &src2, &imm, concat(TYPE_, type)); \
  __VA_ARGS__ ; \
}

  INSTPAT_START(loongarch64);

  INSTPAT("0001110 ????? ????? ????? ????? ?????", pcaddu12i, 1RI20, R(rd) = s->pc + imm);
  INSTPAT("0010100010 ???????????? ????? ?????", ld.w,      2RI12, R(rd) = SEXT(Mr(src1 + imm, 4), 32));
  INSTPAT("0010100011 ???????????? ????? ?????", ld.d,      2RI12, R(rd) = Mr(src1 + imm, 8));
  INSTPAT("0010101010 ???????????? ????? ?????", ld.wu,     2RI12, R(rd) = (uint32_t)Mr(src1 + imm, 4));
  INSTPAT("0010100110 ???????????? ????? ?????", st.w,      2RI12, Mw(src1 + imm, 4, R(rd)));
  INSTPAT("0010100111 ???????????? ????? ?????", st.d,      2RI12, Mw(src1 + imm, 8, R(rd)));

  INSTPAT("????????????????? ????? ????? ?????", inv, N, INV(s->pc));

  INSTPAT_END(loongarch64);

  R(0) = 0;
  return 0;
}
