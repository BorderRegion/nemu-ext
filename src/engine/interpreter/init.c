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

#include <cpu/cpu.h>
#include <cpu/decode.h>
#include <cpu/engine.h>

void sdb_mainloop();

void engine_init(void) {
}

void engine_start() {
#ifdef CONFIG_TARGET_AM
  cpu_exec(-1);
#else
  /* Receive commands from user. */
  sdb_mainloop();
#endif
}

uint64_t engine_exec_once(Decode *s, vaddr_t pc, uint64_t budget) {
  (void)pc;
  (void)budget;
  isa_exec_once(s);
  return 1;
}

void engine_dump_stats(void) {
  printf("engine: interpreter\n");
  printf("dispatch model: single-instruction interpreter\n");
}

void engine_dump_tb(vaddr_t pc) {
  printf("engine: interpreter\n");
  printf("no translation block cache for " FMT_WORD "\n", pc);
}

void engine_dump_ir(vaddr_t pc) {
  printf("engine: interpreter\n");
  printf("no lowered IR for " FMT_WORD "\n", pc);
}

void engine_dump_trace(vaddr_t pc) {
  printf("engine: interpreter\n");
  printf("no hot trace for " FMT_WORD "\n", pc);
}
