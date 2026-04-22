/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __ENGINE_HYBRID_DBT_LOONGARCH_HOST_TRACE_H__
#define __ENGINE_HYBRID_DBT_LOONGARCH_HOST_TRACE_H__

#include <common.h>
#include <cpu/decode.h>
#include "ir.h"

#define LA64_HOST_TRACE_MAX_TB 8
#define LA64_HOST_TRACE_MAX_OP (LA64_HOST_TRACE_MAX_TB * 16)
#define LA64_HOST_TRACE_MAX_SLOT 16

struct la64_host_op;
struct la64_host_trace_ctx;
typedef bool (*la64_host_exec_fn_t)(const struct la64_host_op *op, struct la64_host_trace_ctx *ctx, Decode *s);

typedef struct la64_host_op {
  la64_host_exec_fn_t exec;
  la64_ir_kind_t kind;
  uint32_t inst;
  vaddr_t pc;
  vaddr_t snpc;
  vaddr_t target_pc;
  uint8_t rd;
  uint8_t rj;
  uint8_t rk;
  uint8_t rd_slot;
  uint8_t rj_slot;
  uint8_t rk_slot;
  sword_t imm;
} la64_host_op_t;

typedef struct la64_host_trace_ctx {
  word_t slots[LA64_HOST_TRACE_MAX_SLOT];
  uint32_t dirty_mask;
} la64_host_trace_ctx_t;

typedef struct {
  int start_op;
  int nr_op;
} la64_host_tb_span_t;

typedef struct {
  bool valid;
  int nr_tb;
  int nr_op;
  int nr_slot;
  bool flush_all_on_exit;
  uint32_t live_out_slot_mask;
  la64_host_tb_span_t tb_spans[LA64_HOST_TRACE_MAX_TB];
  uint8_t guest_reg_of_slot[LA64_HOST_TRACE_MAX_SLOT];
  uint8_t slot_of_reg[32];
  la64_host_op_t ops[LA64_HOST_TRACE_MAX_OP];
} la64_host_trace_t;

typedef struct {
  uint64_t total_executed;
  int nr_tb_executed;
  uint64_t executed_inst[LA64_HOST_TRACE_MAX_TB];
  vaddr_t tb_dnpc[LA64_HOST_TRACE_MAX_TB];
  uint32_t flushed_slot_count;
} la64_host_trace_result_t;

bool la64_host_trace_compile(la64_host_trace_t *host, const la64_ir_block_t * const *blocks, int nr_tb);
uint64_t la64_host_trace_exec(const la64_host_trace_t *host, int start_tb, Decode *s, uint64_t budget, la64_host_trace_result_t *result);

#endif
