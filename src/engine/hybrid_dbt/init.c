/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

/***************************************************************************************
* Experimental hybrid DBT engine scaffold.
*
* The current implementation executes cached LoongArch guest basic blocks using
* the shared decoded executor. Translation is still skeletal: we build TB/IR
* metadata and reuse decoded guest instructions, but we do not emit host code
* yet.
***************************************************************************************/

#include <cpu/cpu.h>
#include <cpu/decode.h>
#include <cpu/engine.h>
#include <exec.h>
#include "runtime.h"
#include "tb_cache.h"
#include "loongarch/host_trace.h"

void sdb_mainloop();

void engine_init(void) {
  hybrid_dbt_runtime_init();
}

void engine_start(void) {
#ifdef CONFIG_TARGET_AM
  cpu_exec(-1);
#else
  sdb_mainloop();
#endif
}

uint64_t engine_exec_once(Decode *s, vaddr_t pc, uint64_t budget) {
  hybrid_dbt_runtime_t *rt = hybrid_dbt_runtime();
  rt->dispatches++;

#ifdef CONFIG_DIFFTEST
  hybrid_tb_t *tb = hybrid_tb_lookup(pc);
  if (tb == NULL) {
    rt->cache_misses++;
    tb = hybrid_tb_get_or_create(pc);
  } else {
    rt->cache_hits++;
  }
  (void)budget;
  isa_exec_once(s);
  hybrid_tb_note_exec(tb, s, 1);
  return 1;
#else
  uint64_t count = 0;
  hybrid_tb_t *tb = NULL;
  vaddr_t next_pc = pc;

  while (count < budget) {
    int trace_entry = -1;
    hybrid_trace_t *trace = hybrid_trace_lookup(next_pc, &trace_entry);
    if (trace != NULL) {
      if (trace->host.valid) {
        la64_host_trace_result_t result = {};
        rt->trace_execs++;
        rt->compiled_trace_execs++;
        trace->exec_count++;
        if (trace_entry >= 0 && trace_entry < trace->nr_tb) {
          trace->tbs[trace_entry]->trace_exec_count++;
        }

        uint64_t executed = la64_host_trace_exec(&trace->host, trace_entry, s, budget - count, &result);
        count += executed;
        rt->compiled_trace_flushes++;
        rt->compiled_trace_slots_flushed += result.flushed_slot_count;
        for (int t = 0; t < result.nr_tb_executed; t++) {
          tb = trace->tbs[t];
          if (result.executed_inst[t] == 0) {
            continue;
          }
          Decode tb_state = {};
          tb_state.dnpc = result.tb_dnpc[t];
          hybrid_tb_note_exec(tb, &tb_state, result.executed_inst[t]);
        }

        if (nemu_state.state != NEMU_RUNNING || count >= budget) {
          break;
        }

        next_pc = cpu.pc;
        continue;
      }

      rt->trace_execs++;
      trace->exec_count++;
      if (trace_entry >= 0 && trace_entry < trace->nr_tb) {
        trace->tbs[trace_entry]->trace_exec_count++;
      }

      for (int t = trace_entry; t < trace->nr_tb && count < budget; t++) {
        tb = trace->tbs[t];
        uint64_t remaining = budget - count;
        uint64_t limit = remaining < (uint64_t)tb->nr_guest_inst ? remaining : (uint64_t)tb->nr_guest_inst;
        if (limit == 0) {
          limit = 1;
        }

        uint64_t executed_tb = 0;
        for (uint64_t i = 0; i < limit; i++) {
          hybrid_la64_guest_inst_t *slot = &tb->guest_inst[i];
          s->pc = slot->pc;
          s->snpc = slot->snpc;
          s->dnpc = slot->snpc;
          s->isa.inst = slot->inst;
          s->isa.info = slot->info;
          loongarch64_exec_decoded(s);
          cpu.pc = s->dnpc;
          count++;
          executed_tb++;

          if (nemu_state.state != NEMU_RUNNING) {
            break;
          }
          if (isa_query_intr() != INTR_EMPTY) {
            break;
          }
          if (i + 1 >= limit) {
            break;
          }
          if (cpu.pc != tb->guest_inst[i + 1].pc) {
            break;
          }
        }

        hybrid_tb_note_exec(tb, s, executed_tb);
        if (nemu_state.state != NEMU_RUNNING || count >= budget) {
          break;
        }
        if (isa_query_intr() != INTR_EMPTY) {
          break;
        }

        next_pc = cpu.pc;
        if (t + 1 >= trace->nr_tb || next_pc != trace->tbs[t + 1]->guest_pc) {
          break;
        }
      }

      if (nemu_state.state != NEMU_RUNNING || count >= budget) {
        break;
      }
      continue;
    }

    hybrid_tb_t *next_tb = NULL;
    if (tb != NULL) {
      switch (tb->exit_kind) {
        case HYBRID_TB_EXIT_FALLTHROUGH:
          if (tb->fallthrough_tb != NULL && tb->fallthrough_pc == next_pc) {
            next_tb = tb->fallthrough_tb;
          }
          break;
        case HYBRID_TB_EXIT_COND_BRANCH:
          if (tb->taken_tb != NULL && tb->taken_pc == next_pc) {
            next_tb = tb->taken_tb;
          } else if (tb->fallthrough_tb != NULL && tb->fallthrough_pc == next_pc) {
            next_tb = tb->fallthrough_tb;
          }
          break;
        case HYBRID_TB_EXIT_DIRECT_JUMP:
          if (tb->direct_target_tb != NULL && tb->direct_target_pc == next_pc) {
            next_tb = tb->direct_target_tb;
          }
          break;
        default:
          break;
      }
    }

    if (next_tb != NULL) {
      tb = next_tb;
      rt->chained_tb_execs++;
    } else {
      tb = hybrid_tb_lookup(next_pc);
      if (tb == NULL) {
        rt->cache_misses++;
        tb = hybrid_tb_get_or_create(next_pc);
      } else {
        rt->cache_hits++;
      }
    }

    uint64_t remaining = budget - count;
    uint64_t limit = remaining < (uint64_t)tb->nr_guest_inst ? remaining : (uint64_t)tb->nr_guest_inst;
    if (limit == 0) {
      limit = 1;
    }

    uint64_t executed_tb = 0;
    for (uint64_t i = 0; i < limit; i++) {
      hybrid_la64_guest_inst_t *slot = &tb->guest_inst[i];
      s->pc = slot->pc;
      s->snpc = slot->snpc;
      s->dnpc = slot->snpc;
      s->isa.inst = slot->inst;
      s->isa.info = slot->info;
      loongarch64_exec_decoded(s);
      cpu.pc = s->dnpc;
      count++;
      executed_tb++;

      if (nemu_state.state != NEMU_RUNNING) {
        break;
      }
      if (isa_query_intr() != INTR_EMPTY) {
        break;
      }
      if (i + 1 >= limit) {
        break;
      }
      if (cpu.pc != tb->guest_inst[i + 1].pc) {
        break;
      }
    }

    hybrid_tb_note_exec(tb, s, executed_tb);
    if (nemu_state.state != NEMU_RUNNING || count >= budget) {
      break;
    }
    if (isa_query_intr() != INTR_EMPTY) {
      break;
    }

    next_pc = cpu.pc;
  }

  return count;
#endif
}

void engine_dump_stats(void) {
  hybrid_dbt_runtime_t *rt = hybrid_dbt_runtime();
  printf("engine: hybrid_dbt\n");
  printf("dispatches=%" PRIu64 " cache_hits=%" PRIu64 " cache_misses=%" PRIu64
         " tb_count=%" PRIu64 " guest_inst_built=%" PRIu64
         " ir_inst_built=%" PRIu64 " hot_tb_count=%" PRIu64
         " trace_count=%" PRIu64 " trace_execs=%" PRIu64
         " compiled_trace_count=%" PRIu64 " compiled_trace_execs=%" PRIu64
         " compiled_trace_flushes=%" PRIu64 " compiled_trace_slots_flushed=%" PRIu64
         " chained_tb_execs=%" PRIu64 "\n",
      rt->dispatches, rt->cache_hits, rt->cache_misses, rt->tb_count,
      rt->guest_inst_built, rt->ir_inst_built, rt->hot_tb_count,
      rt->trace_count, rt->trace_execs, rt->compiled_trace_count,
      rt->compiled_trace_execs, rt->compiled_trace_flushes,
      rt->compiled_trace_slots_flushed, rt->chained_tb_execs);
}

void engine_dump_tb(vaddr_t pc) {
  printf("engine: hybrid_dbt\n");
  hybrid_tb_dump(pc);
}

void engine_dump_ir(vaddr_t pc) {
  printf("engine: hybrid_dbt\n");
  hybrid_tb_dump_ir(pc);
}

void engine_dump_trace(vaddr_t pc) {
  printf("engine: hybrid_dbt\n");
  hybrid_trace_dump(pc);
}
