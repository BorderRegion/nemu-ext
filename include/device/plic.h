/***************************************************************************************
* Copyright (c) 2026 The myCPU contributors
*
* This file is part of an unofficial derivative repository based on NEMU.
* The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.
***************************************************************************************/

#ifndef __DEVICE_PLIC_H__
#define __DEVICE_PLIC_H__

#include <common.h>

enum {
  PLIC_IRQ_UART = 1,
  PLIC_IRQ_KEYBOARD = 2,
  PLIC_IRQ_VIRTIO_BLK = 3,
};

void init_plic(void);
void plic_raise_irq(uint32_t irq);
void plic_lower_irq(uint32_t irq);

#endif
