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

static inline word_t encode_async_intr(uint32_t vector) {
  return LOONGARCH_INTR_ASYNC_FLAG | vector;
}

static inline void loongarch_set_ecode(uint32_t ecode, uint32_t esubcode) {
  word_t estat = loongarch64_csr_read(LOONGARCH_CSR_ESTAT);
  estat &= ~(LOONGARCH_ESTAT_ECODE_MASK | LOONGARCH_ESTAT_ESUBCODE_MASK);
  estat |= ((word_t)ecode << LOONGARCH_ESTAT_ECODE_SHIFT);
  estat |= ((word_t)esubcode << LOONGARCH_ESTAT_ESUBCODE_SHIFT);
  loongarch64_csr_write(LOONGARCH_CSR_ESTAT, estat);
}

static inline vaddr_t loongarch_general_entry_base(void) {
  return loongarch64_csr_read(LOONGARCH_CSR_EENTRY) & ~0xfffu;
}

static inline vaddr_t loongarch_interrupt_entry(uint32_t vector) {
  word_t ecfg = loongarch64_csr_read(LOONGARCH_CSR_ECFG);
  uint32_t vs = (ecfg & LOONGARCH_ECFG_VS_MASK) >> LOONGARCH_ECFG_VS_SHIFT;
  vaddr_t base = loongarch_general_entry_base();

  if (vs == 0) {
    return base;
  }

  return base + (((vaddr_t)vector + 64u) << (vs + 2));
}

word_t isa_raise_intr(word_t cause, vaddr_t epc) {
  word_t crmd = loongarch64_csr_read(LOONGARCH_CSR_CRMD);
  word_t prmd = loongarch64_csr_read(LOONGARCH_CSR_PRMD);

  prmd &= ~(LOONGARCH_PRMD_PPLV_MASK | LOONGARCH_PRMD_PIE);
  prmd |= (crmd & LOONGARCH_CRMD_PLV_MASK);
  if ((crmd & LOONGARCH_CRMD_IE) != 0) {
    prmd |= LOONGARCH_PRMD_PIE;
  }

  loongarch64_csr_write(LOONGARCH_CSR_PRMD, prmd);
  loongarch64_csr_write(LOONGARCH_CSR_ERA, epc);
  loongarch64_csr_write(LOONGARCH_CSR_BADV, cpu.pc);
  loongarch64_csr_write(LOONGARCH_CSR_CRMD,
      crmd & ~(LOONGARCH_CRMD_PLV_MASK | LOONGARCH_CRMD_IE));

  if ((cause & LOONGARCH_INTR_ASYNC_FLAG) != 0) {
    uint32_t vector = (uint32_t)(cause & LOONGARCH_INTR_VECTOR_MASK);
    loongarch_set_ecode(LOONGARCH_ECODE_INT, 0);
    return loongarch_interrupt_entry(vector);
  }

  loongarch_set_ecode((uint32_t)cause, 0);
  return loongarch_general_entry_base();
}

word_t isa_query_intr() {
  word_t crmd = loongarch64_csr_read(LOONGARCH_CSR_CRMD);
  word_t ecfg = loongarch64_csr_read(LOONGARCH_CSR_ECFG);
  word_t estat = loongarch64_csr_read(LOONGARCH_CSR_ESTAT);

  if ((crmd & LOONGARCH_CRMD_IE) == 0) {
    return INTR_EMPTY;
  }

  word_t pending = estat & ecfg & LOONGARCH_ECFG_LIE_MASK;
  for (uint32_t vector = 0; vector <= 12; vector++) {
    if ((pending & ((word_t)1 << vector)) != 0) {
      return encode_async_intr(vector);
    }
  }

  return INTR_EMPTY;
}
