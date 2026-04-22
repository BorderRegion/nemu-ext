/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#include "host_trace.h"
#include <cpu/cpu.h>
#include <memory/vaddr.h>
#include <sim/perf.h>
#include <string.h>

#define LA64_HOST_NO_SLOT 0xff

static inline word_t arch_reg_read(int idx) {
  return idx == 0 ? 0 : cpu.gpr[idx];
}

static inline void arch_reg_write(int idx, word_t value) {
  if (idx != 0) {
    cpu.gpr[idx] = value;
  }
}

static inline word_t ctx_read(const la64_host_trace_ctx_t *ctx, uint8_t reg, uint8_t slot) {
  if (reg == 0) {
    return 0;
  }
  if (slot != LA64_HOST_NO_SLOT) {
    return ctx->slots[slot];
  }
  return arch_reg_read(reg);
}

static inline void ctx_write(la64_host_trace_ctx_t *ctx, uint8_t reg, uint8_t slot, word_t value) {
  if (reg == 0) {
    return;
  }
  if (slot != LA64_HOST_NO_SLOT) {
    ctx->slots[slot] = value;
    ctx->dirty_mask |= (1u << slot);
    return;
  }
  arch_reg_write(reg, value);
}

static bool exec_pcaddu12i(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot, op->pc + op->imm);
  s->dnpc = op->snpc;
  return true;
}

static bool exec_addi_w(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot, SEXT((uint32_t)(ctx_read(ctx, op->rj, op->rj_slot) + op->imm), 32));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_addi_d(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot, ctx_read(ctx, op->rj, op->rj_slot) + op->imm);
  s->dnpc = op->snpc;
  return true;
}

static bool exec_add_w(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      SEXT((uint32_t)(ctx_read(ctx, op->rj, op->rj_slot) + ctx_read(ctx, op->rk, op->rk_slot)), 32));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_add_d(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      ctx_read(ctx, op->rj, op->rj_slot) + ctx_read(ctx, op->rk, op->rk_slot));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_sub_w(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      SEXT((uint32_t)(ctx_read(ctx, op->rj, op->rj_slot) - ctx_read(ctx, op->rk, op->rk_slot)), 32));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_sub_d(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      ctx_read(ctx, op->rj, op->rj_slot) - ctx_read(ctx, op->rk, op->rk_slot));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_slt(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      ((sword_t)ctx_read(ctx, op->rj, op->rj_slot) < (sword_t)ctx_read(ctx, op->rk, op->rk_slot)) ? 1 : 0);
  s->dnpc = op->snpc;
  return true;
}

static bool exec_sltu(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      (ctx_read(ctx, op->rj, op->rj_slot) < ctx_read(ctx, op->rk, op->rk_slot)) ? 1 : 0);
  s->dnpc = op->snpc;
  return true;
}

static bool exec_and(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      ctx_read(ctx, op->rj, op->rj_slot) & ctx_read(ctx, op->rk, op->rk_slot));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_or(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      ctx_read(ctx, op->rj, op->rj_slot) | ctx_read(ctx, op->rk, op->rk_slot));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_xor(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      ctx_read(ctx, op->rj, op->rj_slot) ^ ctx_read(ctx, op->rk, op->rk_slot));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_sll_w(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      SEXT((uint32_t)ctx_read(ctx, op->rj, op->rj_slot) << (ctx_read(ctx, op->rk, op->rk_slot) & 0x1f), 32));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_srl_w(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      SEXT((uint32_t)ctx_read(ctx, op->rj, op->rj_slot) >> (ctx_read(ctx, op->rk, op->rk_slot) & 0x1f), 32));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_sra_w(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      SEXT((uint32_t)((int32_t)ctx_read(ctx, op->rj, op->rj_slot) >> (ctx_read(ctx, op->rk, op->rk_slot) & 0x1f)), 32));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_ld_w(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      SEXT(vaddr_read(ctx_read(ctx, op->rj, op->rj_slot) + op->imm, 4), 32));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_ld_d(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      vaddr_read(ctx_read(ctx, op->rj, op->rj_slot) + op->imm, 8));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_ld_wu(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  ctx_write(ctx, op->rd, op->rd_slot,
      (uint32_t)vaddr_read(ctx_read(ctx, op->rj, op->rj_slot) + op->imm, 4));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_st_w(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  vaddr_write(ctx_read(ctx, op->rj, op->rj_slot) + op->imm, 4, ctx_read(ctx, op->rd, op->rd_slot));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_st_d(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  vaddr_write(ctx_read(ctx, op->rj, op->rj_slot) + op->imm, 8, ctx_read(ctx, op->rd, op->rd_slot));
  s->dnpc = op->snpc;
  return true;
}

static bool exec_beqz(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  bool taken = (ctx_read(ctx, op->rj, op->rj_slot) == 0);
  perf_note_branch(op->pc, taken, op->target_pc, op->snpc);
  s->dnpc = taken ? op->target_pc : op->snpc;
  return true;
}

static bool exec_bnez(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  bool taken = (ctx_read(ctx, op->rj, op->rj_slot) != 0);
  perf_note_branch(op->pc, taken, op->target_pc, op->snpc);
  s->dnpc = taken ? op->target_pc : op->snpc;
  return true;
}

static bool exec_beq(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  bool taken = (ctx_read(ctx, op->rj, op->rj_slot) == ctx_read(ctx, op->rd, op->rd_slot));
  perf_note_branch(op->pc, taken, op->target_pc, op->snpc);
  s->dnpc = taken ? op->target_pc : op->snpc;
  return true;
}

static bool exec_bne(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  bool taken = (ctx_read(ctx, op->rj, op->rj_slot) != ctx_read(ctx, op->rd, op->rd_slot));
  perf_note_branch(op->pc, taken, op->target_pc, op->snpc);
  s->dnpc = taken ? op->target_pc : op->snpc;
  return true;
}

static bool exec_blt(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  bool taken = ((sword_t)ctx_read(ctx, op->rj, op->rj_slot) < (sword_t)ctx_read(ctx, op->rd, op->rd_slot));
  perf_note_branch(op->pc, taken, op->target_pc, op->snpc);
  s->dnpc = taken ? op->target_pc : op->snpc;
  return true;
}

static bool exec_bge(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  bool taken = ((sword_t)ctx_read(ctx, op->rj, op->rj_slot) >= (sword_t)ctx_read(ctx, op->rd, op->rd_slot));
  perf_note_branch(op->pc, taken, op->target_pc, op->snpc);
  s->dnpc = taken ? op->target_pc : op->snpc;
  return true;
}

static bool exec_bltu(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  bool taken = (ctx_read(ctx, op->rj, op->rj_slot) < ctx_read(ctx, op->rd, op->rd_slot));
  perf_note_branch(op->pc, taken, op->target_pc, op->snpc);
  s->dnpc = taken ? op->target_pc : op->snpc;
  return true;
}

static bool exec_bgeu(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  bool taken = (ctx_read(ctx, op->rj, op->rj_slot) >= ctx_read(ctx, op->rd, op->rd_slot));
  perf_note_branch(op->pc, taken, op->target_pc, op->snpc);
  s->dnpc = taken ? op->target_pc : op->snpc;
  return true;
}

static bool exec_b(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  (void)ctx;
  perf_note_branch(op->pc, true, op->target_pc, op->snpc);
  s->dnpc = op->target_pc;
  return true;
}

static bool exec_bl(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  perf_note_branch(op->pc, true, op->target_pc, op->snpc);
  ctx_write(ctx, op->rd, op->rd_slot, op->snpc);
  s->dnpc = op->target_pc;
  return true;
}

static bool exec_jirl(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  vaddr_t target = ctx_read(ctx, op->rj, op->rj_slot) + op->imm;
  perf_note_branch(op->pc, true, target, op->snpc);
  ctx_write(ctx, op->rd, op->rd_slot, op->snpc);
  s->dnpc = target;
  return true;
}

static bool exec_break(const la64_host_op_t *op, la64_host_trace_ctx_t *ctx, Decode *s) {
  if ((op->imm & 0x7fffu) == 0) {
    NEMUTRAP(op->pc, ctx_read(ctx, 4, LA64_HOST_NO_SLOT));
    return true;
  }
  s->dnpc = isa_raise_intr(0xcu, op->pc);
  return true;
}

static la64_host_exec_fn_t la64_host_exec_for_kind(la64_ir_kind_t kind) {
  switch (kind) {
    case LA64_IR_KIND_PCADDU12I: return exec_pcaddu12i;
    case LA64_IR_KIND_ADDI_W: return exec_addi_w;
    case LA64_IR_KIND_ADDI_D: return exec_addi_d;
    case LA64_IR_KIND_ADD_W: return exec_add_w;
    case LA64_IR_KIND_ADD_D: return exec_add_d;
    case LA64_IR_KIND_SUB_W: return exec_sub_w;
    case LA64_IR_KIND_SUB_D: return exec_sub_d;
    case LA64_IR_KIND_SLT: return exec_slt;
    case LA64_IR_KIND_SLTU: return exec_sltu;
    case LA64_IR_KIND_AND: return exec_and;
    case LA64_IR_KIND_OR: return exec_or;
    case LA64_IR_KIND_XOR: return exec_xor;
    case LA64_IR_KIND_SLL_W: return exec_sll_w;
    case LA64_IR_KIND_SRL_W: return exec_srl_w;
    case LA64_IR_KIND_SRA_W: return exec_sra_w;
    case LA64_IR_KIND_LD_W: return exec_ld_w;
    case LA64_IR_KIND_LD_D: return exec_ld_d;
    case LA64_IR_KIND_LD_WU: return exec_ld_wu;
    case LA64_IR_KIND_ST_W: return exec_st_w;
    case LA64_IR_KIND_ST_D: return exec_st_d;
    case LA64_IR_KIND_BEQZ: return exec_beqz;
    case LA64_IR_KIND_BNEZ: return exec_bnez;
    case LA64_IR_KIND_BEQ: return exec_beq;
    case LA64_IR_KIND_BNE: return exec_bne;
    case LA64_IR_KIND_BLT: return exec_blt;
    case LA64_IR_KIND_BGE: return exec_bge;
    case LA64_IR_KIND_BLTU: return exec_bltu;
    case LA64_IR_KIND_BGEU: return exec_bgeu;
    case LA64_IR_KIND_B: return exec_b;
    case LA64_IR_KIND_BL: return exec_bl;
    case LA64_IR_KIND_JIRL: return exec_jirl;
    case LA64_IR_KIND_BREAK: return exec_break;
    default: return NULL;
  }
}

static bool reserve_slot(la64_host_trace_t *host, uint8_t reg) {
  if (reg == 0) {
    return true;
  }
  if (host->slot_of_reg[reg] != LA64_HOST_NO_SLOT) {
    return true;
  }
  if (host->nr_slot >= LA64_HOST_TRACE_MAX_SLOT) {
    return false;
  }
  host->slot_of_reg[reg] = host->nr_slot;
  host->guest_reg_of_slot[host->nr_slot] = reg;
  host->nr_slot++;
  return true;
}

static bool build_reg_map(la64_host_trace_t *host, const la64_ir_block_t * const *blocks, int nr_tb) {
  memset(host->slot_of_reg, LA64_HOST_NO_SLOT, sizeof(host->slot_of_reg));
  host->nr_slot = 0;

  for (int t = 0; t < nr_tb; t++) {
    const la64_ir_block_t *block = blocks[t];
    for (int i = 0; i < block->nr_inst; i++) {
      const la64_ir_inst_t *ir = &block->insts[i];
      if (!reserve_slot(host, ir->rj) || !reserve_slot(host, ir->rk)) {
        return false;
      }
      if (ir->writes_rd && !reserve_slot(host, ir->rd)) {
        return false;
      }
      if (ir->kind == LA64_IR_KIND_BEQ || ir->kind == LA64_IR_KIND_BNE ||
          ir->kind == LA64_IR_KIND_BLT || ir->kind == LA64_IR_KIND_BGE ||
          ir->kind == LA64_IR_KIND_BLTU || ir->kind == LA64_IR_KIND_BGEU) {
        if (!reserve_slot(host, ir->rd)) {
          return false;
        }
      }
      if ((ir->kind == LA64_IR_KIND_ST_W || ir->kind == LA64_IR_KIND_ST_D) && !reserve_slot(host, ir->rd)) {
        return false;
      }
      if (ir->kind == LA64_IR_KIND_BL && !reserve_slot(host, 1)) {
        return false;
      }
    }
  }

  return true;
}

static bool bind_host_op(la64_host_op_t *op, const la64_host_trace_t *host, const la64_ir_inst_t *ir) {
  memset(op, 0, sizeof(*op));
  op->exec = la64_host_exec_for_kind(ir->kind);
  if (op->exec == NULL) {
    return false;
  }

  op->kind = ir->kind;
  op->inst = ir->inst;
  op->pc = ir->pc;
  op->snpc = ir->pc + 4;
  op->target_pc = ir->pc + ir->imm;
  op->rd = ir->rd;
  op->rj = ir->rj;
  op->rk = ir->rk;
  op->rd_slot = host->slot_of_reg[ir->rd];
  op->rj_slot = host->slot_of_reg[ir->rj];
  op->rk_slot = host->slot_of_reg[ir->rk];
  op->imm = ir->imm;

  if (ir->kind == LA64_IR_KIND_BL) {
    op->rd = 1;
    op->rd_slot = host->slot_of_reg[1];
  }

  return true;
}

static void init_ctx(const la64_host_trace_t *host, la64_host_trace_ctx_t *ctx) {
  memset(ctx, 0, sizeof(*ctx));
  for (int i = 0; i < host->nr_slot; i++) {
    ctx->slots[i] = arch_reg_read(host->guest_reg_of_slot[i]);
  }
}

static uint32_t flush_ctx(const la64_host_trace_t *host, const la64_host_trace_ctx_t *ctx) {
  uint32_t flushed = 0;
  uint32_t mask = ctx->dirty_mask;
  if (!host->flush_all_on_exit) {
    mask &= host->live_out_slot_mask;
  }

  for (int i = 0; i < host->nr_slot; i++) {
    if (mask & (1u << i)) {
      arch_reg_write(host->guest_reg_of_slot[i], ctx->slots[i]);
      flushed++;
    }
  }
  arch_reg_write(0, 0);
  return flushed;
}

static int find_tb_index_by_pc(const la64_host_trace_t *host, vaddr_t pc) {
  for (int t = 0; t < host->nr_tb; t++) {
    const la64_host_tb_span_t *span = &host->tb_spans[t];
    if (span->nr_op <= 0) {
      continue;
    }
    if (host->ops[span->start_op].pc == pc) {
      return t;
    }
  }
  return -1;
}

bool la64_host_trace_compile(la64_host_trace_t *host, const la64_ir_block_t * const *blocks, int nr_tb) {
  memset(host, 0, sizeof(*host));

  if (nr_tb <= 0 || nr_tb > LA64_HOST_TRACE_MAX_TB) {
    return false;
  }
  if (!build_reg_map(host, blocks, nr_tb)) {
    return false;
  }

  host->nr_tb = nr_tb;
  for (int t = 0; t < nr_tb; t++) {
    const la64_ir_block_t *block = blocks[t];
    if (block == NULL) {
      return false;
    }

    host->tb_spans[t].start_op = host->nr_op;
    host->tb_spans[t].nr_op = block->nr_inst;
    if (block->nr_inst <= 0 || host->nr_op + block->nr_inst > LA64_HOST_TRACE_MAX_OP) {
      return false;
    }

    for (int i = 0; i < block->nr_inst; i++) {
      if (!bind_host_op(&host->ops[host->nr_op++], host, &block->insts[i])) {
        return false;
      }
    }
  }

  host->valid = true;
  return true;
}

uint64_t la64_host_trace_exec(const la64_host_trace_t *host, int start_tb, Decode *s, uint64_t budget, la64_host_trace_result_t *result) {
  la64_host_trace_ctx_t ctx;
  int current_tb = start_tb;
  memset(result, 0, sizeof(*result));

  if (!host->valid || budget == 0 || start_tb < 0 || start_tb >= host->nr_tb) {
    return 0;
  }

  init_ctx(host, &ctx);

  while (current_tb >= 0 && current_tb < host->nr_tb && result->total_executed < budget) {
    const la64_host_tb_span_t *span = &host->tb_spans[current_tb];
    uint64_t remaining = budget - result->total_executed;
    uint64_t limit = remaining < (uint64_t)span->nr_op ? remaining : (uint64_t)span->nr_op;
    if (limit == 0) {
      break;
    }

    uint64_t executed_tb = 0;
    for (uint64_t i = 0; i < limit; i++) {
      const la64_host_op_t *op = &host->ops[span->start_op + i];
      s->pc = op->pc;
      s->snpc = op->snpc;
      s->isa.inst = op->inst;
      s->dnpc = op->snpc;

      if (!op->exec(op, &ctx, s)) {
        result->flushed_slot_count += flush_ctx(host, &ctx);
        return result->total_executed;
      }

      cpu.pc = s->dnpc;
      result->total_executed++;
      executed_tb++;

      if (nemu_state.state != NEMU_RUNNING) {
        break;
      }
      if (i + 1 >= limit) {
        break;
      }
      if (cpu.pc != host->ops[span->start_op + i + 1].pc) {
        break;
      }
    }

    result->executed_inst[current_tb] += executed_tb;
    result->tb_dnpc[current_tb] = s->dnpc;
    if (executed_tb > 0) {
      int seen = current_tb + 1;
      if (seen > result->nr_tb_executed) {
        result->nr_tb_executed = seen;
      }
    }

    if (nemu_state.state != NEMU_RUNNING || result->total_executed >= budget) {
      break;
    }

    int next_tb = find_tb_index_by_pc(host, s->dnpc);
    if (next_tb < 0) {
      break;
    }
    current_tb = next_tb;
  }

  result->flushed_slot_count += flush_ctx(host, &ctx);
  return result->total_executed;
}
