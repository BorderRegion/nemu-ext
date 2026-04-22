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
#if defined(CONFIG_ISA_loongarch64)
#include "local-include/csr.h"
#endif
#include <device/intr.h>

#if defined(CONFIG_ISA_loongarch64)
#else
#define MIP_MSIP 0x00000008u
#define MIP_MTIP 0x00000080u
#define MIP_MEIP 0x00000800u
#endif

static inline void set_pending(word_t mask) {
#if defined(CONFIG_ISA_loongarch64)
  loongarch64_csr_write(LOONGARCH_CSR_ESTAT,
      loongarch64_csr_read(LOONGARCH_CSR_ESTAT) | mask);
#else
  cpu.mip |= mask;
#endif
}

static inline void clear_pending(word_t mask) {
#if defined(CONFIG_ISA_loongarch64)
  loongarch64_csr_write(LOONGARCH_CSR_ESTAT,
      loongarch64_csr_read(LOONGARCH_CSR_ESTAT) & ~mask);
#else
  cpu.mip &= ~mask;
#endif
}

void dev_raise_intr() {
  dev_raise_ext_intr();
}

void dev_raise_ext_intr() {
#if defined(CONFIG_ISA_loongarch64)
  set_pending(LOONGARCH_ESTAT_IS_HWI0);
#else
  set_pending(MIP_MEIP);
#endif
}

void dev_raise_timer_intr() {
#if defined(CONFIG_ISA_loongarch64)
  set_pending(LOONGARCH_ESTAT_IS_TI);
#else
  set_pending(MIP_MTIP);
#endif
}

void dev_raise_sw_intr() {
#if defined(CONFIG_ISA_loongarch64)
  set_pending(LOONGARCH_ESTAT_IS_SWI0);
#else
  set_pending(MIP_MSIP);
#endif
}

void dev_lower_ext_intr() {
#if defined(CONFIG_ISA_loongarch64)
  clear_pending(LOONGARCH_ESTAT_IS_HWI0);
#else
  clear_pending(MIP_MEIP);
#endif
}

void dev_lower_timer_intr() {
#if defined(CONFIG_ISA_loongarch64)
  clear_pending(LOONGARCH_ESTAT_IS_TI);
#else
  clear_pending(MIP_MTIP);
#endif
}

void dev_lower_sw_intr() {
#if defined(CONFIG_ISA_loongarch64)
  clear_pending(LOONGARCH_ESTAT_IS_SWI0);
#else
  clear_pending(MIP_MSIP);
#endif
}
