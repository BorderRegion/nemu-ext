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

#ifndef __ISA_RISCV_H__
#define __ISA_RISCV_H__

#include <common.h>

/* RISC-V CSR Register Addresses */
#define CSR_MSTATUS    0x300
#define CSR_MISA       0x301
#define CSR_MIE        0x304
#define CSR_MTVEC      0x305
#define CSR_MCOUNTEREN 0x306
#define CSR_MHARTID    0xF14

#define CSR_MEPC       0x341
#define CSR_MCAUSE     0x342
#define CSR_MTVAL      0x343
#define CSR_MIP        0x344

#define CSR_SSTATUS    0x100
#define CSR_SIE        0x104
#define CSR_STVEC      0x105
#define CSR_SCOUNTEREN 0x106
#define CSR_SEPC       0x141
#define CSR_SCAUSE     0x142
#define CSR_STVAL      0x143
#define CSR_SIP        0x144

#define CSR_USTATUS    0x000
#define CSR_UIE        0x004
#define CSR_UTVEC      0x005
#define CSR_UEPC       0x041
#define CSR_UCAUSE     0x042
#define CSR_UTVAL      0x043
#define CSR_UIP        0x044

typedef struct {
  word_t gpr[MUXDEF(CONFIG_RVE, 16, 32)];
  vaddr_t pc;

  /* Machine Mode CSRs */
  word_t mstatus;
  word_t mhartid;
  word_t mie;
  word_t mip;
  word_t mepc;
  word_t mcause;
  word_t mtval;
  word_t mtvec;
  word_t mcounteren;

  /* Supervisor Mode CSRs */
  word_t sstatus;
  word_t sie;
  word_t sip;
  word_t sepc;
  word_t scause;
  word_t stval;
  word_t stvec;
  word_t scounteren;

  /* User Mode CSRs */
  word_t ustatus;
  word_t uie;
  word_t uepc;
  word_t ucause;
  word_t utval;
  word_t utvec;
  word_t uip;

} MUXDEF(CONFIG_RV64, riscv64_CPU_state, riscv32_CPU_state);

// decode
typedef struct {
  uint32_t inst;
} MUXDEF(CONFIG_RV64, riscv64_ISADecodeInfo, riscv32_ISADecodeInfo);

#define isa_mmu_check(vaddr, len, type) (MMU_DIRECT)

#endif
