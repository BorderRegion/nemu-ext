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
#include <memory/vaddr.h>
#include <memory/paddr.h>

/* TLB Entry */
typedef struct {
  word_t vaddr;      /* Virtual page number */
  word_t paddr;      /* Physical page number */
  word_t size;       /* Page size */
  word_t attr;       /* Access attributes */
} tlb_entry_t;

#define TLB_SIZE 16

static tlb_entry_t tlb[TLB_SIZE];

/* Initialize TLB */
void loongarch64_mmu_init(void) {
  for (int i = 0; i < TLB_SIZE; i++) {
    tlb[i].vaddr = 0;
    tlb[i].paddr = 0;
    tlb[i].size = 0;
    tlb[i].attr = 0;
  }
}

static paddr_t tlb_lookup(vaddr_t vaddr) {
  word_t vpn = vaddr >> 12;  /* Virtual page number */

  for (int i = 0; i < TLB_SIZE; i++) {
    if (tlb[i].vaddr == vpn && tlb[i].size == 0x1000) {
      /* TLB hit */
      word_t offset = vaddr & 0xfff;
      return tlb[i].paddr + offset;
    }
  }

  /* Page-table mode is not implemented yet. Preserve the old fallback
   * behavior so the current bring-up workloads keep running, but let direct
   * mapping windows take priority when configured.
   */
  return (paddr_t)(vaddr & LOONGARCH_PADDR_MASK);
}

static inline word_t current_plv(void) {
  return loongarch64_csr_read(LOONGARCH_CSR_CRMD) & LOONGARCH_CRMD_PLV_MASK;
}

static bool dmw_hit(word_t dmw, vaddr_t vaddr, word_t plv) {
  if ((dmw & (1u << plv)) == 0) {
    return false;
  }
  return ((vaddr >> 60) & 0xfu) == ((dmw >> 60) & 0xfu);
}

int isa_mmu_check(vaddr_t vaddr, int len, int type) {
  (void)vaddr;
  (void)len;
  (void)type;

  word_t crmd = loongarch64_csr_read(LOONGARCH_CSR_CRMD);
  bool da = (crmd & LOONGARCH_CRMD_DA) != 0;
  bool pg = (crmd & LOONGARCH_CRMD_PG) != 0;

  if (da && !pg) {
    return MMU_DIRECT;
  }
  if (!da && pg) {
    return MMU_TRANSLATE;
  }
  return MMU_FAIL;
}

paddr_t isa_mmu_translate(vaddr_t vaddr, int len, int type) {
  (void)len;
  (void)type;

  word_t plv = current_plv();
  static const int dmw_regs[] = {
    LOONGARCH_CSR_DMW0,
    LOONGARCH_CSR_DMW1,
    LOONGARCH_CSR_DMW2,
    LOONGARCH_CSR_DMW3,
  };

  for (size_t i = 0; i < ARRLEN(dmw_regs); i++) {
    word_t dmw = loongarch64_csr_read(dmw_regs[i]);
    if (dmw_hit(dmw, vaddr, plv)) {
      return (paddr_t)(vaddr & LOONGARCH_PADDR_MASK);
    }
  }

  return tlb_lookup(vaddr);
}
