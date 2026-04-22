/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __ISA_LOONGARCH64_FRONTEND_H__
#define __ISA_LOONGARCH64_FRONTEND_H__

#include <isa.h>

void loongarch64_decode(uint32_t inst, loongarch64_InsnInfo *info);

#endif
