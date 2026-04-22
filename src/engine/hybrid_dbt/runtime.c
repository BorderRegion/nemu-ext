/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#include "runtime.h"
#include "tb_cache.h"
#include <string.h>

static hybrid_dbt_runtime_t g_hybrid_dbt_runtime = {};

hybrid_dbt_runtime_t *hybrid_dbt_runtime(void) {
  return &g_hybrid_dbt_runtime;
}

void hybrid_dbt_runtime_init(void) {
  memset(&g_hybrid_dbt_runtime, 0, sizeof(g_hybrid_dbt_runtime));
  hybrid_tb_cache_init();
  g_hybrid_dbt_runtime.initialized = true;
}
