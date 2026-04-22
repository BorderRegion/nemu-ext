/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

/***************************************************************************************
* CPU State Serialization for Web Interface
***************************************************************************************/

#include "web.h"
#include <cpu/cpu.h>
#include <isa.h>
#include <inttypes.h>
#include <sim/perf.h>
#include <string.h>
#include <stdio.h>

/* External CPU state (defined in cpu-exec.c) */
extern CPU_state cpu;
extern uint64_t g_nr_guest_inst;

static void web_get_csr_names(const char **csr0, const char **csr1,
    const char **csr2, const char **csr3) {
#if defined(CONFIG_ISA_loongarch64)
  *csr0 = "crmd";
  *csr1 = "era";
  *csr2 = "badv";
  *csr3 = "csr0";
#else
  *csr0 = "mstatus";
  *csr1 = "mepc";
  *csr2 = "mcause";
  *csr3 = "mtvec";
#endif
}

void web_get_cpu_state(cpu_state_t *state) {
  if (!state) return;

  state->pc = cpu.pc;

  for (int i = 0; i < 32; i++) {
    state->gpr[i] = cpu.gpr[i];
  }

#if defined(CONFIG_ISA_loongarch64)
  state->csr[0] = cpu.csr_crmd;
  state->csr[1] = cpu.csr_era;
  state->csr[2] = cpu.csr_badv;
  state->csr[3] = cpu.csr[0];
#else
  state->csr[0] = cpu.mstatus;
  state->csr[1] = cpu.mepc;
  state->csr[2] = cpu.mcause;
  state->csr[3] = cpu.mtvec;
#endif

  state->instructions_executed = g_nr_guest_inst;
  state->cycles = perf_get_estimated_cycles();
}

void web_format_cpu_json(cpu_state_t *state, char *buf, size_t bufsize) {
  if (!state || !buf) return;

  const char *csr0_name = NULL;
  const char *csr1_name = NULL;
  const char *csr2_name = NULL;
  const char *csr3_name = NULL;
  web_get_csr_names(&csr0_name, &csr1_name, &csr2_name, &csr3_name);

  snprintf(buf, bufsize,
    "{\n"
    "  \"pc\": \"0x%016" PRIx64 "\",\n"
    "  \"registers\": {\n"
    "    \"gpr\": [\n"
    "      \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\",\n"
    "      \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\",\n"
    "      \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\",\n"
    "      \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\",\n"
    "      \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\",\n"
    "      \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\",\n"
    "      \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\",\n"
    "      \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\", \"0x%016" PRIx64 "\"\n"
    "    ],\n"
    "    \"csr\": {\n"
    "      \"%s\": \"0x%" PRIx64 "\",\n"
    "      \"%s\": \"0x%" PRIx64 "\",\n"
    "      \"%s\": \"0x%" PRIx64 "\",\n"
    "      \"%s\": \"0x%" PRIx64 "\"\n"
    "    }\n"
    "  },\n"
    "  \"statistics\": {\n"
    "    \"instructions_executed\": %" PRIu64 ",\n"
    "    \"cycles\": %" PRIu64 "\n"
    "  }\n"
    "}",
    state->pc,
    state->gpr[0], state->gpr[1], state->gpr[2], state->gpr[3],
    state->gpr[4], state->gpr[5], state->gpr[6], state->gpr[7],
    state->gpr[8], state->gpr[9], state->gpr[10], state->gpr[11],
    state->gpr[12], state->gpr[13], state->gpr[14], state->gpr[15],
    state->gpr[16], state->gpr[17], state->gpr[18], state->gpr[19],
    state->gpr[20], state->gpr[21], state->gpr[22], state->gpr[23],
    state->gpr[24], state->gpr[25], state->gpr[26], state->gpr[27],
    state->gpr[28], state->gpr[29], state->gpr[30], state->gpr[31],
    csr0_name, state->csr[0], csr1_name, state->csr[1],
    csr2_name, state->csr[2], csr3_name, state->csr[3],
    state->instructions_executed,
    state->cycles
  );
}

const char* web_get_reg_name(int idx) {
#if defined(CONFIG_ISA_loongarch64)
  static const char *loongarch_regs[] = {
    "$0", "ra", "tp", "sp", "a0", "a1", "a2", "a3",
    "a4", "a5", "a6", "a7", "t0", "t1", "t2", "t3",
    "t4", "t5", "t6", "t7", "t8", "u0", "fp", "s0",
    "s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8"
  };
#else
  static const char* riscv_regs[] = {
    "zero", "ra", "sp", "gp", "tp", "t0", "t1", "t2",
    "s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5",
    "a6", "a7", "s2", "s3", "s4", "s5", "s6", "s7",
    "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6"
  };
#endif

  if (idx >= 0 && idx < 32) {
#if defined(CONFIG_ISA_loongarch64)
    return loongarch_regs[idx];
#else
    return riscv_regs[idx];
#endif
  }
  return "unknown";
}
