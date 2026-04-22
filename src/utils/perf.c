/***************************************************************************************
* Lightweight performance model for the interpreter.
*
* This does not change architectural behavior. It models a small dynamic branch
* predictor and a simple L1I/L1D/L2 cache hierarchy so we can track where time
* would go in a more realistic CPU.
***************************************************************************************/

#include <sim/perf.h>
#include <inttypes.h>
#include <utils.h>
#include <string.h>

#define BHT_SIZE 1024u
#define BTB_SIZE 256u

#define CACHE_LINE_SIZE 64u
#define L1_SETS 64u
#define L1_WAYS 8u
#define L2_SETS 512u
#define L2_WAYS 8u

#define L2_HIT_STALL 8u
#define DRAM_STALL 50u
#define BRANCH_MISPRED_STALL 3u
#define INTERRUPT_STALL 8u

typedef struct {
  bool valid;
  uint64_t tag;
  uint64_t stamp;
} cache_line_t;

typedef struct {
  const char *name;
  cache_line_t *lines;
  uint32_t sets;
  uint32_t ways;
  uint64_t hits;
  uint64_t misses;
} cache_t;

typedef struct {
  bool valid;
  vaddr_t pc;
  vaddr_t target;
} btb_entry_t;

static cache_line_t l1i_lines[L1_SETS * L1_WAYS];
static cache_line_t l1d_lines[L1_SETS * L1_WAYS];
static cache_line_t l2_lines[L2_SETS * L2_WAYS];

static cache_t l1i = { .name = "L1I", .lines = l1i_lines, .sets = L1_SETS, .ways = L1_WAYS };
static cache_t l1d = { .name = "L1D", .lines = l1d_lines, .sets = L1_SETS, .ways = L1_WAYS };
static cache_t l2 = { .name = "L2", .lines = l2_lines, .sets = L2_SETS, .ways = L2_WAYS };

static uint8_t bht[BHT_SIZE];
static btb_entry_t btb[BTB_SIZE];

static uint64_t global_stamp = 1;
static uint64_t est_cycles = 0;
static uint64_t device_polls = 0;
static uint64_t branch_count = 0;
static uint64_t branch_taken = 0;
static uint64_t branch_pred_hits = 0;
static uint64_t branch_pred_misses = 0;
static uint64_t interrupts_taken = 0;

static inline uint64_t line_addr(uint64_t addr) {
  return addr & ~((uint64_t)CACHE_LINE_SIZE - 1);
}

static inline uint32_t cache_set(const cache_t *cache, uint64_t addr) {
  return (uint32_t)((addr / CACHE_LINE_SIZE) % cache->sets);
}

static inline uint64_t cache_tag(const cache_t *cache, uint64_t addr) {
  return (addr / CACHE_LINE_SIZE) / cache->sets;
}

static cache_line_t *cache_find_line(cache_t *cache, uint64_t addr) {
  uint32_t set = cache_set(cache, addr);
  uint64_t tag = cache_tag(cache, addr);
  cache_line_t *base = cache->lines + set * cache->ways;

  for (uint32_t i = 0; i < cache->ways; i++) {
    if (base[i].valid && base[i].tag == tag) {
      return &base[i];
    }
  }
  return NULL;
}

static void cache_fill(cache_t *cache, uint64_t addr) {
  uint32_t set = cache_set(cache, addr);
  uint64_t tag = cache_tag(cache, addr);
  cache_line_t *base = cache->lines + set * cache->ways;
  cache_line_t *victim = &base[0];

  for (uint32_t i = 0; i < cache->ways; i++) {
    if (!base[i].valid) {
      victim = &base[i];
      break;
    }
    if (base[i].stamp < victim->stamp) {
      victim = &base[i];
    }
  }

  victim->valid = true;
  victim->tag = tag;
  victim->stamp = global_stamp++;
}

static bool cache_access(cache_t *cache, uint64_t addr) {
  cache_line_t *line = cache_find_line(cache, addr);
  if (line != NULL) {
    cache->hits++;
    line->stamp = global_stamp++;
    return true;
  }

  cache->misses++;
  return false;
}

static void perf_access_line(cache_t *l1, uint64_t addr) {
  if (cache_access(l1, addr)) {
    return;
  }

  if (cache_access(&l2, addr)) {
    est_cycles += L2_HIT_STALL;
  } else {
    est_cycles += DRAM_STALL;
    cache_fill(&l2, addr);
  }

  cache_fill(l1, addr);
}

static void perf_access_mem(cache_t *l1, uint64_t addr, int len) {
  if (len <= 0) {
    return;
  }

  uint64_t start = line_addr(addr);
  uint64_t end = line_addr(addr + (uint64_t)len - 1);
  for (uint64_t cur = start; cur <= end; cur += CACHE_LINE_SIZE) {
    perf_access_line(l1, cur);
  }
}

void perf_init(void) {
  memset(l1i_lines, 0, sizeof(l1i_lines));
  memset(l1d_lines, 0, sizeof(l1d_lines));
  memset(l2_lines, 0, sizeof(l2_lines));
  memset(bht, 0, sizeof(bht));
  memset(btb, 0, sizeof(btb));

  global_stamp = 1;
  est_cycles = 0;
  device_polls = 0;
  branch_count = 0;
  branch_taken = 0;
  branch_pred_hits = 0;
  branch_pred_misses = 0;
  interrupts_taken = 0;
  l1i.hits = l1i.misses = 0;
  l1d.hits = l1d.misses = 0;
  l2.hits = l2.misses = 0;
}

void perf_note_mem(uint64_t addr, int len, perf_mem_type_t type) {
  switch (type) {
    case PERF_MEM_IFETCH: perf_access_mem(&l1i, addr, len); break;
    case PERF_MEM_READ:
    case PERF_MEM_WRITE: perf_access_mem(&l1d, addr, len); break;
    default: break;
  }
}

void perf_note_branch(vaddr_t pc, bool taken, vaddr_t target, vaddr_t fallthrough) {
  branch_count++;
  if (taken) {
    branch_taken++;
  }

  uint32_t bht_idx = (pc >> 2) & (BHT_SIZE - 1);
  uint32_t btb_idx = (pc >> 2) & (BTB_SIZE - 1);
  bool predict_taken = bht[bht_idx] >= 2;
  bool btb_hit = btb[btb_idx].valid && btb[btb_idx].pc == pc;
  vaddr_t predicted_target = (predict_taken && btb_hit) ? btb[btb_idx].target : fallthrough;
  bool hit = (predict_taken == taken) && (!taken || predicted_target == target);

  if (hit) {
    branch_pred_hits++;
  } else {
    branch_pred_misses++;
    est_cycles += BRANCH_MISPRED_STALL;
  }

  if (taken) {
    if (bht[bht_idx] < 3) {
      bht[bht_idx]++;
    }
    btb[btb_idx].valid = true;
    btb[btb_idx].pc = pc;
    btb[btb_idx].target = target;
  } else if (bht[bht_idx] > 0) {
    bht[bht_idx]--;
  }
}

void perf_note_interrupt(word_t cause) {
  (void)cause;
  interrupts_taken++;
  est_cycles += INTERRUPT_STALL;
}

void perf_note_device_poll(void) {
  device_polls++;
}

void perf_note_commit(void) {
  est_cycles++;
}

uint64_t perf_get_estimated_cycles(void) {
  return est_cycles;
}

static void perf_log_cache(const cache_t *cache) {
  uint64_t access = cache->hits + cache->misses;
  if (access == 0) {
    Log("%s: no accesses", cache->name);
    return;
  }

  Log("%s: hits=%" PRIu64 ", misses=%" PRIu64 ", hit-rate=%" PRIu64 "%%",
      cache->name, cache->hits, cache->misses, cache->hits * 100 / access);
}

void perf_print_stats(void) {
  Log("estimated cycles = %" PRIu64, est_cycles);
  Log("device polls = %" PRIu64, device_polls);

  if (branch_count > 0) {
    Log("branch predictor: branches=%" PRIu64 ", taken=%" PRIu64
        ", hits=%" PRIu64 ", misses=%" PRIu64 ", accuracy=%" PRIu64 "%%",
        branch_count, branch_taken, branch_pred_hits, branch_pred_misses,
        branch_pred_hits * 100 / branch_count);
  } else {
    Log("branch predictor: no control-flow samples");
  }

  Log("interrupts taken = %" PRIu64, interrupts_taken);
  perf_log_cache(&l1i);
  perf_log_cache(&l1d);
  perf_log_cache(&l2);
}
