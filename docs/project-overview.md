# Project Overview

## Positioning

This repository extends a NEMU-based emulator tree for teaching, bring-up, and
architecture experiments. The public snapshot keeps the code and documents that
are useful for understanding and reproducing the project, while excluding local
environment details and generated artifacts.

It should be described as an unofficial derivative repository built on top of
upstream NEMU, not as an official upstream release.

## Main Work Areas

### ISA work

- `src/isa/riscv32`: RISC-V32 execution path, register handling, exceptions,
  and related monitor integration
- `src/isa/loongarch32r`: LoongArch32R bring-up path
- `src/isa/loongarch64`: LoongArch64 instruction, CSR, MMU, and boot-oriented
  experiments

### Execution engines

- `src/engine/interpreter`: baseline execution engine
- `src/engine/hybrid_dbt`: LoongArch64-oriented hybrid DBT prototype

### Devices and system mode

- `src/device`: serial, timer, keyboard, VGA, interrupt, storage, and related
  system-mode support
- `src/memory`: physical and virtual memory access paths
- `src/monitor`: command-line monitor and debugger helpers

### Validation assets

- `demos/*.S`: source for small demo payloads
- `demos/*.sh`: build, smoke, and acceptance scripts

## Recommended Validation Flow

### RISC-V32

```bash
make riscv32-am_defconfig
make -j
./demos/build.sh
./demos/run_demo.sh
```

### LoongArch64 Hybrid DBT

```bash
make loongarch64-hybrid_defconfig
make -j
./demos/run_loongarch64_acceptance.sh
```

## Repository Boundaries

The public repository is intentionally limited to:

- source code
- build configuration files
- demo sources and scripts
- design and status documentation

The following are intentionally excluded from version control:

- build directories
- generated object and dependency files
- local `.config` files
- generated demo binaries

## Current Limits

- The LoongArch64 path is a bring-up and experimentation path, not a complete
  production-grade simulator.
- Some upstream baseline code remains in the tree for compatibility and is not
  the main focus of this project.
- Validation is strongest on the included smoke tests and acceptance scripts;
  broader workload coverage still needs expansion.
