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
#include <memory/paddr.h>
#include <sim/perf.h>

word_t vaddr_ifetch(vaddr_t addr, int len) {
  perf_note_mem(addr, len, PERF_MEM_IFETCH);
  int mmu_mode = isa_mmu_check(addr, len, MEM_TYPE_IFETCH);
  if (mmu_mode == MMU_DIRECT) {
    return paddr_read(addr, len);
  }
  if (mmu_mode == MMU_TRANSLATE) {
    return paddr_read(isa_mmu_translate(addr, len, MEM_TYPE_IFETCH), len);
  }
  panic("MMU failure on ifetch at " FMT_WORD, addr);
}

word_t vaddr_read(vaddr_t addr, int len) {
  perf_note_mem(addr, len, PERF_MEM_READ);
  int mmu_mode = isa_mmu_check(addr, len, MEM_TYPE_READ);
  if (mmu_mode == MMU_DIRECT) {
    return paddr_read(addr, len);
  }
  if (mmu_mode == MMU_TRANSLATE) {
    return paddr_read(isa_mmu_translate(addr, len, MEM_TYPE_READ), len);
  }
  panic("MMU failure on read at " FMT_WORD, addr);
}

void vaddr_write(vaddr_t addr, int len, word_t data) {
  perf_note_mem(addr, len, PERF_MEM_WRITE);
  int mmu_mode = isa_mmu_check(addr, len, MEM_TYPE_WRITE);
  if (mmu_mode == MMU_DIRECT) {
    paddr_write(addr, len, data);
    return;
  }
  if (mmu_mode == MMU_TRANSLATE) {
    paddr_write(isa_mmu_translate(addr, len, MEM_TYPE_WRITE), len, data);
    return;
  }
  panic("MMU failure on write at " FMT_WORD, addr);
}
