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

/* RISC-V Exception Codes */
#define EXCP_INST_MISALIGNED  0
#define EXCP_INST_ACCESS_FAULT 1
#define EXCP_ILLEGAL_INST     2
#define EXCP_BREAKPOINT       3
#define EXCP_LOAD_MISALIGNED  4
#define EXCP_LOAD_ACCESS_FAULT 5
#define EXCP_STORE_MISALIGNED 6
#define EXCP_STORE_ACCESS_FAULT 7
#define EXCP_ECALL_U          8
#define EXCP_ECALL_S          9
#define EXCP_ECALL_M          11
#define EXCP_INST_PAGE_FAULT   12
#define EXCP_LOAD_PAGE_FAULT  13
#define EXCP_STORE_PAGE_FAULT 15

/* RISC-V Interrupt Codes */
#define EXCP_M_SOFTWARE       3
#define EXCP_M_TIMER          7
#define EXCP_M_EXTERNAL      11
#define EXCP_S_SOFTWARE       1
#define EXCP_S_TIMER          5
#define EXCP_S_EXTERNAL       9

#define MSTATUS_MIE   0x00000008u
#define MSTATUS_MPIE  0x00000080u
#define MSTATUS_MPP   0x00001800u
#define MIP_MSIP      0x00000008u
#define MIP_MTIP      0x00000080u
#define MIP_MEIP      0x00000800u

word_t isa_raise_intr(word_t NO, vaddr_t epc) {
  word_t cause = NO & 0x7fffffffu;
  bool is_async = (NO >> 31) != 0;

  /* Save the exception PC and cause */
  cpu.mepc = epc;
  cpu.mcause = NO;
  cpu.mtval = 0;

  /* Save MIE into MPIE, force machine mode and disable interrupts. */
  if (cpu.mstatus & MSTATUS_MIE) {
    cpu.mstatus |= MSTATUS_MPIE;
  } else {
    cpu.mstatus &= ~MSTATUS_MPIE;
  }
  cpu.mstatus = (cpu.mstatus & ~MSTATUS_MPP) | MSTATUS_MPP;
  cpu.mstatus &= ~MSTATUS_MIE;

  /* Determine trap vector based on mtvec mode */
  word_t mtvec = cpu.mtvec;
  word_t base = mtvec & ~0x3;
  word_t mode = mtvec & 0x3;

  if (mode == 1 && is_async) {
    return base + cause * 4;
  }

  return base;
}

word_t isa_query_intr() {
  /* Check for pending interrupts */
  word_t mip = cpu.mip;
  word_t mie = cpu.mie;
  word_t mstatus = cpu.mstatus;

  /* Check if interrupts are enabled */
  if (!(mstatus & MSTATUS_MIE)) {
    return INTR_EMPTY;
  }

  /* Check for machine external interrupt */
  if ((mip & MIP_MEIP) && (mie & MIP_MEIP)) {
    return EXCP_M_EXTERNAL + 0x80000000;  /* Set high bit for async interrupt */
  }

  /* Check for machine timer interrupt */
  if ((mip & MIP_MTIP) && (mie & MIP_MTIP)) {
    return EXCP_M_TIMER + 0x80000000;
  }

  /* Check for machine software interrupt */
  if ((mip & MIP_MSIP) && (mie & MIP_MSIP)) {
    return EXCP_M_SOFTWARE + 0x80000000;
  }

  return INTR_EMPTY;
}
