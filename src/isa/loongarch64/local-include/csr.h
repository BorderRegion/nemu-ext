/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __LOONGARCH64_CSR_H__
#define __LOONGARCH64_CSR_H__

#include <isa.h>

enum {
  LOONGARCH_CSR_CRMD     = 0x0,
  LOONGARCH_CSR_PRMD     = 0x1,
  LOONGARCH_CSR_ECFG     = 0x4,
  LOONGARCH_CSR_ESTAT    = 0x5,
  LOONGARCH_CSR_ERA      = 0x6,
  LOONGARCH_CSR_BADV     = 0x7,
  LOONGARCH_CSR_EENTRY   = 0x0c,
  LOONGARCH_CSR_TICLR    = 0x44,
  LOONGARCH_CSR_TLBRENTRY = 0x88,
  LOONGARCH_CSR_TLBRBADV = 0x89,
  LOONGARCH_CSR_TLBRERA  = 0x8a,
  LOONGARCH_CSR_TLBRPRMD = 0x8f,
  LOONGARCH_CSR_DMW0     = 0x180,
  LOONGARCH_CSR_DMW1     = 0x181,
  LOONGARCH_CSR_DMW2     = 0x182,
  LOONGARCH_CSR_DMW3     = 0x183,
};

#define LOONGARCH_CRMD_PLV_MASK  0x3u
#define LOONGARCH_CRMD_IE        (1u << 2)
#define LOONGARCH_CRMD_DA        (1u << 3)
#define LOONGARCH_CRMD_PG        (1u << 4)

#define LOONGARCH_PRMD_PPLV_MASK 0x3u
#define LOONGARCH_PRMD_PIE       (1u << 2)

#define LOONGARCH_ECFG_LIE_MASK  0x1fffu
#define LOONGARCH_ECFG_VS_SHIFT  16
#define LOONGARCH_ECFG_VS_MASK   (0x7u << LOONGARCH_ECFG_VS_SHIFT)

#define LOONGARCH_ESTAT_IS_SWI0  (1u << 0)
#define LOONGARCH_ESTAT_IS_SWI1  (1u << 1)
#define LOONGARCH_ESTAT_IS_HWI0  (1u << 5)
#define LOONGARCH_ESTAT_IS_TI    (1u << 11)
#define LOONGARCH_ESTAT_IS_IPI   (1u << 12)
#define LOONGARCH_ESTAT_ECODE_SHIFT 16
#define LOONGARCH_ESTAT_ECODE_MASK  (0x3fu << LOONGARCH_ESTAT_ECODE_SHIFT)
#define LOONGARCH_ESTAT_ESUBCODE_SHIFT 22
#define LOONGARCH_ESTAT_ESUBCODE_MASK  (0x1ffu << LOONGARCH_ESTAT_ESUBCODE_SHIFT)

#define LOONGARCH_TICLR_CLR      (1u << 0)

#define LOONGARCH_ECODE_INT      0x0u
#define LOONGARCH_ECODE_PIL      0x1u
#define LOONGARCH_ECODE_PIS      0x2u
#define LOONGARCH_ECODE_PIF      0x3u
#define LOONGARCH_ECODE_ADE      0x8u
#define LOONGARCH_ECODE_ALE      0x9u
#define LOONGARCH_ECODE_SYS      0xbu
#define LOONGARCH_ECODE_BRK      0xcu
#define LOONGARCH_ECODE_INE      0xdu
#define LOONGARCH_ECODE_IPE      0xeu

#define LOONGARCH_INTR_ASYNC_FLAG   (1ull << 63)
#define LOONGARCH_INTR_VECTOR_MASK  0xffu

#define LOONGARCH_PALEN            48
#define LOONGARCH_PADDR_MASK       ((1ull << LOONGARCH_PALEN) - 1)

static inline bool loongarch64_csr_valid_idx(int idx) {
  return idx >= 0 && idx < (int)ARRLEN(cpu.csr);
}

static inline word_t loongarch64_csr_read(int idx) {
  if (!loongarch64_csr_valid_idx(idx)) {
    return 0;
  }
  switch (idx) {
    case LOONGARCH_CSR_CRMD: return cpu.csr_crmd;
    case LOONGARCH_CSR_ERA: return cpu.csr_era;
    case LOONGARCH_CSR_BADV: return cpu.csr_badv;
    default: return cpu.csr[idx];
  }
}

static inline void loongarch64_csr_write(int idx, word_t value) {
  if (!loongarch64_csr_valid_idx(idx)) {
    return;
  }
  cpu.csr[idx] = value;
  switch (idx) {
    case LOONGARCH_CSR_CRMD:
      cpu.csr_crmd = value;
      break;
    case LOONGARCH_CSR_ERA:
      cpu.csr_era = value;
      break;
    case LOONGARCH_CSR_BADV:
      cpu.csr_badv = value;
      break;
    case LOONGARCH_CSR_TICLR:
      if ((value & LOONGARCH_TICLR_CLR) != 0) {
        cpu.csr[LOONGARCH_CSR_ESTAT] &= ~LOONGARCH_ESTAT_IS_TI;
        cpu.csr[idx] = 0;
      }
      break;
    default:
      break;
  }
}

#endif
