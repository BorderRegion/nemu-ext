/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

/***************************************************************************************
* NEMU Web Interface Header
*
* Web-based visualization interface for NEMU CPU emulator
***************************************************************************************/

#ifndef __WEB_H__
#define __WEB_H__

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* HTTP Methods */
typedef enum {
  HTTP_GET,
  HTTP_POST,
  HTTP_PUT,
  HTTP_DELETE
} http_method_t;

/* HTTP Request */
typedef struct {
  http_method_t method;
  char path[256];
  char query[256];
  char body[4096];
} http_request_t;

/* HTTP Response */
typedef struct {
  int status_code;
  char content_type[64];
  char body[16384];
} http_response_t;

/* CPU State for visualization */
typedef struct {
  uint64_t pc;
  uint64_t gpr[32];
  uint64_t csr[16];
  uint64_t instructions_executed;
  uint64_t cycles;
} cpu_state_t;

/* Memory region for visualization */
typedef struct {
  uint64_t addr;
  uint64_t size;
  uint8_t data[256];
} memory_region_t;

/* API Functions */

/* Initialize web server */
void web_init(void);

/* Start web server */
void web_start(void);

/* Stop web server */
void web_stop(void);

/* Handle HTTP request */
void web_handle_request(http_request_t *req, http_response_t *resp);

/* Get CPU state */
void web_get_cpu_state(cpu_state_t *state);
void web_format_cpu_json(cpu_state_t *state, char *buf, size_t bufsize);
const char *web_get_reg_name(int idx);

/* Get memory region */
void web_get_memory(uint64_t addr, uint64_t size, memory_region_t *region);

/* Start/stop execution */
void web_exec_start(int64_t n);
void web_exec_stop(void);
void web_exec_step(void);

/* Breakpoint management */
int web_breakpoint_add(uint64_t addr);
int web_breakpoint_remove(uint64_t addr);
int web_breakpoint_list(uint64_t *addrs, int max);

/* Snapshot management */
int web_snapshot_save(const char *name);
int web_snapshot_load(const char *name);
int web_snapshot_list(char names[][64], int max);

#endif /* __WEB_H__ */
