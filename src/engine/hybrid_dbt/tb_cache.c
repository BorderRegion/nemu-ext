/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#include "tb_cache.h"
#include "loongarch/ir.h"
#include "runtime.h"
#include <cpu/ifetch.h>
#include <isa.h>
#include <frontend.h>
#include <cpu/decode.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define HYBRID_TB_HASH_SIZE 256
#define HYBRID_TB_HOT_THRESHOLD 2u
#define HYBRID_TRACE_MAX_TB 8

static hybrid_tb_t *tb_hash[HYBRID_TB_HASH_SIZE];

static void hybrid_tb_unbind_preferred_trace(hybrid_tb_t *tb, hybrid_trace_t *trace) {
  if (tb != NULL && tb->preferred_trace == trace) {
    tb->preferred_trace = NULL;
    tb->preferred_trace_entry = -1;
  }
}

static void hybrid_tb_bind_preferred_trace(hybrid_tb_t *tb, hybrid_trace_t *trace, int entry_idx) {
  if (tb == NULL || trace == NULL || entry_idx < 0 || entry_idx >= trace->nr_tb) {
    return;
  }

  if (tb->preferred_trace == NULL) {
    tb->preferred_trace = trace;
    tb->preferred_trace_entry = entry_idx;
    return;
  }

  const hybrid_trace_t *cur = tb->preferred_trace;
  if (trace->nr_tb > cur->nr_tb ||
      (trace->nr_tb == cur->nr_tb && trace->exec_count >= cur->exec_count)) {
    tb->preferred_trace = trace;
    tb->preferred_trace_entry = entry_idx;
  }
}

static const char *la64_class_name(loongarch64_InsnClass iclass) {
  switch (iclass) {
    case LA64_CLASS_ALU: return "alu";
    case LA64_CLASS_LOAD: return "load";
    case LA64_CLASS_STORE: return "store";
    case LA64_CLASS_BRANCH: return "branch";
    case LA64_CLASS_JUMP: return "jump";
    case LA64_CLASS_SYSTEM: return "system";
    default: return "invalid";
  }
}

static const char *tb_exit_kind_name(hybrid_tb_exit_kind_t kind) {
  switch (kind) {
    case HYBRID_TB_EXIT_NONE: return "none";
    case HYBRID_TB_EXIT_FALLTHROUGH: return "fallthrough";
    case HYBRID_TB_EXIT_COND_BRANCH: return "cond_branch";
    case HYBRID_TB_EXIT_DIRECT_JUMP: return "direct_jump";
    case HYBRID_TB_EXIT_INDIRECT_JUMP: return "indirect_jump";
    case HYBRID_TB_EXIT_TRAP: return "trap";
    default: return "unknown";
  }
}

static la64_ir_exit_kind_t to_ir_exit_kind(hybrid_tb_exit_kind_t kind) {
  switch (kind) {
    case HYBRID_TB_EXIT_FALLTHROUGH: return LA64_IR_EXIT_FALLTHROUGH;
    case HYBRID_TB_EXIT_COND_BRANCH: return LA64_IR_EXIT_COND_BRANCH;
    case HYBRID_TB_EXIT_DIRECT_JUMP: return LA64_IR_EXIT_DIRECT_JUMP;
    case HYBRID_TB_EXIT_INDIRECT_JUMP: return LA64_IR_EXIT_INDIRECT_JUMP;
    case HYBRID_TB_EXIT_TRAP: return LA64_IR_EXIT_TRAP;
    default: return LA64_IR_EXIT_NONE;
  }
}

#ifndef CONFIG_DIFFTEST
static uint32_t la64_ir_used_reg_mask(const la64_ir_inst_t *ir) {
  uint32_t mask = 0;
  switch (ir->kind) {
    case LA64_IR_KIND_PCADDU12I:
    case LA64_IR_KIND_B:
    case LA64_IR_KIND_BL:
    case LA64_IR_KIND_ERTN:
    case LA64_IR_KIND_BREAK:
    case LA64_IR_KIND_SYSCALL:
      break;
    case LA64_IR_KIND_ADDI_W:
    case LA64_IR_KIND_LD_W:
    case LA64_IR_KIND_BEQZ:
    case LA64_IR_KIND_BNEZ:
    case LA64_IR_KIND_JIRL:
      if (ir->rj != 0) mask |= (1u << ir->rj);
      break;
    case LA64_IR_KIND_ST_W:
      if (ir->rj != 0) mask |= (1u << ir->rj);
      if (ir->rd != 0) mask |= (1u << ir->rd);
      break;
    case LA64_IR_KIND_BEQ:
    case LA64_IR_KIND_BNE:
    case LA64_IR_KIND_BLT:
    case LA64_IR_KIND_BGE:
    case LA64_IR_KIND_BLTU:
    case LA64_IR_KIND_BGEU:
      if (ir->rj != 0) mask |= (1u << ir->rj);
      if (ir->rd != 0) mask |= (1u << ir->rd);
      break;
    default:
      if (ir->rj != 0) mask |= (1u << ir->rj);
      if (ir->rk != 0) mask |= (1u << ir->rk);
      break;
  }
  return mask;
}

static uint32_t hybrid_tb_livein_reg_mask(const hybrid_tb_t *tb) {
  uint32_t livein = 0;
  uint32_t defined = 0;

  if (tb == NULL || tb->ir == NULL) {
    return 0;
  }

  for (int i = 0; i < tb->ir->nr_inst; i++) {
    const la64_ir_inst_t *ir = &tb->ir->insts[i];
    uint32_t used = la64_ir_used_reg_mask(ir);
    livein |= used & ~defined;

    if (ir->writes_rd && ir->rd != 0) {
      defined |= (1u << ir->rd);
    }
    if (ir->kind == LA64_IR_KIND_BL) {
      defined |= (1u << 1);
    }
  }

  return livein;
}

static bool trace_contains_tb(const hybrid_trace_t *trace, const hybrid_tb_t *tb) {
  for (int i = 0; i < trace->nr_tb; i++) {
    if (trace->tbs[i] == tb) {
      return true;
    }
  }
  return false;
}

static void hybrid_trace_note_exit_liveout(hybrid_trace_t *trace, hybrid_tb_t *tb, vaddr_t target_pc) {
  hybrid_tb_t *succ = hybrid_tb_lookup(target_pc);
  if (succ != NULL && trace_contains_tb(trace, succ)) {
    return;
  }
  if (succ == NULL) {
    succ = hybrid_tb_get_or_create(target_pc);
  }
  if (succ == NULL) {
    trace->host.flush_all_on_exit = true;
    return;
  }

  uint32_t livein_regs = hybrid_tb_livein_reg_mask(succ);
  for (int reg = 1; reg < 32; reg++) {
    if ((livein_regs & (1u << reg)) == 0) {
      continue;
    }
    uint8_t slot = trace->host.slot_of_reg[reg];
    if (slot != 0xff) {
      trace->host.live_out_slot_mask |= (1u << slot);
    }
  }
}

static void hybrid_trace_finalize_liveout(hybrid_trace_t *trace) {
  trace->host.flush_all_on_exit = false;
  trace->host.live_out_slot_mask = 0;

  for (int i = 0; i < trace->nr_tb; i++) {
    hybrid_tb_t *tb = trace->tbs[i];
    hybrid_tb_t *next_tb = (i + 1 < trace->nr_tb) ? trace->tbs[i + 1] : NULL;
    vaddr_t next_pc = next_tb != NULL ? next_tb->guest_pc : 0;

    switch (tb->exit_kind) {
      case HYBRID_TB_EXIT_FALLTHROUGH:
        if (tb->fallthrough_pc != next_pc) {
          hybrid_trace_note_exit_liveout(trace, tb, tb->fallthrough_pc);
        }
        break;
      case HYBRID_TB_EXIT_COND_BRANCH:
        if (tb->fallthrough_pc != next_pc) {
          hybrid_trace_note_exit_liveout(trace, tb, tb->fallthrough_pc);
        }
        if (tb->taken_pc != next_pc) {
          hybrid_trace_note_exit_liveout(trace, tb, tb->taken_pc);
        }
        break;
      case HYBRID_TB_EXIT_DIRECT_JUMP:
        if (tb->direct_target_pc != next_pc) {
          hybrid_trace_note_exit_liveout(trace, tb, tb->direct_target_pc);
        }
        break;
      case HYBRID_TB_EXIT_INDIRECT_JUMP:
      case HYBRID_TB_EXIT_TRAP:
        trace->host.flush_all_on_exit = true;
        break;
      default:
        break;
    }
  }

  if (trace->host.flush_all_on_exit) {
    trace->host.live_out_slot_mask = 0;
  }
}
#endif

static hybrid_tb_t *hybrid_tb_preferred_successor(hybrid_tb_t *tb) {
  switch (tb->exit_kind) {
    case HYBRID_TB_EXIT_FALLTHROUGH:
      return tb->fallthrough_count > 0 ? tb->fallthrough_tb : NULL;
    case HYBRID_TB_EXIT_COND_BRANCH:
      if (tb->taken_count > tb->fallthrough_count) {
        return tb->taken_tb != NULL ? tb->taken_tb : tb->fallthrough_tb;
      }
      if (tb->fallthrough_count > tb->taken_count) {
        return tb->fallthrough_tb != NULL ? tb->fallthrough_tb : tb->taken_tb;
      }
      if (tb->last_exit_pc == tb->taken_pc && tb->taken_tb != NULL) {
        return tb->taken_tb;
      }
      if (tb->last_exit_pc == tb->fallthrough_pc && tb->fallthrough_tb != NULL) {
        return tb->fallthrough_tb;
      }
      return tb->taken_tb != NULL ? tb->taken_tb : tb->fallthrough_tb;
    case HYBRID_TB_EXIT_DIRECT_JUMP:
      return tb->direct_jump_count > 0 ? tb->direct_target_tb : NULL;
    default:
      return NULL;
  }
}

static void hybrid_tb_refresh_trace(hybrid_tb_t *root) {
  hybrid_tb_t *old_tbs[HYBRID_TRACE_MAX_TB] = {};
  int old_nr_tb = 0;
  bool compiled_before = false;
  if (root->trace == NULL) {
    root->trace = calloc(1, sizeof(*root->trace));
    assert(root->trace != NULL);
    hybrid_dbt_runtime()->trace_count++;
  } else {
    compiled_before = root->trace->host.valid;
    old_nr_tb = root->trace->nr_tb;
    for (int i = 0; i < old_nr_tb; i++) {
      old_tbs[i] = root->trace->tbs[i];
    }
  }

  hybrid_trace_t *trace = root->trace;
  for (int i = 0; i < old_nr_tb; i++) {
    hybrid_tb_unbind_preferred_trace(old_tbs[i], trace);
  }
  memset(trace, 0, sizeof(*trace));
  trace->head_pc = root->guest_pc;
  trace->exec_count = root->trace_exec_count;

  hybrid_tb_t *cur = root;
  while (cur != NULL && trace->nr_tb < HYBRID_TRACE_MAX_TB) {
    bool seen = false;
    for (int i = 0; i < trace->nr_tb; i++) {
      if (trace->tbs[i] == cur) {
        seen = true;
        break;
      }
    }
    if (seen) {
      break;
    }

    trace->tbs[trace->nr_tb++] = cur;
    trace->nr_guest_inst += cur->nr_guest_inst;

    hybrid_tb_t *next = hybrid_tb_preferred_successor(cur);
    if (next == NULL || next->exec_count == 0) {
      break;
    }
    cur = next;
  }

  if (trace->nr_tb > 0) {
    for (int i = 0; i < trace->nr_tb; i++) {
      hybrid_tb_bind_preferred_trace(trace->tbs[i], trace, i);
    }
#ifndef CONFIG_DIFFTEST
    const la64_ir_block_t *blocks[HYBRID_TRACE_MAX_TB] = {};
    for (int i = 0; i < trace->nr_tb; i++) {
      blocks[i] = trace->tbs[i]->ir;
    }
    if (la64_host_trace_compile(&trace->host, blocks, trace->nr_tb)) {
      hybrid_trace_finalize_liveout(trace);
      if (!compiled_before) {
        hybrid_dbt_runtime()->compiled_trace_count++;
      }
    }
#else
    (void)compiled_before;
#endif
  }
}

static inline uint32_t tb_hash_idx(vaddr_t pc) {
  return (uint32_t)((pc >> 2) % HYBRID_TB_HASH_SIZE);
}

void hybrid_tb_cache_init(void) {
  memset(tb_hash, 0, sizeof(tb_hash));
}

static void hybrid_tb_build(hybrid_tb_t *tb) {
  vaddr_t pc = tb->guest_pc;
  tb->nr_guest_inst = 0;
  tb->exit_kind = HYBRID_TB_EXIT_NONE;
  tb->fallthrough_pc = 0;
  tb->taken_pc = 0;
  tb->direct_target_pc = 0;

  for (int i = 0; i < ARRLEN(tb->guest_inst); i++) {
    vaddr_t snpc = pc;
    uint32_t inst = inst_fetch(&snpc, 4);
    hybrid_la64_guest_inst_t *slot = &tb->guest_inst[i];
    slot->pc = pc;
    slot->snpc = snpc;
    slot->inst = inst;
    loongarch64_decode(inst, &slot->info);
    tb->nr_guest_inst++;
    pc = snpc;
    if (slot->info.block_end) {
      switch (slot->info.iclass) {
        case LA64_CLASS_BRANCH:
          tb->exit_kind = HYBRID_TB_EXIT_COND_BRANCH;
          tb->fallthrough_pc = slot->snpc;
          tb->taken_pc = slot->pc + slot->info.imm;
          break;
        case LA64_CLASS_JUMP:
          tb->fallthrough_pc = slot->snpc;
          if (slot->info.format == LA64_FMT_I26) {
            tb->exit_kind = HYBRID_TB_EXIT_DIRECT_JUMP;
            tb->direct_target_pc = slot->pc + slot->info.imm;
          } else {
            tb->exit_kind = HYBRID_TB_EXIT_INDIRECT_JUMP;
          }
          break;
        case LA64_CLASS_SYSTEM:
          if (slot->info.is_control) {
            tb->exit_kind = HYBRID_TB_EXIT_TRAP;
          } else {
            tb->exit_kind = HYBRID_TB_EXIT_FALLTHROUGH;
            tb->fallthrough_pc = slot->snpc;
          }
          break;
        default:
          tb->exit_kind = HYBRID_TB_EXIT_FALLTHROUGH;
          tb->fallthrough_pc = slot->snpc;
          break;
      }
      break;
    }
  }

  if (tb->nr_guest_inst > 0 && tb->exit_kind == HYBRID_TB_EXIT_NONE) {
    tb->exit_kind = HYBRID_TB_EXIT_FALLTHROUGH;
    tb->fallthrough_pc = tb->guest_inst[tb->nr_guest_inst - 1].snpc;
  }

  la64_ir_block_init(tb->ir, tb->guest_pc);
  for (int i = 0; i < tb->nr_guest_inst; i++) {
    hybrid_la64_guest_inst_t *slot = &tb->guest_inst[i];
    la64_ir_lower_inst(&tb->ir->insts[i], slot->pc, slot->inst, &slot->info);
    tb->ir->nr_inst++;
  }
  la64_ir_block_set_exit(tb->ir, to_ir_exit_kind(tb->exit_kind), tb->fallthrough_pc,
      tb->taken_pc, tb->direct_target_pc);
}

hybrid_tb_t *hybrid_tb_lookup(vaddr_t pc) {
  hybrid_tb_t *tb = tb_hash[tb_hash_idx(pc)];
  while (tb != NULL) {
    if (tb->guest_pc == pc) {
      return tb;
    }
    tb = tb->next;
  }
  return NULL;
}

hybrid_tb_t *hybrid_tb_get_or_create(vaddr_t pc) {
  hybrid_tb_t *tb = hybrid_tb_lookup(pc);
  if (tb != NULL) {
    return tb;
  }

  tb = calloc(1, sizeof(*tb));
  assert(tb != NULL);
  tb->guest_pc = pc;
  tb->ir = calloc(1, sizeof(la64_ir_block_t));
  assert(tb->ir != NULL);
  la64_ir_block_init(tb->ir, pc);
  hybrid_tb_build(tb);
  tb->translated = true;
  hybrid_dbt_runtime_t *rt = hybrid_dbt_runtime();
  rt->tb_count++;
  rt->guest_inst_built += tb->nr_guest_inst;
  rt->ir_inst_built += tb->ir->nr_inst;
  uint32_t idx = tb_hash_idx(pc);
  tb->next = tb_hash[idx];
  tb_hash[idx] = tb;
  return tb;
}

void hybrid_tb_note_exec(hybrid_tb_t *tb, const Decode *s, uint64_t count) {
  assert(tb != NULL);
  tb->exec_count++;
  tb->guest_inst_exec_count += count;
  hybrid_dbt_runtime_t *rt = hybrid_dbt_runtime();
  if (!tb->hot && tb->exec_count >= HYBRID_TB_HOT_THRESHOLD) {
    tb->hot = true;
    rt->hot_tb_count++;
  }
  tb->last_exit_pc = s->dnpc;
  switch (tb->exit_kind) {
    case HYBRID_TB_EXIT_FALLTHROUGH:
      tb->fallthrough_tb = hybrid_tb_lookup(tb->fallthrough_pc);
      if (s->dnpc == tb->fallthrough_pc) {
        tb->fallthrough_count++;
      }
      break;
    case HYBRID_TB_EXIT_COND_BRANCH:
      tb->fallthrough_tb = hybrid_tb_lookup(tb->fallthrough_pc);
      tb->taken_tb = hybrid_tb_lookup(tb->taken_pc);
      if (s->dnpc == tb->taken_pc) {
        tb->taken_count++;
      } else if (s->dnpc == tb->fallthrough_pc) {
        tb->fallthrough_count++;
      }
      break;
    case HYBRID_TB_EXIT_DIRECT_JUMP:
      tb->direct_target_tb = hybrid_tb_lookup(tb->direct_target_pc);
      if (s->dnpc == tb->direct_target_pc) {
        tb->direct_jump_count++;
      }
      break;
    default:
      break;
  }

  if (tb->hot) {
    hybrid_tb_refresh_trace(tb);
  }
}

void hybrid_tb_dump(vaddr_t pc) {
  hybrid_tb_t *tb = hybrid_tb_lookup(pc);
  if (tb == NULL) {
    printf("tb: miss at " FMT_WORD "\n", pc);
    return;
  }

  printf("tb " FMT_WORD ": guest_inst=%d ir_inst=%d exec_count=%" PRIu64
         " guest_inst_exec=%" PRIu64 " trace_exec=%" PRIu64
         " hot=%s last_exit=" FMT_WORD
         " exit_kind=%s fallthrough=" FMT_WORD " taken=" FMT_WORD
         " direct=" FMT_WORD " translated=%s preferred_trace=" FMT_WORD
         " preferred_entry=%d\n",
      tb->guest_pc, tb->nr_guest_inst, tb->ir->nr_inst, tb->exec_count,
      tb->guest_inst_exec_count, tb->trace_exec_count,
      tb->hot ? "yes" : "no", tb->last_exit_pc,
      tb_exit_kind_name(tb->exit_kind), tb->fallthrough_pc, tb->taken_pc,
      tb->direct_target_pc, tb->translated ? "yes" : "no",
      tb->preferred_trace != NULL ? tb->preferred_trace->head_pc : 0,
      tb->preferred_trace != NULL ? tb->preferred_trace_entry : -1);
  printf("  edge_counts: fallthrough=%" PRIu64 " taken=%" PRIu64 " direct=%" PRIu64 "\n",
      tb->fallthrough_count, tb->taken_count, tb->direct_jump_count);
  for (int i = 0; i < tb->nr_guest_inst; i++) {
    hybrid_la64_guest_inst_t *slot = &tb->guest_inst[i];
    printf("  [%02d] pc=" FMT_WORD " inst=0x%08x class=%s control=%d end=%d mem=%d rd=%d rj=%d rk=%d imm=%" PRId64 "\n",
        i, slot->pc, slot->inst, la64_class_name(slot->info.iclass),
        slot->info.is_control, slot->info.block_end, slot->info.uses_mem,
        slot->info.rd, slot->info.rj, slot->info.rk, (int64_t)slot->info.imm);
  }
}

void hybrid_tb_dump_ir(vaddr_t pc) {
  hybrid_tb_t *tb = hybrid_tb_lookup(pc);
  if (tb == NULL) {
    printf("ir: miss at " FMT_WORD "\n", pc);
    return;
  }

  la64_ir_block_dump(tb->ir);
}

hybrid_trace_t *hybrid_trace_lookup(vaddr_t pc, int *entry_idx) {
  hybrid_tb_t *tb = hybrid_tb_lookup(pc);
  if (entry_idx != NULL) {
    *entry_idx = -1;
  }

  if (tb != NULL && tb->trace != NULL && tb->trace->nr_tb > 0 && tb->trace->head_pc == pc) {
    if (entry_idx != NULL) {
      *entry_idx = 0;
    }
    return tb->trace;
  }

  if (tb != NULL && tb->preferred_trace != NULL && tb->preferred_trace->nr_tb > 0) {
    if (entry_idx != NULL) {
      *entry_idx = tb->preferred_trace_entry;
    }
    return tb->preferred_trace;
  }

  for (int i = 0; i < HYBRID_TB_HASH_SIZE; i++) {
    for (hybrid_tb_t *root = tb_hash[i]; root != NULL; root = root->next) {
      if (root->trace == NULL || root->trace->nr_tb == 0) {
        continue;
      }
      for (int t = 0; t < root->trace->nr_tb; t++) {
        if (root->trace->tbs[t] == tb) {
          hybrid_tb_bind_preferred_trace(tb, root->trace, t);
          if (entry_idx != NULL) {
            *entry_idx = t;
          }
          return root->trace;
        }
      }
    }
  }

  return NULL;
}

void hybrid_trace_dump(vaddr_t pc) {
  int entry_idx = -1;
  hybrid_trace_t *trace = hybrid_trace_lookup(pc, &entry_idx);
  if (trace == NULL) {
    printf("trace: miss at " FMT_WORD "\n", pc);
    return;
  }

  printf("trace " FMT_WORD ": tb_count=%d guest_inst=%d exec_count=%" PRIu64
         " entry=%d compiled=%s host_ops=%d host_slots=%d flush_all=%s live_out_slots=0x%x\n",
      trace->head_pc, trace->nr_tb, trace->nr_guest_inst, trace->exec_count,
      entry_idx, trace->host.valid ? "yes" : "no", trace->host.nr_op, trace->host.nr_slot,
      trace->host.flush_all_on_exit ? "yes" : "no", trace->host.live_out_slot_mask);
  for (int i = 0; i < trace->nr_tb; i++) {
    hybrid_tb_t *tb = trace->tbs[i];
    printf("  [%02d] tb=" FMT_WORD " guest_inst=%d exec_count=%" PRIu64
           " hot=%s exit=%s last_exit=" FMT_WORD
           " edges(f=%" PRIu64 ",t=%" PRIu64 ",j=%" PRIu64 ")\n",
        i, tb->guest_pc, tb->nr_guest_inst, tb->exec_count, tb->hot ? "yes" : "no",
        tb_exit_kind_name(tb->exit_kind), tb->last_exit_pc,
        tb->fallthrough_count, tb->taken_count, tb->direct_jump_count);
  }
}
