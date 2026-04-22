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

#include <device/map.h>
#include <device/alarm.h>
#include <device/intr.h>
#include <utils.h>

static uint32_t *rtc_port_base = NULL;
static uint32_t *clint_base = NULL;

#define CLINT_MMIO_BASE 0xa0200000u
#define CLINT_MSIP      0x00
#define CLINT_MTIMECMP_LO 0x08
#define CLINT_MTIMECMP_HI 0x0c
#define CLINT_MTIME_LO   0x10
#define CLINT_MTIME_HI   0x14
#define CLINT_MMIO_SIZE  0x18

static inline uint64_t clint_read64(uint32_t offset) {
  uint32_t lo = clint_base[offset / 4];
  uint32_t hi = clint_base[offset / 4 + 1];
  return ((uint64_t)hi << 32) | lo;
}

static inline void clint_write64(uint32_t offset, uint64_t value) {
  clint_base[offset / 4] = (uint32_t)value;
  clint_base[offset / 4 + 1] = (uint32_t)(value >> 32);
}

static void clint_update_time(void) {
  clint_write64(CLINT_MTIME_LO, get_time());
}

static void clint_update_interrupts(void) {
  clint_update_time();

  if (clint_base[CLINT_MSIP / 4] & 1u) {
    dev_raise_sw_intr();
  } else {
    dev_lower_sw_intr();
  }

  uint64_t mtime = clint_read64(CLINT_MTIME_LO);
  uint64_t mtimecmp = clint_read64(CLINT_MTIMECMP_LO);
  if (mtimecmp != UINT64_MAX && mtime >= mtimecmp) {
    dev_raise_timer_intr();
  } else {
    dev_lower_timer_intr();
  }
}

static void rtc_io_handler(uint32_t offset, int len, bool is_write) {
  assert(offset == 0 || offset == 4);
  if (!is_write && offset == 4) {
    uint64_t us = get_time();
    rtc_port_base[0] = (uint32_t)us;
    rtc_port_base[1] = us >> 32;
  }
}

static void clint_io_handler(uint32_t offset, int len, bool is_write) {
  assert(len == 4);
  switch (offset) {
    case CLINT_MSIP:
      if (is_write) {
        clint_base[offset / 4] &= 1u;
      }
      break;
    case CLINT_MTIMECMP_LO:
    case CLINT_MTIMECMP_HI:
      break;
    case CLINT_MTIME_LO:
    case CLINT_MTIME_HI:
      if (!is_write) {
        clint_update_time();
      }
      break;
    default:
      panic("Unsupported CLINT offset %u", offset);
  }

  clint_update_interrupts();
}

#ifndef CONFIG_TARGET_AM
static void timer_intr() {
  if (nemu_state.state == NEMU_RUNNING) {
    clint_update_interrupts();
  }
}
#endif

void init_timer() {
  rtc_port_base = (uint32_t *)new_space(8);
  clint_base = (uint32_t *)new_space(CLINT_MMIO_SIZE);
  clint_base[CLINT_MSIP / 4] = 0;
  clint_write64(CLINT_MTIMECMP_LO, UINT64_MAX);
  clint_write64(CLINT_MTIME_LO, 0);
#ifdef CONFIG_HAS_PORT_IO
  add_pio_map ("rtc", CONFIG_RTC_PORT, rtc_port_base, 8, rtc_io_handler);
#else
  add_mmio_map("rtc", CONFIG_RTC_MMIO, rtc_port_base, 8, rtc_io_handler);
  add_mmio_map("clint", CLINT_MMIO_BASE, clint_base, CLINT_MMIO_SIZE, clint_io_handler);
#endif
  clint_update_interrupts();
  IFNDEF(CONFIG_TARGET_AM, add_alarm_handle(timer_intr));
}
