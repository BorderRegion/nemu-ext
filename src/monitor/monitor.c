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

#include <isa.h>
#include <cpu/engine.h>
#include <memory/paddr.h>
#include <sim/perf.h>

void init_rand();
void init_log(const char *log_file);
void init_mem();
void init_difftest(char *ref_so_file, paddr_t img_start, long img_size, int port);
void init_device();
void init_sdb();
void init_disasm();
void web_init(void);
void web_start(void);

static void welcome() {
  Log("Trace: %s", MUXDEF(CONFIG_TRACE, ANSI_FMT("ON", ANSI_FG_GREEN), ANSI_FMT("OFF", ANSI_FG_RED)));
  IFDEF(CONFIG_TRACE, Log("If trace is enabled, a log file will be generated "
        "to record the trace. This may lead to a large log file. "
        "If it is not necessary, you can disable it in menuconfig"));
  Log("Build time: %s, %s", __TIME__, __DATE__);
  printf("Welcome to %s-NEMU!\n", ANSI_FMT(str(__GUEST_ISA__), ANSI_FG_YELLOW ANSI_BG_RED));
  printf("For help, type \"help\"\n");
}

#ifndef CONFIG_TARGET_AM
#include <getopt.h>

void sdb_set_batch_mode();

static char *log_file = NULL;
static char *diff_so_file = NULL;
static char *img_file = NULL;
static int difftest_port = 1234;
static paddr_t img_load_addr = RESET_VECTOR;

typedef struct {
  bool enabled;
  const char *cmdline;
  const char *dtb_file;
  const char *initrd_file;
  uint64_t efi_boot;
  uint64_t systemtable;
  bool efi_boot_explicit;
  bool systemtable_explicit;
} loongarch_linux_boot_config_t;

static loongarch_linux_boot_config_t loongarch_linux_boot = {
  .enabled = false,
  .cmdline = NULL,
  .dtb_file = NULL,
  .initrd_file = NULL,
  .efi_boot = 0,
  .systemtable = 0,
  .efi_boot_explicit = false,
  .systemtable_explicit = false,
};

#ifdef CONFIG_ISA_loongarch64
typedef struct {
  uint32_t a;
  uint16_t b;
  uint16_t c;
  uint8_t d[8];
} efi_guid_t;

typedef struct {
  uint64_t signature;
  uint32_t revision;
  uint32_t headersize;
  uint32_t crc32;
  uint32_t reserved;
} efi_table_hdr_t;

typedef struct {
  efi_table_hdr_t hdr;
  uint64_t fw_vendor;
  uint32_t fw_revision;
  uint32_t pad0;
  uint64_t con_in_handle;
  uint64_t con_in;
  uint64_t con_out_handle;
  uint64_t con_out;
  uint64_t stderr_handle;
  uint64_t stderr;
  uint64_t runtime;
  uint64_t boottime;
  uint64_t nr_tables;
  uint64_t tables;
} efi_system_table64_t;

typedef struct {
  efi_guid_t guid;
  uint64_t table;
} efi_config_table64_t;

typedef struct {
  uint32_t type;
  uint32_t pad;
  uint64_t phys_addr;
  uint64_t virt_addr;
  uint64_t num_pages;
  uint64_t attribute;
} efi_memory_desc_t;

typedef struct {
  uint64_t map_size;
  uint64_t desc_size;
  uint32_t desc_ver;
  uint32_t pad0;
  uint64_t map_key;
  uint64_t buff_size;
} efi_boot_memmap_t;

typedef struct {
  uint64_t base;
  uint64_t size;
} linux_efi_initrd_t;

typedef struct {
  uint32_t mz_magic;
  uint32_t res0;
  uint64_t kernel_entry;
  uint64_t kernel_size;
  uint64_t load_offset;
  uint64_t res1;
  uint64_t res2;
  uint64_t res3;
  uint32_t linux_pe_magic;
  uint32_t pe_header_offset;
} loongarch_linux_image_header_t;

#define EFI_SYSTEM_TABLE_SIGNATURE 0x5453595320494249ull
#define EFI_2_10_SYSTEM_TABLE_REVISION ((2u << 16) | 10u)
#define EFI_MEMORY_DESCRIPTOR_VERSION 1u
#define EFI_PAGE_SHIFT 12u
#define EFI_PAGE_SIZE  (1ull << EFI_PAGE_SHIFT)
#define EFI_MEMORY_WB  (1ull << 3)
#define EFI_LOADER_DATA 2u
#define EFI_CONVENTIONAL_MEMORY 7u

static const efi_guid_t device_tree_guid = {
  .a = 0xb1b621d5u, .b = 0xf19cu, .c = 0x41a5u,
  .d = { 0x83u, 0x0bu, 0xd9u, 0x15u, 0x2cu, 0x69u, 0xaau, 0xe0u },
};

static const efi_guid_t linux_efi_initrd_media_guid = {
  .a = 0x5568e427u, .b = 0x68fcu, .c = 0x4f3du,
  .d = { 0xacu, 0x74u, 0xcau, 0x55u, 0x52u, 0x31u, 0xccu, 0x68u },
};

static const efi_guid_t linux_efi_boot_memmap_guid = {
  .a = 0x800f683fu, .b = 0xd08bu, .c = 0x423au,
  .d = { 0xa2u, 0x93u, 0x96u, 0x5cu, 0x3cu, 0x6fu, 0xe2u, 0xb4u },
};

static uint32_t read_u32_le(const uint8_t *buf) {
  return (uint32_t)buf[0] |
         ((uint32_t)buf[1] << 8) |
         ((uint32_t)buf[2] << 16) |
         ((uint32_t)buf[3] << 24);
}

static uint32_t read_u32_be(const uint8_t *buf) {
  return ((uint32_t)buf[0] << 24) |
         ((uint32_t)buf[1] << 16) |
         ((uint32_t)buf[2] << 8) |
         (uint32_t)buf[3];
}

static uint64_t read_u64_le(const uint8_t *buf) {
  return (uint64_t)read_u32_le(buf) |
         ((uint64_t)read_u32_le(buf + 4) << 32);
}

static uint64_t align_up_u64(uint64_t value, uint64_t align) {
  assert(align != 0);
  return (value + align - 1) / align * align;
}

static long file_size(FILE *fp) {
  fseek(fp, 0, SEEK_END);
  long size = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  return size;
}

static paddr_t guest_alloc_region(paddr_t *cursor, uint64_t size, uint64_t align, const char *what) {
  uint64_t aligned = align_up_u64(*cursor, align);
  Assert(aligned >= PMEM_LEFT, "%s allocation underflow", what);
  Assert(aligned - PMEM_LEFT <= CONFIG_MSIZE, "%s allocation is outside pmem", what);
  Assert(size <= CONFIG_MSIZE, "%s allocation is too large", what);
  Assert(aligned - PMEM_LEFT <= CONFIG_MSIZE - size, "%s allocation does not fit in guest memory", what);
  *cursor = aligned + size;
  return aligned;
}

static void guest_copy_to(paddr_t addr, const void *buf, size_t size, const char *what) {
  Assert(in_pmem(addr), "%s address " FMT_PADDR " is outside pmem", what, addr);
  Assert(addr - PMEM_LEFT <= CONFIG_MSIZE - size, "%s copy overruns guest memory", what);
  memcpy(guest_to_host(addr), buf, size);
}

static long load_file_into_guest(const char *path, paddr_t *cursor, uint64_t align, paddr_t *guest_addr, const char *what) {
  FILE *fp = fopen(path, "rb");
  Assert(fp, "Can not open %s '%s'", what, path);

  long size = file_size(fp);
  Assert(size >= 0, "Can not determine size of %s '%s'", what, path);

  *guest_addr = guest_alloc_region(cursor, (uint64_t)size, align, what);
  Assert(fread(guest_to_host(*guest_addr), size, 1, fp) == 1, "Can not load %s '%s'", what, path);
  fclose(fp);
  return size;
}

static void write_utf16_ascii(paddr_t addr, const char *ascii) {
  uint16_t buf[64] = {};
  size_t len = strlen(ascii);
  Assert(len < ARRLEN(buf), "EFI vendor string is too long");
  for (size_t i = 0; i < len; i++) {
    buf[i] = (uint8_t)ascii[i];
  }
  guest_copy_to(addr, buf, (len + 1) * sizeof(buf[0]), "EFI vendor string");
}

static long load_loongarch_linux_img(FILE *fp, long size) {
  uint8_t hdr_buf[sizeof(loongarch_linux_image_header_t)] = {};
  loongarch_linux_image_header_t hdr = {};
  const char *cmdline = loongarch_linux_boot.cmdline ? loongarch_linux_boot.cmdline : "";
  size_t cmdline_len = strlen(cmdline) + 1;
  paddr_t boot_cursor;
  paddr_t cmdline_addr;
  paddr_t dtb_addr = 0;
  paddr_t initrd_addr = 0;
  paddr_t vendor_addr = 0;
  paddr_t initrd_info_addr = 0;
  paddr_t memmap_addr = 0;
  paddr_t config_tables_addr = 0;
  paddr_t systemtable_addr = 0;
  long initrd_size = 0;
  int config_table_count = 0;

  Assert(size >= (long)sizeof(hdr_buf), "Linux image '%s' is too small", img_file);
  fseek(fp, 0, SEEK_SET);
  Assert(fread(hdr_buf, sizeof(hdr_buf), 1, fp) == 1, "Can not read Linux header from '%s'", img_file);

  hdr.mz_magic = read_u32_le(hdr_buf + 0x00);
  hdr.kernel_entry = read_u64_le(hdr_buf + 0x08);
  hdr.kernel_size = read_u64_le(hdr_buf + 0x10);
  hdr.load_offset = read_u64_le(hdr_buf + 0x18);
  hdr.linux_pe_magic = read_u32_le(hdr_buf + 0x38);
  hdr.pe_header_offset = read_u32_le(hdr_buf + 0x3c);

  Assert((hdr.mz_magic & 0xffffu) == 0x5a4du, "Image '%s' does not look like a Linux/LoongArch kernel image", img_file);

  img_load_addr = PMEM_LEFT + hdr.load_offset;
  Assert(in_pmem(img_load_addr), "Linux image load address " FMT_PADDR " is outside pmem", img_load_addr);
  Assert(size > 0, "Linux image '%s' is empty", img_file);
  Assert((uint64_t)size <= CONFIG_MSIZE, "Linux image '%s' exceeds guest memory", img_file);
  Assert(img_load_addr - PMEM_LEFT <= CONFIG_MSIZE - (uint64_t)size, "Linux image '%s' does not fit in guest memory", img_file);

  fseek(fp, 0, SEEK_SET);
  Assert(fread(guest_to_host(img_load_addr), size, 1, fp) == 1, "Can not load Linux image '%s'", img_file);

  boot_cursor = img_load_addr + align_up_u64((uint64_t)size, 16);
  cmdline_addr = guest_alloc_region(&boot_cursor, cmdline_len, 16, "Linux cmdline");
  guest_copy_to(cmdline_addr, cmdline, cmdline_len, "Linux cmdline");

    if (loongarch_linux_boot.dtb_file != NULL) {
      uint8_t dtb_hdr[4] = {};
      (void)load_file_into_guest(loongarch_linux_boot.dtb_file, &boot_cursor, 16, &dtb_addr, "Linux DTB");
      memcpy(dtb_hdr, guest_to_host(dtb_addr), sizeof(dtb_hdr));
      Assert(read_u32_be(dtb_hdr) == 0xd00dfeedu, "DTB '%s' does not have a valid FDT header", loongarch_linux_boot.dtb_file);
      config_table_count++;
  }

  if (loongarch_linux_boot.initrd_file != NULL) {
    initrd_size = load_file_into_guest(loongarch_linux_boot.initrd_file, &boot_cursor, EFI_PAGE_SIZE, &initrd_addr, "Linux initrd");
    config_table_count++;
  }

  if (!loongarch_linux_boot.systemtable_explicit) {
    size_t vendor_bytes = (strlen("NEMU") + 1) * sizeof(uint16_t);
    size_t mem_desc_count = 2;
    efi_memory_desc_t mem_desc[2] = {};
    efi_boot_memmap_t memmap = {};
    efi_system_table64_t systab = {};
    efi_config_table64_t config_tables[3] = {};
    int config_idx = 0;
    uint64_t reserved_end;
    size_t memmap_bytes = sizeof(memmap) + ARRLEN(mem_desc) * sizeof(mem_desc[0]);

    config_table_count++;

    if (!loongarch_linux_boot.efi_boot_explicit) {
      loongarch_linux_boot.efi_boot = 1;
    }

    vendor_addr = guest_alloc_region(&boot_cursor, vendor_bytes, 8, "EFI vendor string");
    write_utf16_ascii(vendor_addr, "NEMU");

    if (initrd_addr != 0) {
      linux_efi_initrd_t initrd_info = {
        .base = initrd_addr,
        .size = (uint64_t)initrd_size,
      };
      initrd_info_addr = guest_alloc_region(&boot_cursor, sizeof(initrd_info), 8, "EFI initrd table");
      guest_copy_to(initrd_info_addr, &initrd_info, sizeof(initrd_info), "EFI initrd table");
    }

    memmap_addr = guest_alloc_region(&boot_cursor, memmap_bytes, 8, "EFI boot memmap");

    if (dtb_addr != 0) {
      config_tables[config_idx++] = (efi_config_table64_t) {
        .guid = device_tree_guid,
        .table = dtb_addr,
      };
    }
    if (initrd_info_addr != 0) {
      config_tables[config_idx++] = (efi_config_table64_t) {
        .guid = linux_efi_initrd_media_guid,
        .table = initrd_info_addr,
      };
    }
    config_tables[config_idx++] = (efi_config_table64_t) {
      .guid = linux_efi_boot_memmap_guid,
      .table = memmap_addr,
    };
    Assert(config_idx == config_table_count, "internal EFI config table count mismatch");

    config_tables_addr = guest_alloc_region(&boot_cursor, config_table_count * sizeof(config_tables[0]), 8, "EFI config tables");
    guest_copy_to(config_tables_addr, config_tables, config_table_count * sizeof(config_tables[0]), "EFI config tables");

    systab.hdr.signature = EFI_SYSTEM_TABLE_SIGNATURE;
    systab.hdr.revision = EFI_2_10_SYSTEM_TABLE_REVISION;
    systab.hdr.headersize = sizeof(systab);
    systab.fw_vendor = vendor_addr;
    systab.fw_revision = 1;
    systab.nr_tables = config_table_count;
    systab.tables = config_tables_addr;

    systemtable_addr = guest_alloc_region(&boot_cursor, sizeof(systab), 8, "EFI system table");
    guest_copy_to(systemtable_addr, &systab, sizeof(systab), "EFI system table");
    loongarch_linux_boot.systemtable = systemtable_addr;

    reserved_end = align_up_u64(boot_cursor, EFI_PAGE_SIZE);
    mem_desc[0].type = EFI_LOADER_DATA;
    mem_desc[0].phys_addr = PMEM_LEFT;
    mem_desc[0].virt_addr = 0;
    mem_desc[0].num_pages = (reserved_end - PMEM_LEFT) >> EFI_PAGE_SHIFT;
    mem_desc[0].attribute = EFI_MEMORY_WB;

    mem_desc[1].type = EFI_CONVENTIONAL_MEMORY;
    mem_desc[1].phys_addr = reserved_end;
    mem_desc[1].virt_addr = 0;
    mem_desc[1].num_pages = ((PMEM_LEFT + CONFIG_MSIZE) - reserved_end) >> EFI_PAGE_SHIFT;
    mem_desc[1].attribute = EFI_MEMORY_WB;
    if (mem_desc[1].num_pages == 0) {
      mem_desc_count = 1;
    }

    memmap.map_size = mem_desc_count * sizeof(mem_desc[0]);
    memmap.desc_size = sizeof(mem_desc[0]);
    memmap.desc_ver = EFI_MEMORY_DESCRIPTOR_VERSION;
    memmap.map_key = memmap.map_size;
    memmap.buff_size = memmap.map_size;
    guest_copy_to(memmap_addr, &memmap, sizeof(memmap), "EFI boot memmap header");
    guest_copy_to(memmap_addr + sizeof(memmap), mem_desc, memmap.map_size, "EFI boot memmap descriptors");
  }

  Assert(in_pmem(hdr.kernel_entry), "Linux kernel entry " FMT_PADDR " is outside pmem", (paddr_t)hdr.kernel_entry);
  Assert(hdr.kernel_entry >= img_load_addr && hdr.kernel_entry < img_load_addr + (uint64_t)size,
      "Linux kernel entry " FMT_PADDR " is outside the loaded image span", (paddr_t)hdr.kernel_entry);

  cpu.pc = hdr.kernel_entry;
  cpu.gpr[4] = loongarch_linux_boot.efi_boot;
  cpu.gpr[5] = cmdline_addr;
  cpu.gpr[6] = loongarch_linux_boot.systemtable;
  cpu.gpr[0] = 0;

  Log("Linux/LoongArch image loaded: file=%s load=" FMT_PADDR " entry=" FMT_WORD " size=%ld cmdline=" FMT_PADDR " efi_boot=%" PRIu64 " systemtable=" FMT_PADDR " dtb=" FMT_PADDR " initrd=" FMT_PADDR " pe_magic=0x%08x",
      img_file, img_load_addr, cpu.pc, size, cmdline_addr, loongarch_linux_boot.efi_boot,
      (paddr_t)loongarch_linux_boot.systemtable, dtb_addr, initrd_addr, hdr.linux_pe_magic);
  return (long)(boot_cursor - img_load_addr);
}
#endif

static long load_img() {
  if (img_file == NULL) {
    Log("No image is given. Use the default build-in image.");
    img_load_addr = RESET_VECTOR;
    return 4096; // built-in image size
  }

  FILE *fp = fopen(img_file, "rb");
  Assert(fp, "Can not open '%s'", img_file);

  fseek(fp, 0, SEEK_END);
  long size = ftell(fp);

  Log("The image is %s, size = %ld", img_file, size);

#ifdef CONFIG_ISA_loongarch64
  if (loongarch_linux_boot.enabled) {
    long boot_span = load_loongarch_linux_img(fp, size);
    fclose(fp);
    return boot_span;
  }
#else
  Assert(!loongarch_linux_boot.enabled, "--linux is only supported on loongarch64 builds");
#endif

  fseek(fp, 0, SEEK_SET);
  int ret = fread(guest_to_host(RESET_VECTOR), size, 1, fp);
  assert(ret == 1);
  img_load_addr = RESET_VECTOR;

  fclose(fp);
  return size;
}

static int parse_args(int argc, char *argv[]) {
  enum {
    OPT_LINUX = 256,
    OPT_APPEND,
    OPT_DTB,
    OPT_INITRD,
    OPT_EFI_BOOT,
    OPT_SYSTEMTABLE,
  };
  const struct option table[] = {
    {"batch"    , no_argument      , NULL, 'b'},
    {"log"      , required_argument, NULL, 'l'},
    {"diff"     , required_argument, NULL, 'd'},
    {"port"     , required_argument, NULL, 'p'},
    {"linux"    , no_argument      , NULL, OPT_LINUX},
    {"append"   , required_argument, NULL, OPT_APPEND},
    {"dtb"      , required_argument, NULL, OPT_DTB},
    {"initrd"   , required_argument, NULL, OPT_INITRD},
    {"efi-boot" , required_argument, NULL, OPT_EFI_BOOT},
    {"systemtable", required_argument, NULL, OPT_SYSTEMTABLE},
    {"help"     , no_argument      , NULL, 'h'},
    {0          , 0                , NULL,  0 },
  };
  int o;
  while ( (o = getopt_long(argc, argv, "-bhl:d:p:", table, NULL)) != -1) {
    switch (o) {
      case 'b': sdb_set_batch_mode(); break;
      case 'p': sscanf(optarg, "%d", &difftest_port); break;
      case 'l': log_file = optarg; break;
      case 'd': diff_so_file = optarg; break;
      case OPT_LINUX: loongarch_linux_boot.enabled = true; break;
      case OPT_APPEND: loongarch_linux_boot.cmdline = optarg; break;
      case OPT_DTB: loongarch_linux_boot.dtb_file = optarg; break;
      case OPT_INITRD: loongarch_linux_boot.initrd_file = optarg; break;
      case OPT_EFI_BOOT:
        loongarch_linux_boot.efi_boot = strtoull(optarg, NULL, 0);
        loongarch_linux_boot.efi_boot_explicit = true;
        break;
      case OPT_SYSTEMTABLE:
        loongarch_linux_boot.systemtable = strtoull(optarg, NULL, 0);
        loongarch_linux_boot.systemtable_explicit = true;
        break;
      case 1:
        Assert(img_file == NULL, "Multiple image files are not supported");
        img_file = optarg;
        break;
      default:
        printf("Usage: %s [OPTION...] IMAGE [args]\n\n", argv[0]);
        printf("\t-b,--batch              run with batch mode\n");
        printf("\t-l,--log=FILE           output log to FILE\n");
        printf("\t-d,--diff=REF_SO        run DiffTest with reference REF_SO\n");
        printf("\t-p,--port=PORT          run DiffTest with port PORT\n");
        printf("\t   --linux              treat IMAGE as a Linux/LoongArch raw boot image\n");
        printf("\t   --append=CMDLINE     set Linux kernel command line\n");
        printf("\t   --dtb=FILE           load a DTB and publish it via EFI config tables\n");
        printf("\t   --initrd=FILE        load an initrd and publish it via EFI config tables\n");
        printf("\t   --efi-boot=0|1       set Linux a0 (default: 1 with generated EFI tables)\n");
        printf("\t   --systemtable=ADDR   set Linux a2 EFI system table pointer explicitly\n");
        printf("\n");
        exit(0);
    }
  }
  return 0;
}

void init_monitor(int argc, char *argv[]) {
  /* Perform some global initialization. */

  /* Parse arguments. */
  parse_args(argc, argv);

  /* Set random seed. */
  init_rand();

  /* Open the log file. */
  init_log(log_file);

  /* Initialize memory. */
  init_mem();

  /* Initialize devices. */
  IFDEF(CONFIG_DEVICE, init_device());

  /* Perform ISA dependent initialization. */
  perf_init();
  init_isa();

  /* Load the image to memory. This will overwrite the built-in image. */
  long img_size = load_img();

  /* Initialize the execution engine after guest code is in memory. */
  engine_init();

  /* Initialize differential testing. */
  init_difftest(diff_so_file, img_load_addr, img_size, difftest_port);

  /* Initialize the simple debugger. */
  init_sdb();

  IFDEF(CONFIG_TRACE, init_disasm());

  IFDEF(CONFIG_TARGET_NATIVE_ELF, web_init());
  IFDEF(CONFIG_TARGET_NATIVE_ELF, web_start());

  /* Display welcome message. */
  welcome();
}
#else // CONFIG_TARGET_AM
static long load_img() {
  extern char bin_start, bin_end;
  size_t size = &bin_end - &bin_start;
  Log("img size = %ld", size);
  memcpy(guest_to_host(RESET_VECTOR), &bin_start, size);
  return size;
}

void am_init_monitor() {
  init_rand();
  init_mem();
  perf_init();
  init_isa();
  load_img();
  engine_init();
  IFDEF(CONFIG_DEVICE, init_device());
  welcome();
}
#endif
