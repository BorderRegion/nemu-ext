/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __ENGINE_HYBRID_DBT_TB_CACHE_H__
#define __ENGINE_HYBRID_DBT_TB_CACHE_H__

#include <common.h>
#include <isa.h>
#include "loongarch/host_trace.h"

struct Decode;
struct la64_ir_block;
struct hybrid_trace;

typedef struct {
  vaddr_t pc;
  vaddr_t snpc;
  uint32_t inst;
  loongarch64_InsnInfo info;
} hybrid_la64_guest_inst_t;

typedef enum {
  HYBRID_TB_EXIT_NONE,
  HYBRID_TB_EXIT_FALLTHROUGH,
  HYBRID_TB_EXIT_COND_BRANCH,
  HYBRID_TB_EXIT_DIRECT_JUMP,
  HYBRID_TB_EXIT_INDIRECT_JUMP,
  HYBRID_TB_EXIT_TRAP,
} hybrid_tb_exit_kind_t;

typedef struct hybrid_tb {
  vaddr_t guest_pc;
  vaddr_t last_exit_pc;
  uint64_t exec_count;
  uint64_t guest_inst_exec_count;
  uint64_t trace_exec_count;
  uint64_t fallthrough_count;
  uint64_t taken_count;
  uint64_t direct_jump_count;
  int nr_guest_inst;
  bool hot;
  bool translated;
  hybrid_tb_exit_kind_t exit_kind;
  vaddr_t fallthrough_pc;
  vaddr_t taken_pc;
  vaddr_t direct_target_pc;
  struct la64_ir_block *ir;
  struct hybrid_trace *trace;
  struct hybrid_trace *preferred_trace;
  int preferred_trace_entry;
  struct hybrid_tb *fallthrough_tb;
  struct hybrid_tb *taken_tb;
  struct hybrid_tb *direct_target_tb;
  hybrid_la64_guest_inst_t guest_inst[16];
  struct hybrid_tb *next;
} hybrid_tb_t;

typedef struct hybrid_trace {
  vaddr_t head_pc;
  uint64_t exec_count;
  int nr_tb;
  int nr_guest_inst;
  hybrid_tb_t *tbs[8];
  la64_host_trace_t host;
} hybrid_trace_t;

void hybrid_tb_cache_init(void);
hybrid_tb_t *hybrid_tb_lookup(vaddr_t pc);
hybrid_tb_t *hybrid_tb_get_or_create(vaddr_t pc);
void hybrid_tb_note_exec(hybrid_tb_t *tb, const struct Decode *s, uint64_t count);
void hybrid_tb_dump(vaddr_t pc);
void hybrid_tb_dump_ir(vaddr_t pc);
hybrid_trace_t *hybrid_trace_lookup(vaddr_t pc, int *entry_idx);
void hybrid_trace_dump(vaddr_t pc);

#endif
