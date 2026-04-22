/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#include "ir.h"
#include <stdio.h>
#include <string.h>

static const char *la64_ir_opcode_name(la64_ir_opcode_t opcode) {
  switch (opcode) {
    case LA64_IR_NOP: return "nop";
    case LA64_IR_ALU: return "alu";
    case LA64_IR_LOAD: return "load";
    case LA64_IR_STORE: return "store";
    case LA64_IR_BRANCH: return "branch";
    case LA64_IR_JUMP: return "jump";
    case LA64_IR_SYSTEM: return "system";
    case LA64_IR_EXIT: return "exit";
    default: return "unknown";
  }
}

static const char *la64_ir_kind_name(la64_ir_kind_t kind) {
  switch (kind) {
    case LA64_IR_KIND_PCADDU12I: return "pcaddu12i";
    case LA64_IR_KIND_ADDI_W: return "addi.w";
    case LA64_IR_KIND_ADDI_D: return "addi.d";
    case LA64_IR_KIND_ADD_W: return "add.w";
    case LA64_IR_KIND_ADD_D: return "add.d";
    case LA64_IR_KIND_SUB_W: return "sub.w";
    case LA64_IR_KIND_SUB_D: return "sub.d";
    case LA64_IR_KIND_SLT: return "slt";
    case LA64_IR_KIND_SLTU: return "sltu";
    case LA64_IR_KIND_AND: return "and";
    case LA64_IR_KIND_OR: return "or";
    case LA64_IR_KIND_XOR: return "xor";
    case LA64_IR_KIND_SLL_W: return "sll.w";
    case LA64_IR_KIND_SRL_W: return "srl.w";
    case LA64_IR_KIND_SRA_W: return "sra.w";
    case LA64_IR_KIND_LD_W: return "ld.w";
    case LA64_IR_KIND_LD_D: return "ld.d";
    case LA64_IR_KIND_LD_WU: return "ld.wu";
    case LA64_IR_KIND_ST_W: return "st.w";
    case LA64_IR_KIND_ST_D: return "st.d";
    case LA64_IR_KIND_BEQZ: return "beqz";
    case LA64_IR_KIND_BNEZ: return "bnez";
    case LA64_IR_KIND_BEQ: return "beq";
    case LA64_IR_KIND_BNE: return "bne";
    case LA64_IR_KIND_BLT: return "blt";
    case LA64_IR_KIND_BGE: return "bge";
    case LA64_IR_KIND_BLTU: return "bltu";
    case LA64_IR_KIND_BGEU: return "bgeu";
    case LA64_IR_KIND_B: return "b";
    case LA64_IR_KIND_BL: return "bl";
    case LA64_IR_KIND_JIRL: return "jirl";
    case LA64_IR_KIND_CSRRD: return "csrrd";
    case LA64_IR_KIND_CSRWR: return "csrwr";
    case LA64_IR_KIND_CSRXCHG: return "csrxchg";
    case LA64_IR_KIND_ERTN: return "ertn";
    case LA64_IR_KIND_BREAK: return "break";
    case LA64_IR_KIND_SYSCALL: return "syscall";
    default: return "invalid";
  }
}

static const char *la64_ir_exit_kind_name(la64_ir_exit_kind_t kind) {
  switch (kind) {
    case LA64_IR_EXIT_NONE: return "none";
    case LA64_IR_EXIT_FALLTHROUGH: return "fallthrough";
    case LA64_IR_EXIT_COND_BRANCH: return "cond_branch";
    case LA64_IR_EXIT_DIRECT_JUMP: return "direct_jump";
    case LA64_IR_EXIT_INDIRECT_JUMP: return "indirect_jump";
    case LA64_IR_EXIT_TRAP: return "trap";
    default: return "unknown";
  }
}

static la64_ir_kind_t la64_ir_decode_kind(uint32_t inst) {
  uint32_t top6 = BITS(inst, 31, 26);
  uint32_t top7 = BITS(inst, 31, 25);
  uint32_t top10 = BITS(inst, 31, 22);
  uint32_t top17 = BITS(inst, 31, 15);

  if ((inst & 0xff000000u) == 0x04000000u) {
    uint32_t rj = BITS(inst, 9, 5);
    if (rj == 0) return LA64_IR_KIND_CSRRD;
    if (rj == 1) return LA64_IR_KIND_CSRWR;
    return LA64_IR_KIND_CSRXCHG;
  }

  if (inst == 0x06483800u) {
    return LA64_IR_KIND_ERTN;
  }

  if ((inst & 0xffff8000u) == 0x002a0000u) {
    return LA64_IR_KIND_BREAK;
  }

  if ((inst & 0xffff8000u) == 0x002b0000u) {
    return LA64_IR_KIND_SYSCALL;
  }

  switch (top17) {
    case 0x20: return LA64_IR_KIND_ADD_W;
    case 0x21: return LA64_IR_KIND_ADD_D;
    case 0x22: return LA64_IR_KIND_SUB_W;
    case 0x23: return LA64_IR_KIND_SUB_D;
    case 0x24: return LA64_IR_KIND_SLT;
    case 0x25: return LA64_IR_KIND_SLTU;
    case 0x29: return LA64_IR_KIND_AND;
    case 0x2a: return LA64_IR_KIND_OR;
    case 0x2b: return LA64_IR_KIND_XOR;
    case 0x2e: return LA64_IR_KIND_SLL_W;
    case 0x2f: return LA64_IR_KIND_SRL_W;
    case 0x30: return LA64_IR_KIND_SRA_W;
    default: break;
  }

  switch (top6) {
    case 0x02: return LA64_IR_KIND_ADDI_W;
    case 0x0b: return LA64_IR_KIND_ADDI_D;
    case 0x10: return LA64_IR_KIND_BEQZ;
    case 0x11: return LA64_IR_KIND_BNEZ;
    case 0x13: return LA64_IR_KIND_JIRL;
    case 0x14: return LA64_IR_KIND_B;
    case 0x15: return LA64_IR_KIND_BL;
    case 0x16: return LA64_IR_KIND_BEQ;
    case 0x17: return LA64_IR_KIND_BNE;
    case 0x18: return LA64_IR_KIND_BLT;
    case 0x19: return LA64_IR_KIND_BGE;
    case 0x1a: return LA64_IR_KIND_BLTU;
    case 0x1b: return LA64_IR_KIND_BGEU;
    default: break;
  }

  if (top7 == 0x0e) {
    return LA64_IR_KIND_PCADDU12I;
  }
  if (top10 == 0x0a2) {
    return LA64_IR_KIND_LD_W;
  }
  if (top10 == 0x0a3) {
    return LA64_IR_KIND_LD_D;
  }
  if (top10 == 0x0aa) {
    return LA64_IR_KIND_LD_WU;
  }
  if (top10 == 0x0a6) {
    return LA64_IR_KIND_ST_W;
  }
  if (top10 == 0x0a7) {
    return LA64_IR_KIND_ST_D;
  }

  return LA64_IR_KIND_INVALID;
}

void la64_ir_block_init(la64_ir_block_t *block, vaddr_t pc) {
  memset(block, 0, sizeof(*block));
  block->guest_pc = pc;
}

void la64_ir_lower_inst(la64_ir_inst_t *ir, vaddr_t pc, uint32_t inst, const loongarch64_InsnInfo *info) {
  memset(ir, 0, sizeof(*ir));
  ir->inst = inst;
  ir->pc = pc;
  ir->kind = la64_ir_decode_kind(inst);
  ir->rd = info->rd;
  ir->rj = info->rj;
  ir->rk = info->rk;
  ir->imm = info->imm;
  ir->writes_rd = info->writes_rd;
  ir->uses_mem = info->uses_mem;
  ir->is_control = info->is_control;

  switch (info->iclass) {
    case LA64_CLASS_ALU: ir->opcode = LA64_IR_ALU; break;
    case LA64_CLASS_LOAD: ir->opcode = LA64_IR_LOAD; break;
    case LA64_CLASS_STORE: ir->opcode = LA64_IR_STORE; break;
    case LA64_CLASS_BRANCH: ir->opcode = LA64_IR_BRANCH; break;
    case LA64_CLASS_JUMP: ir->opcode = LA64_IR_JUMP; break;
    case LA64_CLASS_SYSTEM: ir->opcode = LA64_IR_SYSTEM; break;
    default: ir->opcode = LA64_IR_NOP; break;
  }
}

void la64_ir_block_set_exit(la64_ir_block_t *block, la64_ir_exit_kind_t kind, vaddr_t fallthrough_pc,
    vaddr_t taken_pc, vaddr_t direct_target_pc) {
  block->exit_kind = kind;
  block->fallthrough_pc = fallthrough_pc;
  block->taken_pc = taken_pc;
  block->direct_target_pc = direct_target_pc;
}

void la64_ir_block_seed_stub(la64_ir_block_t *block, vaddr_t pc, uint32_t inst, bool block_end) {
  la64_ir_block_init(block, pc);
  block->insts[0].opcode = block_end ? LA64_IR_EXIT : LA64_IR_ALU;
  block->insts[0].inst = inst;
  block->insts[0].pc = pc;
  block->nr_inst = 1;
}

void la64_ir_block_dump(const la64_ir_block_t *block) {
  printf("ir " FMT_WORD ": nr_inst=%d exit_kind=%s fallthrough=" FMT_WORD
         " taken=" FMT_WORD " direct=" FMT_WORD "\n",
      block->guest_pc, block->nr_inst, la64_ir_exit_kind_name(block->exit_kind),
      block->fallthrough_pc, block->taken_pc, block->direct_target_pc);
  for (int i = 0; i < block->nr_inst; i++) {
    const la64_ir_inst_t *ir = &block->insts[i];
    printf("  [%02d] pc=" FMT_WORD " op=%s kind=%s inst=0x%08x rd=%d rj=%d rk=%d imm=%" PRId64
           " wr=%d mem=%d ctrl=%d\n",
        i, ir->pc, la64_ir_opcode_name(ir->opcode), la64_ir_kind_name(ir->kind),
        ir->inst, ir->rd, ir->rj, ir->rk, (int64_t)ir->imm,
        ir->writes_rd, ir->uses_mem, ir->is_control);
  }
}
