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
#include <device/plic.h>
#include <device/serial.h>
#include <utils.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>

/* http://en.wikibooks.org/wiki/Serial_Programming/8250_UART_Programming */
// NOTE: this is compatible to 16550

#define UART_RBR_THR_DLL 0
#define UART_IER_DLM     1
#define UART_IIR_FCR     2
#define UART_LCR         3
#define UART_MCR         4
#define UART_LSR         5
#define UART_MSR         6
#define UART_SCR         7

#define UART_LCR_DLAB    0x80
#define UART_IER_RDI     0x01
#define UART_IIR_NO_INT  0x01
#define UART_IIR_RDA     0x04
#define UART_LSR_DR      0x01
#define UART_LSR_THRE    0x20
#define UART_LSR_TEMT    0x40

#define UART_RX_FIFO_LEN 1024

static uint8_t *serial_base = NULL;
static uint8_t rx_fifo[UART_RX_FIFO_LEN];
static int rx_head = 0;
static int rx_tail = 0;
#ifdef CONFIG_SERIAL_INPUT_FIFO
static int serial_fifo_fd = -1;
static const char *serial_fifo_path = "/tmp/nemu.serial";
#endif

static bool rx_fifo_empty(void) {
  return rx_head == rx_tail;
}

static bool rx_fifo_full(void) {
  return ((rx_tail + 1) % UART_RX_FIFO_LEN) == rx_head;
}

static void serial_refresh_irq(void) {
  if (!rx_fifo_empty() && (serial_base[UART_IER_DLM] & UART_IER_RDI)) {
    plic_raise_irq(PLIC_IRQ_UART);
  } else {
    plic_lower_irq(PLIC_IRQ_UART);
  }
}

static void rx_fifo_push(uint8_t ch) {
  if (rx_fifo_full()) {
    return;
  }
  rx_fifo[rx_tail] = ch;
  rx_tail = (rx_tail + 1) % UART_RX_FIFO_LEN;
  serial_refresh_irq();
}

static uint8_t rx_fifo_pop(void) {
  if (rx_fifo_empty()) {
    serial_refresh_irq();
    return 0;
  }

  uint8_t ch = rx_fifo[rx_head];
  rx_head = (rx_head + 1) % UART_RX_FIFO_LEN;
  serial_refresh_irq();
  return ch;
}


static void serial_putc(char ch) {
  MUXDEF(CONFIG_TARGET_AM, putch(ch), putc(ch, stderr));
}

static void serial_sync_status(void) {
  serial_base[UART_LSR] = UART_LSR_THRE | UART_LSR_TEMT;
  if (!rx_fifo_empty()) {
    serial_base[UART_LSR] |= UART_LSR_DR;
  }

  serial_base[UART_IIR_FCR] = rx_fifo_empty() || !(serial_base[UART_IER_DLM] & UART_IER_RDI)
    ? UART_IIR_NO_INT
    : UART_IIR_RDA;
}

static bool dlab_enabled(void) {
  return (serial_base[UART_LCR] & UART_LCR_DLAB) != 0;
}

static void serial_io_handler(uint32_t offset, int len, bool is_write) {
  assert(len == 1);
  switch (offset) {
    case UART_RBR_THR_DLL:
      if (dlab_enabled()) {
        break;
      }
      if (is_write) {
        serial_putc(serial_base[UART_RBR_THR_DLL]);
      } else {
        serial_base[UART_RBR_THR_DLL] = rx_fifo_pop();
      }
      break;
    case UART_IER_DLM:
      break;
    case UART_IIR_FCR:
      if (is_write && (serial_base[UART_IIR_FCR] & 0x02)) {
        rx_head = rx_tail = 0;
      }
      break;
    case UART_LCR:
    case UART_MCR:
    case UART_MSR:
    case UART_SCR:
      break;
    case UART_LSR:
      if (is_write) {
        panic("do not support writing LSR");
      }
      break;
    default: panic("do not support offset = %d", offset);
  }

  serial_sync_status();
  serial_refresh_irq();
}

static void serial_fifo_open(void) {
#ifdef CONFIG_SERIAL_INPUT_FIFO
  struct stat st;
  if (stat(serial_fifo_path, &st) != 0) {
    if (mkfifo(serial_fifo_path, 0666) != 0 && errno != EEXIST) {
      return;
    }
  }

  if (serial_fifo_fd < 0) {
    serial_fifo_fd = open(serial_fifo_path, O_RDONLY | O_NONBLOCK);
  }
#endif
}

void serial_update(void) {
#ifdef CONFIG_SERIAL_INPUT_FIFO
  serial_fifo_open();
  if (serial_fifo_fd < 0) {
    serial_sync_status();
    serial_refresh_irq();
    return;
  }

  uint8_t buf[64];
  ssize_t nread = read(serial_fifo_fd, buf, sizeof(buf));
  if (nread > 0) {
    for (ssize_t i = 0; i < nread; i++) {
      rx_fifo_push(buf[i]);
    }
  } else if (nread == 0) {
    close(serial_fifo_fd);
    serial_fifo_fd = -1;
  }
#endif
  serial_sync_status();
  serial_refresh_irq();
}

void serial_inject_string(const char *s) {
  if (s == NULL) {
    return;
  }
  for (; *s != '\0'; s++) {
    rx_fifo_push((uint8_t)*s);
  }
  serial_sync_status();
  serial_refresh_irq();
}

void init_serial() {
  serial_base = new_space(8);
  memset(serial_base, 0, 8);
  serial_sync_status();
#ifdef CONFIG_HAS_PORT_IO
  add_pio_map ("serial", CONFIG_SERIAL_PORT, serial_base, 8, serial_io_handler);
#else
  add_mmio_map("serial", CONFIG_SERIAL_MMIO, serial_base, 8, serial_io_handler);
#endif
  serial_fifo_open();
  serial_refresh_irq();
}
