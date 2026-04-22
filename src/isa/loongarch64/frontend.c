/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#include "frontend.h"
#include <string.h>

enum {
  LA64_3R_ADD_W = 0x20,
  LA64_3R_ADD_D = 0x21,
  LA64_3R_SUB_W = 0x22,
  LA64_3R_SUB_D = 0x23,
  LA64_3R_SLT   = 0x24,
  LA64_3R_SLTU  = 0x25,
  LA64_3R_AND   = 0x29,
  LA64_3R_OR    = 0x2a,
  LA64_3R_XOR   = 0x2b,
  LA64_3R_SLL_W = 0x2e,
  LA64_3R_SRL_W = 0x2f,
  LA64_3R_SRA_W = 0x30,
};

static inline sword_t decode_la64_branch16(uint32_t inst) {
  return SEXT(BITS(inst, 25, 10), 16) << 2;
}

static inline sword_t decode_la64_branch21(uint32_t inst) {
  uint32_t imm21 = BITS(inst, 25, 10) | (BITS(inst, 4, 0) << 16);
  return SEXT(imm21, 21) << 2;
}

static inline sword_t decode_la64_i26(uint32_t inst) {
  uint32_t imm26 = BITS(inst, 25, 10) | (BITS(inst, 9, 0) << 16);
  return SEXT(imm26, 26) << 2;
}

void loongarch64_decode(uint32_t inst, loongarch64_InsnInfo *info) {
  memset(info, 0, sizeof(*info));
  info->rd = BITS(inst, 4, 0);
  info->rj = BITS(inst, 9, 5);
  info->rk = BITS(inst, 14, 10);
  info->imm = SEXT(BITS(inst, 21, 10), 12);
  info->iclass = LA64_CLASS_ALU;
  info->format = LA64_FMT_2RI12;
  info->writes_rd = true;

  uint32_t top6 = BITS(inst, 31, 26);
  uint32_t top10 = BITS(inst, 31, 22);
  uint32_t top17 = BITS(inst, 31, 15);

  if ((inst & 0xff000000u) == 0x04000000u) {
    info->iclass = LA64_CLASS_SYSTEM;
    info->format = LA64_FMT_SYSTEM;
    info->imm = BITS(inst, 23, 10);
    info->writes_rd = true;
    info->block_end = true;
    return;
  }

  if (inst == 0x06483800u) {
    info->iclass = LA64_CLASS_SYSTEM;
    info->format = LA64_FMT_SYSTEM;
    info->is_control = true;
    info->block_end = true;
    info->writes_rd = false;
    return;
  }

  if ((inst & 0xffff8000u) == 0x002a0000u || (inst & 0xffff8000u) == 0x002b0000u) {
    info->iclass = LA64_CLASS_SYSTEM;
    info->format = LA64_FMT_SYSTEM;
    info->imm = BITS(inst, 14, 0);
    info->is_control = true;
    info->block_end = true;
    info->writes_rd = false;
    return;
  }

  switch (top17) {
    case LA64_3R_ADD_W:
    case LA64_3R_ADD_D:
    case LA64_3R_SUB_W:
    case LA64_3R_SUB_D:
    case LA64_3R_SLT:
    case LA64_3R_SLTU:
    case LA64_3R_AND:
    case LA64_3R_OR:
    case LA64_3R_XOR:
    case LA64_3R_SLL_W:
    case LA64_3R_SRL_W:
    case LA64_3R_SRA_W:
      info->iclass = LA64_CLASS_ALU;
      info->format = LA64_FMT_3R;
      info->imm = 0;
      return;
    default:
      break;
  }

  switch (top6) {
    case 0x02:
    case 0x0b:
      info->iclass = LA64_CLASS_ALU;
      info->format = LA64_FMT_2RI12;
      info->imm = SEXT(BITS(inst, 21, 10), 12);
      break;
    case 0x10:
    case 0x11:
      info->iclass = LA64_CLASS_BRANCH;
      info->format = LA64_FMT_1RI21;
      info->imm = decode_la64_branch21(inst);
      info->rd = 0;
      info->rk = 0;
      info->is_control = true;
      info->block_end = true;
      info->writes_rd = false;
      break;
    case 0x07:
      info->iclass = LA64_CLASS_ALU;
      info->format = LA64_FMT_1RI20;
      info->imm = SEXT(BITS(inst, 24, 5), 20) << 12;
      break;
    case 0x13:
      info->iclass = LA64_CLASS_JUMP;
      info->format = LA64_FMT_1RI16;
      info->imm = decode_la64_branch16(inst);
      info->is_control = true;
      info->block_end = true;
      break;
    case 0x14:
    case 0x15:
      info->iclass = LA64_CLASS_JUMP;
      info->format = LA64_FMT_I26;
      info->imm = decode_la64_i26(inst);
      info->rj = 0;
      info->rk = 0;
      info->is_control = true;
      info->block_end = true;
      info->writes_rd = (top6 == 0x15);
      info->rd = (top6 == 0x15) ? 1 : 0;
      break;
    case 0x16:
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1a:
    case 0x1b:
      info->iclass = LA64_CLASS_BRANCH;
      info->format = LA64_FMT_2RI16;
      info->imm = decode_la64_branch16(inst);
      info->is_control = true;
      info->block_end = true;
      info->writes_rd = false;
      break;
    default:
      break;
  }

  switch (top10) {
    case 0x0a2:
    case 0x0a3:
    case 0x0aa:
      info->iclass = LA64_CLASS_LOAD;
      info->format = LA64_FMT_2RI12;
      info->uses_mem = true;
      break;
    case 0x0a6:
    case 0x0a7:
      info->iclass = LA64_CLASS_STORE;
      info->format = LA64_FMT_2RI12;
      info->uses_mem = true;
      info->writes_rd = false;
      break;
    default:
      break;
  }

}
