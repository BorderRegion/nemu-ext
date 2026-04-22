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

#include <isa.h>
#include <cpu/cpu.h>
#include <cpu/engine.h>
#include <memory/paddr.h>
#include <memory/vaddr.h>
#include <device/serial.h>
#include <utils.h>
#if defined(CONFIG_ISA_loongarch64)
#include "local-include/csr.h"
#endif
#include <ctype.h>
#include <stdio.h>
#include "sdb.h"

static int is_batch_mode = false;

void init_regex();
void init_wp_pool();

static char* rl_gets() {
  static char *line_read = NULL;
  static size_t line_cap = 0;

  if (line_read) {
    line_read[0] = '\0';
  }

  fputs("(nemu) ", stdout);
  fflush(stdout);

  ssize_t nread = getline(&line_read, &line_cap, stdin);
  if (nread < 0) {
    free(line_read);
    line_read = NULL;
    line_cap = 0;
    return NULL;
  }

  if (nread > 0 && line_read[nread - 1] == '\n') {
    line_read[nread - 1] = '\0';
  }

  return line_read;
}

static int cmd_c(char *args) {
  (void)args;
  cpu_exec((uint64_t)-1);
  return 0;
}

static int cmd_si(char *args) {
  long n = 1;
  if (args != NULL) {
    char *end = NULL;
    n = strtol(args, &end, 10);
    if (end == args || n <= 0) {
      printf("Usage: si [N]\n");
      return 0;
    }
  }
  cpu_exec((uint64_t)n);
  return 0;
}

static int cmd_info(char *args) {
  if (args == NULL) {
    printf("Usage: info r / info w\n");
    return 0;
  }
  if (strcmp(args, "r") == 0) {
    isa_reg_display();
  } else if (strcmp(args, "w") == 0) {
    printf("Watchpoint support is not implemented yet\n");
  } else {
    printf("Unknown info command: %s\n", args);
  }
  return 0;
}

static int cmd_x(char *args) {
  if (args == NULL) {
    printf("Usage: x N ADDR\n");
    return 0;
  }

  char *end = NULL;
  long n = strtol(args, &end, 10);
  if (end == args || n <= 0) {
    printf("Usage: x N ADDR\n");
    return 0;
  }

  while (*end != '\0' && isspace((unsigned char)*end)) {
    end++;
  }
  if (*end == '\0') {
    printf("Usage: x N ADDR\n");
    return 0;
  }

  bool success = false;
  word_t expr_addr = expr(end, &success);
  if (!success) {
    printf("Invalid address expression\n");
    return 0;
  }

  paddr_t addr = (paddr_t)expr_addr;
  for (long i = 0; i < n; i++) {
    paddr_t cur = addr + (paddr_t)(i * 4);
    word_t val = paddr_read(cur, 4);
    printf(FMT_PADDR ": " FMT_WORD "\n", cur, val);
  }
  return 0;
}

static int cmd_p(char *args) {
  if (args == NULL) {
    printf("Usage: p EXPR\n");
    return 0;
  }
  bool success = false;
  word_t val = expr(args, &success);
  if (success) {
    printf(FMT_WORD "\n", val);
  } else {
    printf("Invalid expression\n");
  }
  return 0;
}

static int cmd_q(char *args) {
  (void)args;
  nemu_state.state = NEMU_QUIT;
  return -1;
}

static int cmd_mr(char *args) {
  if (args == NULL) {
    printf("Usage: mr LEN ADDR\n");
    return 0;
  }

  char *rest = args;
  char *end = NULL;
  long len = strtol(rest, &end, 10);
  if (end == rest || !(len == 1 || len == 2 || len == 4 || len == 8)) {
    printf("Usage: mr LEN ADDR\n");
    return 0;
  }

  while (*end != '\0' && isspace((unsigned char)*end)) {
    end++;
  }
  if (*end == '\0') {
    printf("Usage: mr LEN ADDR\n");
    return 0;
  }

  bool success = false;
  word_t addr = expr(end, &success);
  if (!success) {
    printf("Invalid address expression\n");
    return 0;
  }

  word_t val = paddr_read((paddr_t)addr, (int)len);
  printf(FMT_PADDR ": " FMT_WORD "\n", (paddr_t)addr, val);
  return 0;
}

static int cmd_mw(char *args) {
  if (args == NULL) {
    printf("Usage: mw LEN ADDR DATA\n");
    return 0;
  }

  char *rest = args;
  char *end = NULL;
  long len = strtol(rest, &end, 10);
  if (end == rest || !(len == 1 || len == 2 || len == 4 || len == 8)) {
    printf("Usage: mw LEN ADDR DATA\n");
    return 0;
  }

  while (*end != '\0' && isspace((unsigned char)*end)) {
    end++;
  }
  if (*end == '\0') {
    printf("Usage: mw LEN ADDR DATA\n");
    return 0;
  }

  char *data_expr = end;
  while (*end != '\0' && !isspace((unsigned char)*end)) {
    end++;
  }

  if (*end == '\0') {
    printf("Usage: mw LEN ADDR DATA\n");
    return 0;
  }

  *end++ = '\0';
  while (*end != '\0' && isspace((unsigned char)*end)) {
    end++;
  }

  bool success = false;
  word_t addr = expr(data_expr, &success);
  if (!success) {
    printf("Invalid address expression\n");
    return 0;
  }

  word_t data = expr(end, &success);
  if (!success) {
    printf("Invalid data expression\n");
    return 0;
  }

  paddr_write((paddr_t)addr, (int)len, data);
  printf(FMT_PADDR " <= " FMT_WORD "\n", (paddr_t)addr, data);
  return 0;
}

static int cmd_vr(char *args) {
  if (args == NULL) {
    printf("Usage: vr LEN ADDR\n");
    return 0;
  }

  char *rest = args;
  char *end = NULL;
  long len = strtol(rest, &end, 10);
  if (end == rest || !(len == 1 || len == 2 || len == 4 || len == 8)) {
    printf("Usage: vr LEN ADDR\n");
    return 0;
  }

  while (*end != '\0' && isspace((unsigned char)*end)) {
    end++;
  }
  if (*end == '\0') {
    printf("Usage: vr LEN ADDR\n");
    return 0;
  }

  bool success = false;
  word_t addr = expr(end, &success);
  if (!success) {
    printf("Invalid address expression\n");
    return 0;
  }

  word_t val = vaddr_read((vaddr_t)addr, (int)len);
  printf(FMT_WORD ": " FMT_WORD "\n", addr, val);
  return 0;
}

static int cmd_vw(char *args) {
  if (args == NULL) {
    printf("Usage: vw LEN ADDR DATA\n");
    return 0;
  }

  char *rest = args;
  char *end = NULL;
  long len = strtol(rest, &end, 10);
  if (end == rest || !(len == 1 || len == 2 || len == 4 || len == 8)) {
    printf("Usage: vw LEN ADDR DATA\n");
    return 0;
  }

  while (*end != '\0' && isspace((unsigned char)*end)) {
    end++;
  }
  if (*end == '\0') {
    printf("Usage: vw LEN ADDR DATA\n");
    return 0;
  }

  char *data_expr = end;
  while (*end != '\0' && !isspace((unsigned char)*end)) {
    end++;
  }
  if (*end == '\0') {
    printf("Usage: vw LEN ADDR DATA\n");
    return 0;
  }

  *end++ = '\0';
  while (*end != '\0' && isspace((unsigned char)*end)) {
    end++;
  }

  bool success = false;
  word_t addr = expr(data_expr, &success);
  if (!success) {
    printf("Invalid address expression\n");
    return 0;
  }

  word_t data = expr(end, &success);
  if (!success) {
    printf("Invalid data expression\n");
    return 0;
  }

  vaddr_write((vaddr_t)addr, (int)len, data);
  printf(FMT_WORD " <= " FMT_WORD "\n", addr, data);
  return 0;
}

static int cmd_csr(char *args) {
#if defined(CONFIG_ISA_loongarch64)
  if (args == NULL) {
    printf("Usage: csr INDEX [VALUE]\n");
    return 0;
  }

  char *end = NULL;
  long idx = strtol(args, &end, 0);
  if (end == args || idx < 0 || idx >= 4096) {
    printf("Usage: csr INDEX [VALUE]\n");
    return 0;
  }

  while (*end != '\0' && isspace((unsigned char)*end)) {
    end++;
  }

  if (*end == '\0') {
    printf("csr[%#lx] = " FMT_WORD "\n", idx, loongarch64_csr_read((int)idx));
    return 0;
  }

  bool success = false;
  word_t value = expr(end, &success);
  if (!success) {
    printf("Invalid value expression\n");
    return 0;
  }

  loongarch64_csr_write((int)idx, value);
  printf("csr[%#lx] <= " FMT_WORD "\n", idx, value);
#else
  (void)args;
  printf("csr command is only available on loongarch64\n");
#endif
  return 0;
}

static int cmd_serial(char *args) {
  if (args == NULL) {
    printf("Usage: serial TEXT\n");
    return 0;
  }
  serial_inject_string(args);
  printf("Injected serial input: %s\n", args);
  return 0;
}

static int cmd_engine(char *args) {
  (void)args;
  engine_dump_stats();
  return 0;
}

static int cmd_tb(char *args) {
  vaddr_t pc = cpu.pc;
  if (args != NULL) {
    bool success = false;
    word_t value = expr(args, &success);
    if (!success) {
      printf("Invalid address expression\n");
      return 0;
    }
    pc = (vaddr_t)value;
  }
  engine_dump_tb(pc);
  return 0;
}

static int cmd_ir(char *args) {
  vaddr_t pc = cpu.pc;
  if (args != NULL) {
    bool success = false;
    word_t value = expr(args, &success);
    if (!success) {
      printf("Invalid address expression\n");
      return 0;
    }
    pc = (vaddr_t)value;
  }
  engine_dump_ir(pc);
  return 0;
}

static int cmd_trace(char *args) {
  vaddr_t pc = cpu.pc;
  if (args != NULL) {
    bool success = false;
    word_t value = expr(args, &success);
    if (!success) {
      printf("Invalid address expression\n");
      return 0;
    }
    pc = (vaddr_t)value;
  }
  engine_dump_trace(pc);
  return 0;
}

static int cmd_help(char *args);

static struct {
  const char *name;
  const char *description;
  int (*handler) (char *);
} cmd_table [] = {
  { "help", "Display information about all supported commands", cmd_help },
  { "c", "Continue the execution of the program", cmd_c },
  { "si", "Single step N instructions (default 1)", cmd_si },
  { "info", "Display register(r) or watchpoint(w) info", cmd_info },
  { "x", "Examine memory: x N ADDR", cmd_x },
  { "p", "Evaluate expression", cmd_p },
  { "mr", "Read physical/MMIO memory: mr LEN ADDR", cmd_mr },
  { "mw", "Write physical/MMIO memory: mw LEN ADDR DATA", cmd_mw },
  { "vr", "Read virtual memory: vr LEN ADDR", cmd_vr },
  { "vw", "Write virtual memory: vw LEN ADDR DATA", cmd_vw },
  { "csr", "Read/write LoongArch CSR: csr INDEX [VALUE]", cmd_csr },
  { "serial", "Inject UART RX data into the simulator", cmd_serial },
  { "engine", "Show execution engine statistics", cmd_engine },
  { "tb", "Show translation block info for current pc or tb ADDR", cmd_tb },
  { "ir", "Show lowered IR for current pc or ir ADDR", cmd_ir },
  { "trace", "Show hot trace for current pc or trace ADDR", cmd_trace },
  { "q", "Exit NEMU", cmd_q },
};

#define NR_CMD ARRLEN(cmd_table)

static int cmd_help(char *args) {
  char *arg = strtok(NULL, " ");
  int i;

  if (arg == NULL) {
    for (i = 0; i < NR_CMD; i ++) {
      printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
    }
  }
  else {
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(arg, cmd_table[i].name) == 0) {
        printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
        return 0;
      }
    }
    printf("Unknown command '%s'\n", arg);
  }
  return 0;
}

void sdb_set_batch_mode() {
  is_batch_mode = true;
}

void sdb_mainloop() {
  if (is_batch_mode) {
    cmd_c(NULL);
    return;
  }

  for (char *str; (str = rl_gets()) != NULL; ) {
    char *str_end = str + strlen(str);

    char *cmd = strtok(str, " ");
    if (cmd == NULL) { continue; }

    char *args = cmd + strlen(cmd) + 1;
    if (args >= str_end) {
      args = NULL;
    }

#ifdef CONFIG_DEVICE
    extern void sdl_clear_event_queue();
    sdl_clear_event_queue();
#endif

    int i;
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(cmd, cmd_table[i].name) == 0) {
        if (cmd_table[i].handler(args) < 0) { return; }
        break;
      }
    }

    if (i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
  }
}

void init_sdb() {
  init_regex();
  init_wp_pool();
}
