/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __SIM_PERF_H__
#define __SIM_PERF_H__

#include <common.h>

typedef enum {
  PERF_MEM_IFETCH,
  PERF_MEM_READ,
  PERF_MEM_WRITE,
} perf_mem_type_t;

void perf_init(void);
void perf_note_mem(uint64_t addr, int len, perf_mem_type_t type);
void perf_note_branch(vaddr_t pc, bool taken, vaddr_t target, vaddr_t fallthrough);
void perf_note_interrupt(word_t cause);
void perf_note_device_poll(void);
void perf_note_commit(void);
uint64_t perf_get_estimated_cycles(void);
void perf_print_stats(void);

#endif
