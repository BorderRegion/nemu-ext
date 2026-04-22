/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __DEVICE_SERIAL_H__
#define __DEVICE_SERIAL_H__

#include <common.h>

void init_serial(void);
void serial_update(void);
void serial_inject_string(const char *s);

#endif
