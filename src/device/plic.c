/***************************************************************************************
* Minimal PLIC model for one machine-mode context.
***************************************************************************************/

#include <device/map.h>
#include <device/plic.h>
#include <device/intr.h>
#include <string.h>

#define PLIC_MMIO_BASE 0x0c000000u
#define PLIC_MMIO_SIZE 0x210000u

#define PLIC_PRIORITY_BASE  0x000000
#define PLIC_PENDING_BASE   0x001000
#define PLIC_ENABLE_BASE    0x002000
#define PLIC_THRESHOLD_BASE 0x200000
#define PLIC_CLAIM_BASE     0x200004

#define PLIC_MAX_IRQ 31

static uint32_t *plic_base = NULL;
static uint32_t priority[PLIC_MAX_IRQ + 1];
static uint32_t pending_bits = 0;
static uint32_t enable_bits = 0;
static uint32_t threshold = 0;
static uint32_t inflight_bits = 0;
static bool level_high[PLIC_MAX_IRQ + 1];

static inline bool valid_irq(uint32_t irq) {
  return irq >= 1 && irq <= PLIC_MAX_IRQ;
}

static inline uint32_t irq_bit(uint32_t irq) {
  return 1u << irq;
}

static void plic_sync_state_words(void) {
  plic_base[PLIC_PENDING_BASE >> 2] = pending_bits;
  plic_base[PLIC_ENABLE_BASE >> 2] = enable_bits;
  plic_base[PLIC_THRESHOLD_BASE >> 2] = threshold;
}

static bool irq_claimable(uint32_t irq) {
  uint32_t bit = irq_bit(irq);
  return (pending_bits & enable_bits & bit) != 0 &&
         (inflight_bits & bit) == 0 &&
         priority[irq] > threshold;
}

static uint32_t plic_best_irq(void) {
  uint32_t best_irq = 0;
  uint32_t best_prio = 0;

  for (uint32_t irq = 1; irq <= PLIC_MAX_IRQ; irq++) {
    if (!irq_claimable(irq)) {
      continue;
    }
    if (priority[irq] > best_prio) {
      best_prio = priority[irq];
      best_irq = irq;
    }
  }

  return best_irq;
}

static void plic_refresh_ext(void) {
  plic_sync_state_words();
  if (plic_best_irq() != 0) {
    dev_raise_ext_intr();
  } else {
    dev_lower_ext_intr();
  }
}

static uint32_t plic_claim_irq(void) {
  uint32_t irq = plic_best_irq();
  if (irq == 0) {
    return 0;
  }

  uint32_t bit = irq_bit(irq);
  pending_bits &= ~bit;
  inflight_bits |= bit;
  plic_refresh_ext();
  return irq;
}

static void plic_complete_irq(uint32_t irq) {
  if (!valid_irq(irq)) {
    return;
  }

  uint32_t bit = irq_bit(irq);
  inflight_bits &= ~bit;
  if (level_high[irq]) {
    pending_bits |= bit;
  }
  plic_refresh_ext();
}

static void plic_io_handler(uint32_t offset, int len, bool is_write) {
  assert(len == 4);

  if (offset >= PLIC_PRIORITY_BASE + 4 && offset < PLIC_PRIORITY_BASE + 4 * (PLIC_MAX_IRQ + 1)) {
    uint32_t irq = (offset - PLIC_PRIORITY_BASE) / 4;
      if (is_write && valid_irq(irq)) {
        priority[irq] = plic_base[offset / 4];
        plic_refresh_ext();
      } else {
      plic_base[offset / 4] = valid_irq(irq) ? priority[irq] : 0;
    }
    return;
  }

  switch (offset) {
    case PLIC_PENDING_BASE:
      plic_base[offset / 4] = pending_bits;
      break;
    case PLIC_ENABLE_BASE:
      if (is_write) {
        enable_bits = plic_base[offset / 4];
        plic_refresh_ext();
      } else {
        plic_base[offset / 4] = enable_bits;
      }
      break;
    case PLIC_THRESHOLD_BASE:
      if (is_write) {
        threshold = plic_base[offset / 4];
        plic_refresh_ext();
      } else {
        plic_base[offset / 4] = threshold;
      }
      break;
    case PLIC_CLAIM_BASE:
      if (is_write) {
        plic_complete_irq(plic_base[offset / 4]);
      } else {
        plic_base[offset / 4] = plic_claim_irq();
      }
      break;
    default:
      panic("Unsupported PLIC offset %u", offset);
  }
}

void init_plic(void) {
  plic_base = (uint32_t *)new_space(PLIC_MMIO_SIZE);
  memset(plic_base, 0, PLIC_MMIO_SIZE);
  memset(priority, 0, sizeof(priority));
  memset(level_high, 0, sizeof(level_high));
  pending_bits = 0;
  enable_bits = 0;
  threshold = 0;
  inflight_bits = 0;
  plic_sync_state_words();
  add_mmio_map("plic", PLIC_MMIO_BASE, plic_base, PLIC_MMIO_SIZE, plic_io_handler);
}

void plic_raise_irq(uint32_t irq) {
  if (!valid_irq(irq)) {
    return;
  }
  level_high[irq] = true;
  pending_bits |= irq_bit(irq);
  plic_refresh_ext();
}

void plic_lower_irq(uint32_t irq) {
  if (!valid_irq(irq)) {
    return;
  }
  level_high[irq] = false;
  if ((inflight_bits & irq_bit(irq)) == 0) {
    pending_bits &= ~irq_bit(irq);
  }
  plic_refresh_ext();
}
