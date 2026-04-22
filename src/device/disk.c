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
#include <memory/host.h>
#include <memory/paddr.h>
#include <utils.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>

#define VIRTIO_MMIO_MAGIC_VALUE        0x000
#define VIRTIO_MMIO_VERSION            0x004
#define VIRTIO_MMIO_DEVICE_ID          0x008
#define VIRTIO_MMIO_VENDOR_ID          0x00c
#define VIRTIO_MMIO_DEVICE_FEATURES    0x010
#define VIRTIO_MMIO_DEVICE_FEATURES_SEL 0x014
#define VIRTIO_MMIO_DRIVER_FEATURES    0x020
#define VIRTIO_MMIO_DRIVER_FEATURES_SEL 0x024
#define VIRTIO_MMIO_QUEUE_SEL          0x030
#define VIRTIO_MMIO_QUEUE_NUM_MAX      0x034
#define VIRTIO_MMIO_QUEUE_NUM          0x038
#define VIRTIO_MMIO_QUEUE_READY        0x044
#define VIRTIO_MMIO_QUEUE_NOTIFY       0x050
#define VIRTIO_MMIO_INTERRUPT_STATUS   0x060
#define VIRTIO_MMIO_INTERRUPT_ACK      0x064
#define VIRTIO_MMIO_STATUS             0x070
#define VIRTIO_MMIO_QUEUE_DESC_LOW     0x080
#define VIRTIO_MMIO_QUEUE_DESC_HIGH    0x084
#define VIRTIO_MMIO_QUEUE_AVAIL_LOW    0x090
#define VIRTIO_MMIO_QUEUE_AVAIL_HIGH   0x094
#define VIRTIO_MMIO_QUEUE_USED_LOW     0x0a0
#define VIRTIO_MMIO_QUEUE_USED_HIGH    0x0a4
#define VIRTIO_MMIO_CONFIG_GENERATION  0x0fc
#define VIRTIO_MMIO_CONFIG             0x100

#define VIRTIO_MMIO_INT_VRING          0x1

#define VIRTIO_ID_BLOCK                2

#define VIRTIO_BLK_F_BLK_SIZE          6
#define VIRTIO_F_VERSION_1             32

#define VIRTIO_CONFIG_S_DRIVER_OK      0x4

#define VIRTIO_BLK_T_IN                0
#define VIRTIO_BLK_T_OUT               1
#define VIRTIO_BLK_T_FLUSH             4
#define VIRTIO_BLK_T_GET_ID            8

#define VIRTIO_BLK_S_OK                0
#define VIRTIO_BLK_S_IOERR             1
#define VIRTIO_BLK_S_UNSUPP            2

#define VRING_DESC_F_NEXT              1
#define VRING_DESC_F_WRITE             2

#define VIRTIO_BLK_QUEUE_NUM_MAX       8
#define VIRTIO_BLK_MMIO_SIZE           0x200
#define VIRTIO_BLK_SECTOR_SIZE         512
#define VIRTIO_BLK_DEFAULT_SIZE        (16 * 1024 * 1024ULL)
#define VIRTIO_BLK_MAX_CHAIN           32
#define VIRTIO_BLK_ID_STRING           "nemu-virtio-blk"

typedef struct {
  uint64_t addr;
  uint32_t len;
  uint16_t flags;
  uint16_t next;
} virtq_desc_t;

typedef struct {
  uint32_t type;
  uint32_t ioprio;
  uint64_t sector;
} virtio_blk_outhdr_t;

typedef struct {
  uint16_t num;
  uint16_t ready;
  uint16_t last_avail_idx;
  uint16_t used_idx;
  uint64_t desc_addr;
  uint64_t avail_addr;
  uint64_t used_addr;
} virtio_queue_t;

static uint8_t *disk_mmio = NULL;
static virtio_queue_t blk_queue = {};
static uint32_t device_features_sel = 0;
static uint32_t driver_features_sel = 0;
static uint32_t driver_features[2] = {};
static uint32_t queue_sel = 0;
static uint32_t interrupt_status = 0;
static uint32_t device_status = 0;
static uint64_t disk_size = 0;
static int disk_fd = -1;
static bool disk_readonly = false;
static uint8_t *ram_disk = NULL;

static inline uint16_t mmio_read16(uint32_t offset) {
  return host_read(disk_mmio + offset, 2);
}

static inline uint32_t mmio_read32(uint32_t offset) {
  return host_read(disk_mmio + offset, 4);
}

static inline void mmio_write16(uint32_t offset, uint16_t value) {
  host_write(disk_mmio + offset, 2, value);
}

static inline void mmio_write32(uint32_t offset, uint32_t value) {
  host_write(disk_mmio + offset, 4, value);
}

static inline uint16_t phys_read16(paddr_t addr) {
  return paddr_read(addr, 2);
}

static inline uint32_t phys_read32(paddr_t addr) {
  return paddr_read(addr, 4);
}

static inline uint64_t phys_read64(paddr_t addr) {
  return paddr_read(addr, 8);
}

static inline void phys_write16(paddr_t addr, uint16_t value) {
  paddr_write(addr, 2, value);
}

static inline void phys_write32(paddr_t addr, uint32_t value) {
  paddr_write(addr, 4, value);
}

static inline void phys_write64(paddr_t addr, uint64_t value) {
  paddr_write(addr, 8, value);
}

static uint32_t virtio_device_features_page(uint32_t sel) {
  if (sel == 0) {
    return 1u << VIRTIO_BLK_F_BLK_SIZE;
  }
  if (sel == 1) {
    return 1u << (VIRTIO_F_VERSION_1 - 32);
  }
  return 0;
}

static void virtio_refresh_irq(void) {
  if (interrupt_status != 0) {
    plic_raise_irq(PLIC_IRQ_VIRTIO_BLK);
  } else {
    plic_lower_irq(PLIC_IRQ_VIRTIO_BLK);
  }
}

static void virtio_reset(void) {
  memset(&blk_queue, 0, sizeof(blk_queue));
  memset(driver_features, 0, sizeof(driver_features));
  device_features_sel = 0;
  driver_features_sel = 0;
  queue_sel = 0;
  interrupt_status = 0;
  device_status = 0;
  virtio_refresh_irq();
}

static void disk_update_config_space(void) {
  memset(disk_mmio + VIRTIO_MMIO_CONFIG, 0, VIRTIO_BLK_MMIO_SIZE - VIRTIO_MMIO_CONFIG);
  host_write(disk_mmio + VIRTIO_MMIO_CONFIG, 8, disk_size / VIRTIO_BLK_SECTOR_SIZE);
  host_write(disk_mmio + VIRTIO_MMIO_CONFIG + 0x14, 4, VIRTIO_BLK_SECTOR_SIZE);
}

static int disk_backing_read(uint64_t offset, void *buf, size_t len) {
  if (offset + len > disk_size) {
    return -1;
  }
  if (disk_fd >= 0) {
    return pread(disk_fd, buf, len, (off_t)offset) == (ssize_t)len ? 0 : -1;
  }
  memcpy(buf, ram_disk + offset, len);
  return 0;
}

static int disk_backing_write(uint64_t offset, const void *buf, size_t len) {
  if (offset + len > disk_size || disk_readonly) {
    return -1;
  }
  if (disk_fd >= 0) {
    return pwrite(disk_fd, buf, len, (off_t)offset) == (ssize_t)len ? 0 : -1;
  }
  memcpy(ram_disk + offset, buf, len);
  return 0;
}

static int disk_backing_flush(void) {
  if (disk_fd >= 0 && !disk_readonly) {
    return fsync(disk_fd);
  }
  return 0;
}

static virtq_desc_t virtq_load_desc(uint16_t idx) {
  paddr_t base = blk_queue.desc_addr + (paddr_t)idx * 16;
  virtq_desc_t d = {};
  d.addr = phys_read64(base + 0);
  d.len = phys_read32(base + 8);
  d.flags = phys_read16(base + 12);
  d.next = phys_read16(base + 14);
  return d;
}

static void virtio_complete(uint16_t head, uint32_t len) {
  uint16_t used_slot = blk_queue.used_idx % blk_queue.num;
  paddr_t used_elem = blk_queue.used_addr + 4 + (paddr_t)used_slot * 8;
  phys_write32(used_elem + 0, head);
  phys_write32(used_elem + 4, len);
  blk_queue.used_idx++;
  phys_write16(blk_queue.used_addr + 2, blk_queue.used_idx);
  interrupt_status |= VIRTIO_MMIO_INT_VRING;
  virtio_refresh_irq();
}

static void write_status_byte(uint64_t addr, uint8_t status) {
  paddr_write((paddr_t)addr, 1, status);
}

static int copy_from_guest(uint64_t addr, uint8_t *buf, uint32_t len) {
  for (uint32_t i = 0; i < len; i++) {
    buf[i] = paddr_read((paddr_t)addr + i, 1);
  }
  return 0;
}

static int copy_to_guest(uint64_t addr, const uint8_t *buf, uint32_t len) {
  for (uint32_t i = 0; i < len; i++) {
    paddr_write((paddr_t)addr + i, 1, buf[i]);
  }
  return 0;
}

static void virtio_process_chain(uint16_t head) {
  virtq_desc_t chain[VIRTIO_BLK_MAX_CHAIN];
  int nr_desc = 0;
  uint16_t cur = head;

  while (nr_desc < VIRTIO_BLK_MAX_CHAIN) {
    chain[nr_desc++] = virtq_load_desc(cur);
    if ((chain[nr_desc - 1].flags & VRING_DESC_F_NEXT) == 0) {
      break;
    }
    cur = chain[nr_desc - 1].next;
  }

  if (nr_desc < 2) {
    return;
  }

  virtio_blk_outhdr_t hdr = {};
  hdr.type = phys_read32((paddr_t)chain[0].addr + 0);
  hdr.ioprio = phys_read32((paddr_t)chain[0].addr + 4);
  hdr.sector = phys_read64((paddr_t)chain[0].addr + 8);

  virtq_desc_t *status_desc = &chain[nr_desc - 1];
  uint8_t status = VIRTIO_BLK_S_OK;
  uint64_t disk_offset = hdr.sector * VIRTIO_BLK_SECTOR_SIZE;
  uint32_t total_len = 0;

  if ((status_desc->flags & VRING_DESC_F_WRITE) == 0 || status_desc->len < 1) {
    return;
  }

  switch (hdr.type) {
    case VIRTIO_BLK_T_IN:
    case VIRTIO_BLK_T_OUT: {
      uint8_t bounce[VIRTIO_BLK_SECTOR_SIZE];
      for (int i = 1; i < nr_desc - 1; i++) {
        virtq_desc_t *d = &chain[i];
        if ((hdr.type == VIRTIO_BLK_T_IN && (d->flags & VRING_DESC_F_WRITE) == 0) ||
            (hdr.type == VIRTIO_BLK_T_OUT && (d->flags & VRING_DESC_F_WRITE) != 0)) {
          status = VIRTIO_BLK_S_IOERR;
          break;
        }
        uint32_t done = 0;
        while (done < d->len) {
          uint32_t chunk = d->len - done;
          if (chunk > sizeof(bounce)) {
            chunk = sizeof(bounce);
          }
          if (hdr.type == VIRTIO_BLK_T_IN) {
            if (disk_backing_read(disk_offset, bounce, chunk) != 0 ||
                copy_to_guest(d->addr + done, bounce, chunk) != 0) {
              status = VIRTIO_BLK_S_IOERR;
              break;
            }
          } else {
            if (copy_from_guest(d->addr + done, bounce, chunk) != 0 ||
                disk_backing_write(disk_offset, bounce, chunk) != 0) {
              status = VIRTIO_BLK_S_IOERR;
              break;
            }
          }
          done += chunk;
          disk_offset += chunk;
          total_len += chunk;
        }
        if (status != VIRTIO_BLK_S_OK) {
          break;
        }
      }
      break;
    }
    case VIRTIO_BLK_T_FLUSH:
      if (disk_backing_flush() != 0) {
        status = VIRTIO_BLK_S_IOERR;
      }
      break;
    case VIRTIO_BLK_T_GET_ID: {
      const char *id = VIRTIO_BLK_ID_STRING;
      size_t remaining = strlen(id);
      for (int i = 1; i < nr_desc - 1; i++) {
        virtq_desc_t *d = &chain[i];
        if ((d->flags & VRING_DESC_F_WRITE) == 0) {
          status = VIRTIO_BLK_S_IOERR;
          break;
        }
        for (uint32_t off = 0; off < d->len; off++) {
          uint8_t byte = remaining > 0 ? (uint8_t)*id++ : 0;
          if (remaining > 0) {
            remaining--;
          }
          paddr_write((paddr_t)d->addr + off, 1, byte);
          total_len++;
        }
      }
      break;
    }
    default:
      status = VIRTIO_BLK_S_UNSUPP;
      break;
  }

  write_status_byte(status_desc->addr, status);
  virtio_complete(head, total_len);
}

static void virtio_process_queue(void) {
  if (blk_queue.ready == 0 || blk_queue.num == 0 ||
      (device_status & VIRTIO_CONFIG_S_DRIVER_OK) == 0) {
    return;
  }

  uint16_t avail_idx = phys_read16(blk_queue.avail_addr + 2);
  while (blk_queue.last_avail_idx != avail_idx) {
    uint16_t slot = blk_queue.last_avail_idx % blk_queue.num;
    uint16_t head = phys_read16(blk_queue.avail_addr + 4 + (paddr_t)slot * 2);
    virtio_process_chain(head);
    blk_queue.last_avail_idx++;
  }
}

static void virtio_sync_common_regs(void) {
  mmio_write32(VIRTIO_MMIO_MAGIC_VALUE, 0x74726976u);
  mmio_write32(VIRTIO_MMIO_VERSION, 2);
  mmio_write32(VIRTIO_MMIO_DEVICE_ID, VIRTIO_ID_BLOCK);
  mmio_write32(VIRTIO_MMIO_VENDOR_ID, 0x4e454d55u);
  mmio_write32(VIRTIO_MMIO_DEVICE_FEATURES, virtio_device_features_page(device_features_sel));
  mmio_write32(VIRTIO_MMIO_QUEUE_NUM_MAX, queue_sel == 0 ? VIRTIO_BLK_QUEUE_NUM_MAX : 0);
  mmio_write32(VIRTIO_MMIO_INTERRUPT_STATUS, interrupt_status);
  mmio_write32(VIRTIO_MMIO_STATUS, device_status);
  mmio_write32(VIRTIO_MMIO_CONFIG_GENERATION, 0);

  if (queue_sel == 0) {
    mmio_write32(VIRTIO_MMIO_QUEUE_NUM, blk_queue.num);
    mmio_write32(VIRTIO_MMIO_QUEUE_READY, blk_queue.ready);
    mmio_write32(VIRTIO_MMIO_QUEUE_DESC_LOW, (uint32_t)blk_queue.desc_addr);
    mmio_write32(VIRTIO_MMIO_QUEUE_DESC_HIGH, (uint32_t)(blk_queue.desc_addr >> 32));
    mmio_write32(VIRTIO_MMIO_QUEUE_AVAIL_LOW, (uint32_t)blk_queue.avail_addr);
    mmio_write32(VIRTIO_MMIO_QUEUE_AVAIL_HIGH, (uint32_t)(blk_queue.avail_addr >> 32));
    mmio_write32(VIRTIO_MMIO_QUEUE_USED_LOW, (uint32_t)blk_queue.used_addr);
    mmio_write32(VIRTIO_MMIO_QUEUE_USED_HIGH, (uint32_t)(blk_queue.used_addr >> 32));
  } else {
    mmio_write32(VIRTIO_MMIO_QUEUE_NUM, 0);
    mmio_write32(VIRTIO_MMIO_QUEUE_READY, 0);
    mmio_write32(VIRTIO_MMIO_QUEUE_DESC_LOW, 0);
    mmio_write32(VIRTIO_MMIO_QUEUE_DESC_HIGH, 0);
    mmio_write32(VIRTIO_MMIO_QUEUE_AVAIL_LOW, 0);
    mmio_write32(VIRTIO_MMIO_QUEUE_AVAIL_HIGH, 0);
    mmio_write32(VIRTIO_MMIO_QUEUE_USED_LOW, 0);
    mmio_write32(VIRTIO_MMIO_QUEUE_USED_HIGH, 0);
  }

  disk_update_config_space();
}

static void disk_io_handler(uint32_t offset, int len, bool is_write) {
  if (!is_write) {
    virtio_sync_common_regs();
    return;
  }

  if (len != 4) {
    return;
  }

  uint32_t value = mmio_read32(offset);
  switch (offset) {
    case VIRTIO_MMIO_DEVICE_FEATURES_SEL:
      device_features_sel = value;
      break;
    case VIRTIO_MMIO_DRIVER_FEATURES_SEL:
      driver_features_sel = value;
      break;
    case VIRTIO_MMIO_DRIVER_FEATURES:
      if (driver_features_sel < 2) {
        driver_features[driver_features_sel] = value;
      }
      break;
    case VIRTIO_MMIO_QUEUE_SEL:
      queue_sel = value;
      break;
    case VIRTIO_MMIO_QUEUE_NUM:
      if (queue_sel == 0 && value <= VIRTIO_BLK_QUEUE_NUM_MAX) {
        blk_queue.num = (uint16_t)value;
      }
      break;
    case VIRTIO_MMIO_QUEUE_READY:
      if (queue_sel == 0) {
        blk_queue.ready = value ? 1 : 0;
      }
      break;
    case VIRTIO_MMIO_QUEUE_DESC_LOW:
      if (queue_sel == 0) {
        blk_queue.desc_addr = (blk_queue.desc_addr & 0xffffffff00000000ULL) | value;
      }
      break;
    case VIRTIO_MMIO_QUEUE_DESC_HIGH:
      if (queue_sel == 0) {
        blk_queue.desc_addr = (blk_queue.desc_addr & 0xffffffffULL) | ((uint64_t)value << 32);
      }
      break;
    case VIRTIO_MMIO_QUEUE_AVAIL_LOW:
      if (queue_sel == 0) {
        blk_queue.avail_addr = (blk_queue.avail_addr & 0xffffffff00000000ULL) | value;
      }
      break;
    case VIRTIO_MMIO_QUEUE_AVAIL_HIGH:
      if (queue_sel == 0) {
        blk_queue.avail_addr = (blk_queue.avail_addr & 0xffffffffULL) | ((uint64_t)value << 32);
      }
      break;
    case VIRTIO_MMIO_QUEUE_USED_LOW:
      if (queue_sel == 0) {
        blk_queue.used_addr = (blk_queue.used_addr & 0xffffffff00000000ULL) | value;
      }
      break;
    case VIRTIO_MMIO_QUEUE_USED_HIGH:
      if (queue_sel == 0) {
        blk_queue.used_addr = (blk_queue.used_addr & 0xffffffffULL) | ((uint64_t)value << 32);
      }
      break;
    case VIRTIO_MMIO_QUEUE_NOTIFY:
      if (value == 0) {
        virtio_process_queue();
      }
      break;
    case VIRTIO_MMIO_INTERRUPT_ACK:
      interrupt_status &= ~value;
      virtio_refresh_irq();
      break;
    case VIRTIO_MMIO_STATUS:
      if (value == 0) {
        virtio_reset();
      } else {
        device_status = value;
      }
      break;
    default:
      break;
  }

  virtio_sync_common_regs();
}

static void disk_try_open_image(const char *path) {
  if (path == NULL || path[0] == '\0') {
    return;
  }

  disk_fd = open(path, O_RDWR);
  if (disk_fd < 0) {
    disk_fd = open(path, O_RDONLY);
    if (disk_fd >= 0) {
      disk_readonly = true;
    } else {
      panic("failed to open disk image '%s': %s", path, strerror(errno));
    }
  }

  struct stat st = {};
  if (fstat(disk_fd, &st) != 0) {
    panic("failed to stat disk image '%s': %s", path, strerror(errno));
  }
  disk_size = (uint64_t)st.st_size;
  if (disk_size < VIRTIO_BLK_SECTOR_SIZE) {
    disk_size = VIRTIO_BLK_SECTOR_SIZE;
  }
}

void init_disk() {
  const char *img = getenv("NEMU_DISK_IMG");
  if (img == NULL || img[0] == '\0') {
    img = CONFIG_DISK_IMG_PATH;
  }

  disk_try_open_image(img);
  if (disk_fd < 0) {
    disk_size = VIRTIO_BLK_DEFAULT_SIZE;
    ram_disk = calloc(1, disk_size);
    assert(ram_disk != NULL);
  }

  disk_mmio = new_space(VIRTIO_BLK_MMIO_SIZE);
  memset(disk_mmio, 0, VIRTIO_BLK_MMIO_SIZE);
  virtio_reset();
  virtio_sync_common_regs();
  add_mmio_map("virtio-blk", CONFIG_DISK_CTL_MMIO, disk_mmio, VIRTIO_BLK_MMIO_SIZE, disk_io_handler);
}
