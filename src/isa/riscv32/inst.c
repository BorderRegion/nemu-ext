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

#include "local-include/reg.h"
#include <cpu/cpu.h>
#include <cpu/ifetch.h>
#include <cpu/decode.h>
#include <sim/perf.h>

#define R(i) gpr(i)
#define Mr vaddr_read
#define Mw vaddr_write

#define MSTATUS_MIE   0x00000008u
#define MSTATUS_MPIE  0x00000080u
#define MSTATUS_MPP   0x00001800u

static inline void note_branch(Decode *s, bool taken, vaddr_t target) {
  perf_note_branch(s->pc, taken, target, s->snpc);
}

static inline word_t csr_zimm(uint32_t inst) {
  return BITS(inst, 19, 15);
}

static inline word_t rv32_div(word_t lhs, word_t rhs) {
  sword_t dividend = (sword_t)lhs;
  sword_t divisor = (sword_t)rhs;
  if (rhs == 0) {
    return (word_t)-1;
  }
  if (dividend == (sword_t)0x80000000 && divisor == -1) {
    return (word_t)dividend;
  }
  return (word_t)(dividend / divisor);
}

static inline word_t rv32_rem(word_t lhs, word_t rhs) {
  sword_t dividend = (sword_t)lhs;
  sword_t divisor = (sword_t)rhs;
  if (rhs == 0) {
    return lhs;
  }
  if (dividend == (sword_t)0x80000000 && divisor == -1) {
    return 0;
  }
  return (word_t)(dividend % divisor);
}

// CSR access helper
static word_t csr_read(word_t csr_addr) {
  switch (csr_addr) {
    /* Machine Mode CSRs */
    case 0x300: return cpu.mstatus;
    case 0x301: return 0x40001100;  /* MISA: RV32I with M extension */
    case 0x304: return cpu.mie;
    case 0x305: return cpu.mtvec;
    case 0x306: return cpu.mcounteren;
    case 0xF14: return cpu.mhartid;
    case 0x341: return cpu.mepc;
    case 0x342: return cpu.mcause;
    case 0x343: return cpu.mtval;
    case 0x344: return cpu.mip;

    /* Supervisor Mode CSRs */
    case 0x100: return cpu.sstatus;
    case 0x104: return cpu.sie;
    case 0x105: return cpu.stvec;
    case 0x106: return cpu.scounteren;
    case 0x141: return cpu.sepc;
    case 0x142: return cpu.scause;
    case 0x143: return cpu.stval;
    case 0x144: return cpu.sip;

    /* User Mode CSRs */
    case 0x000: return cpu.ustatus;
    case 0x004: return cpu.uie;
    case 0x005: return cpu.utvec;
    case 0x041: return cpu.uepc;
    case 0x042: return cpu.ucause;
    case 0x043: return cpu.utval;
    case 0x044: return cpu.uip;

    default: return 0;
  }
}

static void csr_write(word_t csr_addr, word_t val) {
  switch (csr_addr) {
    /* Machine Mode CSRs */
    case 0x300: cpu.mstatus = val; break;
    case 0x304: cpu.mie = val; break;
    case 0x305: cpu.mtvec = val; break;
    case 0x306: cpu.mcounteren = val; break;
    case 0x341: cpu.mepc = val; break;
    case 0x342: cpu.mcause = val; break;
    case 0x343: cpu.mtval = val; break;
    case 0x344: cpu.mip = val; break;

    /* Supervisor Mode CSRs */
    case 0x100: cpu.sstatus = val; break;
    case 0x104: cpu.sie = val; break;
    case 0x105: cpu.stvec = val; break;
    case 0x106: cpu.scounteren = val; break;
    case 0x141: cpu.sepc = val; break;
    case 0x142: cpu.scause = val; break;
    case 0x143: cpu.stval = val; break;
    case 0x144: cpu.sip = val; break;

    /* User Mode CSRs */
    case 0x000: cpu.ustatus = val; break;
    case 0x004: cpu.uie = val; break;
    case 0x005: cpu.utvec = val; break;
    case 0x041: cpu.uepc = val; break;
    case 0x042: cpu.ucause = val; break;
    case 0x043: cpu.utval = val; break;
    case 0x044: cpu.uip = val; break;

    default: break;
  }
}

enum {
  TYPE_I, TYPE_U, TYPE_S, TYPE_R, TYPE_B, TYPE_J,
  TYPE_N, // none
};

#define src1R() do { *src1 = R(rs1); } while (0)
#define src2R() do { *src2 = R(rs2); } while (0)
#define immI() do { *imm = SEXT(BITS(i, 31, 20), 12); } while(0)
#define immU() do { *imm = SEXT(BITS(i, 31, 12), 20) << 12; } while(0)
#define immS() do { *imm = (SEXT(BITS(i, 31, 25), 7) << 5) | BITS(i, 11, 7); } while(0)
#define immB() do { \
  *imm = (SEXT(BITS(i, 31, 31), 1) << 12) | \
         (BITS(i, 7, 7) << 11) | \
         (BITS(i, 30, 25) << 5) | \
         (BITS(i, 11, 8) << 1); \
} while(0)
#define immJ() do { \
  *imm = (SEXT(BITS(i, 31, 31), 1) << 20) | \
         (BITS(i, 19, 12) << 12) | \
         (BITS(i, 20, 20) << 11) | \
         (BITS(i, 30, 21) << 1); \
} while(0)

static void decode_operand(Decode *s, int *rd, word_t *src1, word_t *src2, word_t *imm, int type) {
  uint32_t i = s->isa.inst;
  int rs1 = BITS(i, 19, 15);
  int rs2 = BITS(i, 24, 20);
  *rd     = BITS(i, 11, 7);
  switch (type) {
    case TYPE_R: src1R(); src2R();          break;
    case TYPE_I: src1R();          immI(); break;
    case TYPE_U:                   immU(); break;
    case TYPE_S: src1R(); src2R(); immS(); break;
    case TYPE_B: src1R(); src2R(); immB(); break;
    case TYPE_J:                   immJ(); break;
    case TYPE_N: break;
    default: panic("unsupported type = %d", type);
  }
}

static int decode_exec(Decode *s) {
  s->dnpc = s->snpc;

#define INSTPAT_INST(s) ((s)->isa.inst)
#define INSTPAT_MATCH(s, name, type, ... /* execute body */ ) { \
  int rd = 0; \
  word_t src1 = 0, src2 = 0, imm = 0; \
  decode_operand(s, &rd, &src1, &src2, &imm, concat(TYPE_, type)); \
  __VA_ARGS__ ; \
}

  INSTPAT_START();

  // ------------ U-type ------------
  INSTPAT("??????? ????? ????? ??? ????? 01101 11", lui    , U, R(rd) = imm);
  INSTPAT("??????? ????? ????? ??? ????? 00101 11", auipc  , U, R(rd) = s->pc + imm);

  // ------------ J-type ------------
  INSTPAT("??????? ????? ????? ??? ????? 11011 11", jal    , J, note_branch(s, true, s->pc + imm); R(rd) = s->snpc; s->dnpc = s->pc + imm);

  // ------------ I-type ALU ------------
  INSTPAT("??????? ????? ????? 000 ????? 00100 11", addi   , I, R(rd) = src1 + imm);
  INSTPAT("??????? ????? ????? 010 ????? 00100 11", slti   , I, R(rd) = (sword_t)src1 < (sword_t)imm);
  INSTPAT("??????? ????? ????? 011 ????? 00100 11", sltiu  , I, R(rd) = src1 < imm);
  INSTPAT("??????? ????? ????? 100 ????? 00100 11", xori   , I, R(rd) = src1 ^ imm);
  INSTPAT("??????? ????? ????? 110 ????? 00100 11", ori    , I, R(rd) = src1 | imm);
  INSTPAT("??????? ????? ????? 111 ????? 00100 11", andi   , I, R(rd) = src1 & imm);
  INSTPAT("0000000 ????? ????? 001 ????? 00100 11", slli   , I, R(rd) = src1 << (imm & 0x1f));
  INSTPAT("0000000 ????? ????? 101 ????? 00100 11", srli   , I, R(rd) = src1 >> (imm & 0x1f));
  INSTPAT("0100000 ????? ????? 101 ????? 00100 11", srai   , I, R(rd) = (sword_t)src1 >> (imm & 0x1f));

  // ------------ I-type load ------------
  INSTPAT("??????? ????? ????? 000 ????? 00000 11", lb     , I, R(rd) = SEXT(Mr(src1 + imm, 1), 8));
  INSTPAT("??????? ????? ????? 001 ????? 00000 11", lh     , I, R(rd) = SEXT(Mr(src1 + imm, 2), 16));
  INSTPAT("??????? ????? ????? 010 ????? 00000 11", lw     , I, R(rd) = Mr(src1 + imm, 4));
  INSTPAT("??????? ????? ????? 100 ????? 00000 11", lbu    , I, R(rd) = Mr(src1 + imm, 1));
  INSTPAT("??????? ????? ????? 101 ????? 00000 11", lhu    , I, R(rd) = Mr(src1 + imm, 2));

  // ------------ I-type jump ------------
  INSTPAT("??????? ????? ????? 000 ????? 11001 11", jalr   , I, word_t tmp = s->snpc; vaddr_t target = (src1 + imm) & ~1; note_branch(s, true, target); s->dnpc = target; R(rd) = tmp);

  // ------------ S-type ------------
  INSTPAT("??????? ????? ????? 000 ????? 01000 11", sb     , S, Mw(src1 + imm, 1, src2));
  INSTPAT("??????? ????? ????? 001 ????? 01000 11", sh     , S, Mw(src1 + imm, 2, src2));
  INSTPAT("??????? ????? ????? 010 ????? 01000 11", sw     , S, Mw(src1 + imm, 4, src2));

  // ------------ B-type ------------
  INSTPAT("??????? ????? ????? 000 ????? 11000 11", beq    , B, { bool taken = src1 == src2; vaddr_t target = taken ? s->pc + imm : s->snpc; note_branch(s, taken, target); if (taken) s->dnpc = s->pc + imm; });
  INSTPAT("??????? ????? ????? 001 ????? 11000 11", bne    , B, { bool taken = src1 != src2; vaddr_t target = taken ? s->pc + imm : s->snpc; note_branch(s, taken, target); if (taken) s->dnpc = s->pc + imm; });
  INSTPAT("??????? ????? ????? 100 ????? 11000 11", blt    , B, { bool taken = (sword_t)src1 < (sword_t)src2; vaddr_t target = taken ? s->pc + imm : s->snpc; note_branch(s, taken, target); if (taken) s->dnpc = s->pc + imm; });
  INSTPAT("??????? ????? ????? 101 ????? 11000 11", bge    , B, { bool taken = (sword_t)src1 >= (sword_t)src2; vaddr_t target = taken ? s->pc + imm : s->snpc; note_branch(s, taken, target); if (taken) s->dnpc = s->pc + imm; });
  INSTPAT("??????? ????? ????? 110 ????? 11000 11", bltu   , B, { bool taken = src1 < src2; vaddr_t target = taken ? s->pc + imm : s->snpc; note_branch(s, taken, target); if (taken) s->dnpc = s->pc + imm; });
  INSTPAT("??????? ????? ????? 111 ????? 11000 11", bgeu   , B, { bool taken = src1 >= src2; vaddr_t target = taken ? s->pc + imm : s->snpc; note_branch(s, taken, target); if (taken) s->dnpc = s->pc + imm; });

  // ------------ R-type ------------
  INSTPAT("0000000 ????? ????? 000 ????? 01100 11", add    , R, R(rd) = src1 + src2);
  INSTPAT("0100000 ????? ????? 000 ????? 01100 11", sub    , R, R(rd) = src1 - src2);
  INSTPAT("0000000 ????? ????? 001 ????? 01100 11", sll    , R, R(rd) = src1 << (src2 & 0x1f));
  INSTPAT("0000000 ????? ????? 010 ????? 01100 11", slt    , R, R(rd) = (sword_t)src1 < (sword_t)src2);
  INSTPAT("0000000 ????? ????? 011 ????? 01100 11", sltu   , R, R(rd) = src1 < src2);
  INSTPAT("0000000 ????? ????? 100 ????? 01100 11", xor    , R, R(rd) = src1 ^ src2);
  INSTPAT("0000000 ????? ????? 101 ????? 01100 11", srl    , R, R(rd) = src1 >> (src2 & 0x1f));
  INSTPAT("0100000 ????? ????? 101 ????? 01100 11", sra    , R, R(rd) = (sword_t)src1 >> (src2 & 0x1f));
  INSTPAT("0000000 ????? ????? 110 ????? 01100 11", or     , R, R(rd) = src1 | src2);
  INSTPAT("0000000 ????? ????? 111 ????? 01100 11", and    , R, R(rd) = src1 & src2);

  // ------------ M extension (multiply/divide) ------------
  INSTPAT("0000001 ????? ????? 000 ????? 01100 11", mul    , R, R(rd) = (word_t)((sword_t)src1 * (sword_t)src2));
  INSTPAT("0000001 ????? ????? 001 ????? 01100 11", mulh   , R, {
    int64_t a = (int64_t)(sword_t)src1;
    int64_t b = (int64_t)(sword_t)src2;
    int64_t result = a * b;
    R(rd) = (word_t)(result >> 32);
  });
  INSTPAT("0000001 ????? ????? 010 ????? 01100 11", mulhsu , R, {
    int64_t a = (int64_t)(sword_t)src1;
    uint64_t b = src2;
    int64_t result = a * b;
    R(rd) = (word_t)(result >> 32);
  });
  INSTPAT("0000001 ????? ????? 011 ????? 01100 11", mulhu  , R, {
    uint64_t a = src1;
    uint64_t b = src2;
    uint64_t result = a * b;
    R(rd) = (word_t)(result >> 32);
  });
  INSTPAT("0000001 ????? ????? 100 ????? 01100 11", div    , R, R(rd) = rv32_div(src1, src2));
  INSTPAT("0000001 ????? ????? 101 ????? 01100 11", divu   , R, R(rd) = (src2 != 0) ? src1 / src2 : -1);
  INSTPAT("0000001 ????? ????? 110 ????? 01100 11", rem    , R, R(rd) = rv32_rem(src1, src2));
  INSTPAT("0000001 ????? ????? 111 ????? 01100 11", remu   , R, R(rd) = (src2 != 0) ? src1 % src2 : src1);

  // ------------ system ------------
  INSTPAT("0000000 00000 00000 000 00000 11100 11", ecall  , I, s->dnpc = isa_raise_intr(11, s->pc)); // environment call from U-mode
  INSTPAT("0000000 00001 00000 000 00000 11100 11", ebreak , N, NEMUTRAP(s->pc, R(10))); // R(10) is $a0

  // ------------ CSR instructions ------------
  INSTPAT("??????? ????? ????? 001 ????? 11100 11", csrrw  , I, word_t tmp = csr_read(imm); csr_write(imm, src1); R(rd) = tmp);
  INSTPAT("??????? ????? ????? 010 ????? 11100 11", csrrs  , I, word_t tmp = csr_read(imm); csr_write(imm, tmp | src1); R(rd) = tmp);
  INSTPAT("??????? ????? ????? 011 ????? 11100 11", csrrc  , I, word_t tmp = csr_read(imm); csr_write(imm, tmp & ~src1); R(rd) = tmp);
  INSTPAT("??????? ????? ????? 101 ????? 11100 11", csrrwi , I, word_t zimm = csr_zimm(s->isa.inst); word_t tmp = csr_read(imm); csr_write(imm, zimm); R(rd) = tmp);
  INSTPAT("??????? ????? ????? 110 ????? 11100 11", csrrsi , I, word_t zimm = csr_zimm(s->isa.inst); word_t tmp = csr_read(imm); csr_write(imm, tmp | zimm); R(rd) = tmp);
  INSTPAT("??????? ????? ????? 111 ????? 11100 11", csrrci , I, word_t zimm = csr_zimm(s->isa.inst); word_t tmp = csr_read(imm); csr_write(imm, tmp & ~zimm); R(rd) = tmp);

  // ------------ mret/sret/uret ------------
  INSTPAT("0011000 00010 00000 000 00000 11100 11", mret   , I, {
    note_branch(s, true, cpu.mepc);
    s->dnpc = cpu.mepc;
    if (cpu.mstatus & MSTATUS_MPIE) {
      cpu.mstatus |= MSTATUS_MIE;
    } else {
      cpu.mstatus &= ~MSTATUS_MIE;
    }
    cpu.mstatus |= MSTATUS_MPIE;
    cpu.mstatus &= ~MSTATUS_MPP;
  });
  INSTPAT("0001000 00000 00000 000 00000 11100 11", sret   , I, {
    note_branch(s, true, cpu.sepc);
    s->dnpc = cpu.sepc;
  });
  INSTPAT("0000000 00000 00000 000 00000 11100 11", uret   , I, {
    note_branch(s, true, cpu.uepc);
    s->dnpc = cpu.uepc;
  });

  INSTPAT("??????? ????? ????? ??? ????? ????? ??", inv    , N, INV(s->pc));
  INSTPAT_END();

  R(0) = 0; // reset $zero to 0

  return 0;
}

int isa_exec_once(Decode *s) {
  s->isa.inst = inst_fetch(&s->snpc, 4);
  return decode_exec(s);
}
