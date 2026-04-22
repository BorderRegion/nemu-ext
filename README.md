# myCPU Emulator Extensions for NEMU

This repository is a teaching and research-oriented emulator tree derived from
NEMU, with project-specific work centered on RISC-V32, LoongArch32R, and
LoongArch64 experimentation.

For a Chinese overview, see [README_CN.md](README_CN.md).

## Highlights

- RISC-V32 interpreter path with monitor support, privileged-state handling,
  and demo programs
- LoongArch32R and LoongArch64 ISA bring-up work
- Hybrid DBT engine prototype for LoongArch64
- System-mode device experiments including serial, timer, keyboard, VGA,
  PLIC, and virtio-mmio related paths
- Smoke tests and demo scripts under `demos/`

## Repository Scope

This tree keeps the upstream NEMU baseline where needed and adds project-level
work primarily under:

- `src/isa/riscv32`
- `src/isa/loongarch32r`
- `src/isa/loongarch64`
- `src/engine/hybrid_dbt`
- `src/device`
- `demos`
- `docs`

The x86, mips32, and other baseline framework directories remain in the tree
mainly for compatibility with the underlying NEMU codebase.

## Quick Start

Prerequisites:

- GNU make
- GCC or Clang
- SDL2
- readline
- `riscv64-unknown-elf-gcc` and `riscv64-unknown-elf-objcopy` for RISC-V demo
  payload builds

### RISC-V32 Interpreter Path

```bash
make riscv32-am_defconfig
make -j
./demos/build.sh
./demos/run_demo.sh
```

### LoongArch64 Hybrid DBT Smoke Path

```bash
make loongarch64-hybrid_defconfig
make -j
./demos/run_loongarch64_acceptance.sh
```

## Documentation

- [docs/README.md](docs/README.md)
- [docs/project-overview.md](docs/project-overview.md)
- [docs/loongarch-hybrid-dbt-design.md](docs/loongarch-hybrid-dbt-design.md)
- [docs/loongarch64-hybrid-status.md](docs/loongarch64-hybrid-status.md)

## Publishing Notes

- Build outputs, local config files, and generated demo binaries are excluded
  from version control.
- Public-facing documentation in this tree has been stripped of personal
  identifiers, local absolute paths, and assistant-specific workflow notes.
- This repository should be presented as an unofficial derivative of upstream
  NEMU rather than as an official upstream release.

## License

This repository is published with Mulan PSL v2 at the repository level. See
[LICENSE](LICENSE) and [NOTICE](NOTICE).

The upstream NEMU-derived portions retain their original notices, and bundled
third-party components may keep their own original license notices.
