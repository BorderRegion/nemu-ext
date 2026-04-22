/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __CPU_ENGINE_H__
#define __CPU_ENGINE_H__

#include <common.h>

struct Decode;

void engine_init(void);
void engine_start(void);
uint64_t engine_exec_once(struct Decode *s, vaddr_t pc, uint64_t budget);
void engine_dump_stats(void);
void engine_dump_tb(vaddr_t pc);
void engine_dump_ir(vaddr_t pc);
void engine_dump_trace(vaddr_t pc);

#endif
