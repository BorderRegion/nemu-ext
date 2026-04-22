/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __ENGINE_HYBRID_DBT_RUNTIME_H__
#define __ENGINE_HYBRID_DBT_RUNTIME_H__

#include <common.h>

typedef struct {
  bool initialized;
  uint64_t dispatches;
  uint64_t cache_hits;
  uint64_t cache_misses;
  uint64_t tb_count;
  uint64_t guest_inst_built;
  uint64_t ir_inst_built;
  uint64_t hot_tb_count;
  uint64_t trace_count;
  uint64_t trace_execs;
  uint64_t compiled_trace_count;
  uint64_t compiled_trace_execs;
  uint64_t compiled_trace_flushes;
  uint64_t compiled_trace_slots_flushed;
  uint64_t chained_tb_execs;
} hybrid_dbt_runtime_t;

hybrid_dbt_runtime_t *hybrid_dbt_runtime(void);
void hybrid_dbt_runtime_init(void);

#endif
