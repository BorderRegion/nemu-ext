/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

/***************************************************************************************
* NEMU Web API Stubs
***************************************************************************************/

#include "web.h"
#include <cpu/cpu.h>

void web_handle_request(http_request_t *req, http_response_t *resp) {
  (void)req;
  (void)resp;
}

void web_exec_start(int64_t n) {
  cpu_exec((n < 0) ? (uint64_t)-1 : (uint64_t)n);
}

void web_exec_stop(void) { }
void web_exec_step(void) { cpu_exec(1); }

int web_breakpoint_add(uint64_t addr) { (void)addr; return 0; }
int web_breakpoint_remove(uint64_t addr) { (void)addr; return 0; }
int web_breakpoint_list(uint64_t *addrs, int max) { (void)addrs; (void)max; return 0; }
int web_snapshot_save(const char *name) { (void)name; return 0; }
int web_snapshot_load(const char *name) { (void)name; return 0; }
int web_snapshot_list(char names[][64], int max) { (void)names; (void)max; return 0; }
