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

#include <isa.h>
#include "local-include/csr.h"
#include <memory/paddr.h>

void loongarch64_mmu_init(void);

/* Minimal encoders for the supported bring-up subset. */
#define LA64_ENC_3R(op17, rd, rj, rk) \
  ((((uint32_t)(op17)) & 0x1ffffu) << 15 | (((uint32_t)(rk) & 0x1fu) << 10) | (((uint32_t)(rj) & 0x1fu) << 5) | ((uint32_t)(rd) & 0x1fu))
#define LA64_ENC_PCADDU12I(rd, imm20) \
  ((0x0eu << 25) | ((((uint32_t)(imm20)) & 0xfffffu) << 5) | ((uint32_t)(rd) & 0x1fu))
#define LA64_ENC_ADDI_W(rd, rj, imm12) \
  ((0x02u << 26) | ((((uint32_t)(imm12)) & 0xfffu) << 10) | (((uint32_t)(rj) & 0x1fu) << 5) | ((uint32_t)(rd) & 0x1fu))
#define LA64_ENC_ADDI_D(rd, rj, imm12) \
  ((0x0bu << 26) | ((((uint32_t)(imm12)) & 0xfffu) << 10) | (((uint32_t)(rj) & 0x1fu) << 5) | ((uint32_t)(rd) & 0x1fu))
#define LA64_ENC_LD_W(rd, rj, imm12) \
  ((0x0a2u << 22) | ((((uint32_t)(imm12)) & 0xfffu) << 10) | (((uint32_t)(rj) & 0x1fu) << 5) | ((uint32_t)(rd) & 0x1fu))
#define LA64_ENC_ST_W(rd, rj, imm12) \
  ((0x0a6u << 22) | ((((uint32_t)(imm12)) & 0xfffu) << 10) | (((uint32_t)(rj) & 0x1fu) << 5) | ((uint32_t)(rd) & 0x1fu))
#define LA64_ENC_BRANCH21(op6, rj, off_bytes) \
  ((uint32_t)(((op6) & 0x3fu) << 26) | ((((uint32_t)((off_bytes) >> 2)) & 0xffffu) << 10) | (((uint32_t)(rj) & 0x1fu) << 5) | ((((uint32_t)((off_bytes) >> 2)) >> 16) & 0x1fu))
#define LA64_ENC_BRANCH16(op6, rj, rd, off_bytes) \
  ((uint32_t)(((op6) & 0x3fu) << 26) | ((((uint32_t)((off_bytes) >> 2)) & 0xffffu) << 10) | (((uint32_t)(rj) & 0x1fu) << 5) | ((uint32_t)(rd) & 0x1fu))
#define LA64_ENC_I26(op6, off_bytes) \
  ((uint32_t)(((op6) & 0x3fu) << 26) | ((((uint32_t)((off_bytes) >> 2)) & 0xffffu) << 10) | ((((uint32_t)((off_bytes) >> 2)) >> 16) & 0x3ffu))
#define LA64_ENC_ADD_W(rd, rj, rk) LA64_ENC_3R(0x20u, rd, rj, rk)
#define LA64_ENC_SUB_W(rd, rj, rk) LA64_ENC_3R(0x22u, rd, rj, rk)
#define LA64_ENC_SLT(rd, rj, rk)   LA64_ENC_3R(0x24u, rd, rj, rk)
#define LA64_ENC_SLTU(rd, rj, rk)  LA64_ENC_3R(0x25u, rd, rj, rk)
#define LA64_ENC_AND(rd, rj, rk)   LA64_ENC_3R(0x29u, rd, rj, rk)
#define LA64_ENC_OR(rd, rj, rk)    LA64_ENC_3R(0x2au, rd, rj, rk)
#define LA64_ENC_XOR(rd, rj, rk)   LA64_ENC_3R(0x2bu, rd, rj, rk)
#define LA64_ENC_SLL_W(rd, rj, rk) LA64_ENC_3R(0x2eu, rd, rj, rk)
#define LA64_ENC_SRL_W(rd, rj, rk) LA64_ENC_3R(0x2fu, rd, rj, rk)
#define LA64_ENC_SRA_W(rd, rj, rk) LA64_ENC_3R(0x30u, rd, rj, rk)
#define LA64_ENC_BEQZ(rj, off_bytes) LA64_ENC_BRANCH21(0x10u, rj, off_bytes)
#define LA64_ENC_BNEZ(rj, off_bytes) LA64_ENC_BRANCH21(0x11u, rj, off_bytes)
#define LA64_ENC_BEQ(rj, rd, off_bytes) LA64_ENC_BRANCH16(0x16u, rj, rd, off_bytes)
#define LA64_ENC_BNE(rj, rd, off_bytes) LA64_ENC_BRANCH16(0x17u, rj, rd, off_bytes)
#define LA64_ENC_BLT(rj, rd, off_bytes)  LA64_ENC_BRANCH16(0x18u, rj, rd, off_bytes)
#define LA64_ENC_BGE(rj, rd, off_bytes)  LA64_ENC_BRANCH16(0x19u, rj, rd, off_bytes)
#define LA64_ENC_BLTU(rj, rd, off_bytes) LA64_ENC_BRANCH16(0x1au, rj, rd, off_bytes)
#define LA64_ENC_BGEU(rj, rd, off_bytes) LA64_ENC_BRANCH16(0x1bu, rj, rd, off_bytes)
#define LA64_ENC_JIRL(rd, rj, off_bytes) LA64_ENC_BRANCH16(0x13u, rj, rd, off_bytes)
#define LA64_ENC_B(off_bytes)            LA64_ENC_I26(0x14u, off_bytes)
#define LA64_ENC_BL(off_bytes)           LA64_ENC_I26(0x15u, off_bytes)
#define LA64_ENC_CSRRD(rd, csr_num) \
  (0x04000000u | ((((uint32_t)(csr_num)) & 0x3fffu) << 10) | ((uint32_t)(rd) & 0x1fu))
#define LA64_ENC_CSRWR(rd, csr_num) \
  (0x04000020u | ((((uint32_t)(csr_num)) & 0x3fffu) << 10) | ((uint32_t)(rd) & 0x1fu))
#define LA64_ENC_CSRXCHG(rd, rj, csr_num) \
  (0x04000000u | ((((uint32_t)(csr_num)) & 0x3fffu) << 10) | (((uint32_t)(rj) & 0x1fu) << 5) | ((uint32_t)(rd) & 0x1fu))
#define LA64_ENC_BREAK(code) (0x002a0000u | (((uint32_t)(code)) & 0x7fffu))
#define LA64_ENC_SYSCALL(code) (0x002b0000u | (((uint32_t)(code)) & 0x7fffu))
#define LA64_ENC_ERTN() 0x06483800u

/* Built-in image with a split hot loop to exercise multi-TB trace formation,
 * followed by branches, jumps, and a privileged CSR/exception smoke path.
 *
 * The exception entry is intentionally placed at RESET_VECTOR + 0x1000 so
 * EENTRY can be materialized with a single pcaddu12i.
 */
static const uint32_t img [] = {
  LA64_ENC_PCADDU12I(12, 0),     /* t0 = pc */
  LA64_ENC_LD_W(4, 12, 0x100),   /* a0 = loop counter */
  LA64_ENC_LD_W(5, 12, 0x104),   /* a1 = accumulator */
  LA64_ENC_ST_W(4, 12, 0x108),   /* hot loop TB A: save counter snapshot */
  LA64_ENC_ADDI_W(5, 5, 1),      /* hot loop TB A: a1++ */
  LA64_ENC_B(4),                 /* hot loop TB A -> hot loop TB B */
  LA64_ENC_ADDI_W(4, 4, -1),     /* hot loop TB B: a0-- */
  LA64_ENC_BNEZ(4, -16),         /* hot loop TB B: branch back to TB A */
  LA64_ENC_ST_W(5, 12, 0x10c),   /* save loop trip count */
  LA64_ENC_LD_W(13, 12, 0x10c),  /* t1 = trip count */
  LA64_ENC_LD_W(6, 12, 0x114),   /* a2 = expected trip count */
  LA64_ENC_ADD_W(7, 13, 6),      /* a3 = t1 + a2 = 8 */
  LA64_ENC_SUB_W(8, 7, 6),       /* a4 = a3 - a2 = 4 */
  LA64_ENC_XOR(9, 7, 8),         /* a5 = 8 ^ 4 = 12 */
  LA64_ENC_OR(10, 9, 6),         /* a6 = 12 | 4 = 12 */
  LA64_ENC_AND(11, 10, 6),       /* a7 = 12 & 4 = 4 */
  LA64_ENC_SLT(14, 0, 6),        /* t2 = (0 < 4) = 1 */
  LA64_ENC_SLTU(15, 4, 6),       /* t3 = (a0 < 4u) = 1 after loop */
  LA64_ENC_SLL_W(16, 6, 14),     /* t4 = 4 << 1 = 8 */
  LA64_ENC_SRL_W(17, 16, 14),    /* t5 = 8 >> 1 = 4 */
  LA64_ENC_ADDI_W(18, 0, -8),    /* t6 = -8 */
  LA64_ENC_SRA_W(19, 18, 14),    /* t7 = -4 */
  LA64_ENC_BNE(14, 15, 20),      /* mismatch -> bad path */
  LA64_ENC_BNE(16, 7, 16),       /* mismatch -> bad path */
  LA64_ENC_BNE(17, 6, 12),       /* mismatch -> bad path */
  LA64_ENC_LD_W(20, 12, 0x11c),  /* t8 = expected -4 */
  LA64_ENC_BNE(19, 20, 4),       /* mismatch -> bad path */
  LA64_ENC_BNE(11, 6, 8),        /* mismatch -> bad path */
  LA64_ENC_BLT(14, 6, 8),        /* 1 < 4 -> skip bad trap */
  LA64_ENC_BREAK(1),             /* bad trap */
  LA64_ENC_BGE(7, 16, 8),        /* 8 >= 8 -> skip bad trap */
  LA64_ENC_BREAK(1),             /* bad trap */
  LA64_ENC_BLTU(17, 16, 8),      /* 4 < 8u -> skip bad trap */
  LA64_ENC_BREAK(1),             /* bad trap */
  LA64_ENC_BGEU(11, 6, 8),       /* 4 >= 4u -> skip bad trap */
  LA64_ENC_BREAK(1),             /* bad trap */
  LA64_ENC_BEQZ(4, 12),          /* a0 == 0 -> branch into jump/call tests */
  LA64_ENC_LD_W(4, 12, 0x118),   /* poison a0 if branch logic is wrong */
  LA64_ENC_BREAK(1),             /* bad trap */
  LA64_ENC_B(8),                 /* skip over a deliberate bad trap */
  LA64_ENC_BREAK(1),             /* bad trap */
  LA64_ENC_BL(84),               /* call helper at 0xf8, ra = return pc */
  LA64_ENC_BNE(4, 14, 72),       /* helper must return a0 == 1 */
  LA64_ENC_PCADDU12I(13, 1),     /* t1 = 0x800010ac, EENTRY base becomes 0x80001000 */
  LA64_ENC_CSRWR(13, LOONGARCH_CSR_EENTRY),
  LA64_ENC_LD_W(13, 12, 0x120),  /* t1 = SWI0 enable bit */
  LA64_ENC_CSRWR(13, LOONGARCH_CSR_ECFG),
  LA64_ENC_LD_W(13, 12, 0x124),  /* t1 = CRMD.DA | CRMD.IE */
  LA64_ENC_CSRWR(13, LOONGARCH_CSR_CRMD),
  LA64_ENC_LD_W(14, 12, 0x120),  /* t2 = 1 */
  LA64_ENC_CSRWR(14, LOONGARCH_CSR_ESTAT), /* set SWI0 pending */
  LA64_ENC_LD_W(14, 12, 0x120),  /* t2 = 1 again; csrwr clobbered rd */
  LA64_ENC_LD_W(15, 12, 0x128),  /* t3 = irq flag */
  LA64_ENC_BNE(15, 14, 28),      /* IRQ handler must set flag */
  LA64_ENC_SYSCALL(0),
  LA64_ENC_LD_W(15, 12, 0x12c),  /* t3 = syscall flag */
  LA64_ENC_BNE(15, 14, 16),      /* syscall handler must set flag */
  LA64_ENC_ST_W(0, 12, 0x110),   /* [t0 + 0x110] = 0 */
  LA64_ENC_LD_W(4, 12, 0x110),   /* a0 = 0 so nemu trap reports success */
  LA64_ENC_BREAK(0),             /* good trap */
  LA64_ENC_BREAK(1),             /* bad trap */
  LA64_ENC_BREAK(1),             /* bad trap */
  LA64_ENC_ADDI_W(4, 0, 1),      /* helper: a0 = 1 */
  LA64_ENC_JIRL(0, 1, 0),        /* return to ra */

  [0x1000 / 4] = LA64_ENC_CSRRD(5, LOONGARCH_CSR_ESTAT),    /* a1 = ESTAT */
  [0x1004 / 4] = LA64_ENC_LD_W(6, 12, 0x130),               /* a2 = ECODE mask */
  [0x1008 / 4] = LA64_ENC_AND(7, 5, 6),                     /* a3 = ESTAT.ECODE */
  [0x100c / 4] = LA64_ENC_BEQZ(7, 36),                      /* interrupt path if ECODE == 0 */
  [0x1010 / 4] = LA64_ENC_LD_W(8, 12, 0x134),               /* a4 = SYS ecode */
  [0x1014 / 4] = LA64_ENC_BNE(7, 8, 44),                    /* unexpected exception -> bad */
  [0x1018 / 4] = LA64_ENC_LD_W(9, 12, 0x120),               /* a5 = 1 */
  [0x101c / 4] = LA64_ENC_ST_W(9, 12, 0x12c),               /* syscall flag = 1 */
  [0x1020 / 4] = LA64_ENC_CSRRD(10, LOONGARCH_CSR_ERA),     /* a6 = ERA */
  [0x1024 / 4] = LA64_ENC_ADDI_D(10, 10, 4),                /* skip syscall */
  [0x1028 / 4] = LA64_ENC_CSRWR(10, LOONGARCH_CSR_ERA),
  [0x102c / 4] = LA64_ENC_ERTN(),
  [0x1030 / 4] = LA64_ENC_LD_W(9, 12, 0x120),               /* IRQ path: a5 = 1 */
  [0x1034 / 4] = LA64_ENC_ST_W(9, 12, 0x128),               /* irq flag = 1 */
  [0x1038 / 4] = LA64_ENC_CSRXCHG(0, 9, LOONGARCH_CSR_ESTAT), /* clear SWI0 */
  [0x103c / 4] = LA64_ENC_ERTN(),
  [0x1040 / 4] = LA64_ENC_BREAK(1),                         /* bad trap */

  [0x100 / 4] = 4u,
  [0x104 / 4] = 0u,
  [0x114 / 4] = 4u,
  [0x118 / 4] = 0xdeadbeefu,
  [0x11c / 4] = 0xfffffffcu,
  [0x120 / 4] = 1u,
  [0x124 / 4] = LOONGARCH_CRMD_DA | LOONGARCH_CRMD_IE,
  [0x128 / 4] = 0u,
  [0x12c / 4] = 0u,
  [0x130 / 4] = LOONGARCH_ESTAT_ECODE_MASK,
  [0x134 / 4] = ((uint32_t)LOONGARCH_ECODE_SYS << LOONGARCH_ESTAT_ECODE_SHIFT),
};

static void restart() {
  memset(&cpu, 0, sizeof(cpu));

  /* Set the initial program counter */
  cpu.pc = RESET_VECTOR;

  /* The zero register is always 0 */
  cpu.gpr[0] = 0;

  /* Initialize architecturally visible reset state for the minimal
   * Linux-oriented platform model.
   */
  loongarch64_csr_write(LOONGARCH_CSR_CRMD, LOONGARCH_CRMD_DA);
  loongarch64_csr_write(LOONGARCH_CSR_ERA, 0);
  loongarch64_csr_write(LOONGARCH_CSR_BADV, 0);
  loongarch64_csr_write(LOONGARCH_CSR_ECFG, 0);
  loongarch64_csr_write(LOONGARCH_CSR_ESTAT, 0);
  loongarch64_csr_write(LOONGARCH_CSR_EENTRY, RESET_VECTOR);
  loongarch64_csr_write(LOONGARCH_CSR_TLBRENTRY, RESET_VECTOR);
  loongarch64_csr_write(LOONGARCH_CSR_DMW0, 0);
  loongarch64_csr_write(LOONGARCH_CSR_DMW1, 0);
  loongarch64_csr_write(LOONGARCH_CSR_DMW2, 0);
  loongarch64_csr_write(LOONGARCH_CSR_DMW3, 0);
}

void init_isa() {
  /* Load built-in image */
  memcpy(guest_to_host(RESET_VECTOR), img, sizeof(img));

  /* Initialize this virtual computer system */
  restart();
  loongarch64_mmu_init();
}
