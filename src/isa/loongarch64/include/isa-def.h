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

#ifndef __ISA_LOONGARCH64_H__
#define __ISA_LOONGARCH64_H__

#include <common.h>

/* LoongArch LA64 CPU State */
typedef struct {
  /* General Purpose Registers (64-bit) */
  word_t gpr[32];

  /* Program Counter */
  vaddr_t pc;

  /* CSR Registers (simplified) */
  word_t csr[4096];

  /* Floating Point Registers */
  uint64_t fpr[32];

  /* Floating Point Control and Status */
  word_t fcsr;

  /* Vector Registers (for LSX/LASX extensions) */
  uint64_t vreg[16];

  /* Current privilege level */
  word_t csr_crmd;

  /* Exception PC */
  word_t csr_era;

  /* Bad Virtual Address */
  word_t csr_badv;
} loongarch64_CPU_state;

typedef enum {
  LA64_FMT_NONE,
  LA64_FMT_1RI16,
  LA64_FMT_1RI21,
  LA64_FMT_1RI20,
  LA64_FMT_3R,
  LA64_FMT_2RI12,
  LA64_FMT_2RI16,
  LA64_FMT_I26,
  LA64_FMT_SYSTEM,
} loongarch64_Format;

typedef enum {
  LA64_CLASS_INVALID,
  LA64_CLASS_ALU,
  LA64_CLASS_LOAD,
  LA64_CLASS_STORE,
  LA64_CLASS_BRANCH,
  LA64_CLASS_JUMP,
  LA64_CLASS_SYSTEM,
} loongarch64_InsnClass;

typedef struct {
  uint8_t rd;
  uint8_t rj;
  uint8_t rk;
  sword_t imm;
  loongarch64_Format format;
  loongarch64_InsnClass iclass;
  bool is_control;
  bool block_end;
  bool uses_mem;
  bool writes_rd;
} loongarch64_InsnInfo;

/* ISA decode info */
typedef struct {
  uint32_t inst;
  loongarch64_InsnInfo info;
} loongarch64_ISADecodeInfo;

#endif
