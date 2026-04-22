/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __ENGINE_HYBRID_DBT_LOONGARCH_IR_H__
#define __ENGINE_HYBRID_DBT_LOONGARCH_IR_H__

#include <common.h>
#include <isa.h>

typedef enum {
  LA64_IR_NOP,
  LA64_IR_ALU,
  LA64_IR_LOAD,
  LA64_IR_STORE,
  LA64_IR_BRANCH,
  LA64_IR_JUMP,
  LA64_IR_SYSTEM,
  LA64_IR_EXIT,
} la64_ir_opcode_t;

typedef enum {
  LA64_IR_KIND_INVALID,
  LA64_IR_KIND_PCADDU12I,
  LA64_IR_KIND_ADDI_W,
  LA64_IR_KIND_ADDI_D,
  LA64_IR_KIND_ADD_W,
  LA64_IR_KIND_ADD_D,
  LA64_IR_KIND_SUB_W,
  LA64_IR_KIND_SUB_D,
  LA64_IR_KIND_SLT,
  LA64_IR_KIND_SLTU,
  LA64_IR_KIND_AND,
  LA64_IR_KIND_OR,
  LA64_IR_KIND_XOR,
  LA64_IR_KIND_SLL_W,
  LA64_IR_KIND_SRL_W,
  LA64_IR_KIND_SRA_W,
  LA64_IR_KIND_LD_W,
  LA64_IR_KIND_LD_D,
  LA64_IR_KIND_LD_WU,
  LA64_IR_KIND_ST_W,
  LA64_IR_KIND_ST_D,
  LA64_IR_KIND_BEQZ,
  LA64_IR_KIND_BNEZ,
  LA64_IR_KIND_BEQ,
  LA64_IR_KIND_BNE,
  LA64_IR_KIND_BLT,
  LA64_IR_KIND_BGE,
  LA64_IR_KIND_BLTU,
  LA64_IR_KIND_BGEU,
  LA64_IR_KIND_B,
  LA64_IR_KIND_BL,
  LA64_IR_KIND_JIRL,
  LA64_IR_KIND_CSRRD,
  LA64_IR_KIND_CSRWR,
  LA64_IR_KIND_CSRXCHG,
  LA64_IR_KIND_ERTN,
  LA64_IR_KIND_BREAK,
  LA64_IR_KIND_SYSCALL,
} la64_ir_kind_t;

typedef enum {
  LA64_IR_EXIT_NONE,
  LA64_IR_EXIT_FALLTHROUGH,
  LA64_IR_EXIT_COND_BRANCH,
  LA64_IR_EXIT_DIRECT_JUMP,
  LA64_IR_EXIT_INDIRECT_JUMP,
  LA64_IR_EXIT_TRAP,
} la64_ir_exit_kind_t;

typedef struct {
  la64_ir_opcode_t opcode;
  la64_ir_kind_t kind;
  uint32_t inst;
  vaddr_t pc;
  uint8_t rd;
  uint8_t rj;
  uint8_t rk;
  sword_t imm;
  bool writes_rd;
  bool uses_mem;
  bool is_control;
} la64_ir_inst_t;

typedef struct la64_ir_block {
  vaddr_t guest_pc;
  int nr_inst;
  la64_ir_exit_kind_t exit_kind;
  vaddr_t fallthrough_pc;
  vaddr_t taken_pc;
  vaddr_t direct_target_pc;
  la64_ir_inst_t insts[16];
} la64_ir_block_t;

void la64_ir_block_init(la64_ir_block_t *block, vaddr_t pc);
void la64_ir_block_seed_stub(la64_ir_block_t *block, vaddr_t pc, uint32_t inst, bool block_end);
void la64_ir_lower_inst(la64_ir_inst_t *ir, vaddr_t pc, uint32_t inst, const loongarch64_InsnInfo *info);
void la64_ir_block_set_exit(la64_ir_block_t *block, la64_ir_exit_kind_t kind, vaddr_t fallthrough_pc,
    vaddr_t taken_pc, vaddr_t direct_target_pc);
void la64_ir_block_dump(const la64_ir_block_t *block);

#endif
