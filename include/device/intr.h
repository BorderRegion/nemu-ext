/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __DEVICE_INTR_H__
#define __DEVICE_INTR_H__

#include <common.h>

void dev_raise_intr(void);
void dev_raise_ext_intr(void);
void dev_raise_timer_intr(void);
void dev_raise_sw_intr(void);

void dev_lower_ext_intr(void);
void dev_lower_timer_intr(void);
void dev_lower_sw_intr(void);

#endif
