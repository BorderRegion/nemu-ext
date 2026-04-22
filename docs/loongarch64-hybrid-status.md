# LoongArch64 Hybrid DBT Status

## Current Usability

The `loongarch64 + hybrid_dbt` path is usable for the currently implemented
bring-up subset and validation flow.

Use this command as the primary acceptance check:

```sh
bash nemu/nemu/demos/run_loongarch64_acceptance.sh
```

That acceptance path verifies:

- the `loongarch64-hybrid_dbt` binary builds successfully
- the built-in LoongArch64 smoke workload reaches `HIT GOOD TRAP`
- the compiled trace backend is active
- trace-local host slot mapping is active
- Linux-oriented virtio-mmio block transport works through guest memory and PLIC
- LoongArch64 direct-mapped virtual memory windows work in mapped mode
- a Linux/LoongArch raw image can be loaded at its header-defined physical address and entered with documented `a0/a1/a2` boot arguments
- the loader can synthesize a minimal EFI-style handoff with config-table entries for DTB, initrd, and boot memmap metadata
- the Linux-oriented guest demo validates 64-bit EFI pointer flow plus `ld.d/st.d/ld.wu/add.d/sub.d` execution on that handoff path
- the hybrid DUT matches the interpreter reference in self-difftest mode

## What Is Implemented

- LoongArch64 decoded basic-block cache with typed exits
- hot trace formation and reuse
- lowered IR for the implemented instruction subset
- compiled host-op trace execution
- trace-local guest-register slot mapping
- conservative live-out flush tracking
- a Linux-style virtio-mmio block device at `0xa0001000`
- PLIC routing for UART, keyboard, and virtio block IRQs
- CRMD/ECFG/ESTAT/EENTRY-oriented interrupt and trap bookkeeping
- LoongArch64 DMW-based direct virtual-to-physical mappings
- LoongArch64 CSR access plus interrupt/syscall entry and `ertn` return on the validated subset
- a monitor-side Linux/LoongArch boot shim with `--linux` and `--append`
- Linux loader support for `--dtb` and `--initrd`
- synthesized EFI system-table/config-table metadata for the current Linux-oriented handoff path
- early-boot 64-bit integer and memory ops needed by the current Linux-oriented guest validation path (`add.d`, `sub.d`, `ld.d`, `st.d`, `ld.wu`)
- interpreter-backed differential testing workflow

## What "Usable" Means Here

At this point, "usable" means:

- the simulator is stable on the built-in LoongArch64 smoke workload
- the hybrid DBT path executes compiled traces rather than only decoded blocks
- the current platform can complete a block I/O request via virtio-mmio and PLIC
- the current MMU model can translate kernel-style high virtual aliases through DMW windows
- the current privileged path can program CSRs, take an interrupt/syscall, and return with `ertn`
- the current monitor can hand off a raw Linux/LoongArch image using the documented kernel header and entry register contract
- the current boot shim can publish DTB/initrd/boot-memmap metadata in guest RAM and pass a generated EFI system table pointer in `a2`
- the current early-boot subset can consume and verify 64-bit EFI pointers and metadata from inside the guest
- the current implemented instruction subset is checked against a reference model
- regressions in this path can be caught with a single acceptance command

## What Is Not Guaranteed Yet

This is still not a full LoongArch64 simulator or a production-grade DBT/JIT.
The following remain incomplete:

- broad LoongArch64 ISA coverage
- operating-system scale guest validation
- MMU/CSR/device-tree/platform work needed for actual Linux boot
- a real EFI/ACPI/FDT platform handoff for Linux
- enough firmware/platform fidelity for a stock Linux kernel to fully consume the generated EFI metadata
- long-running real application workloads
- emitted host machine code
- full cache/TLB/memory-model fidelity
- a general correctness guarantee outside the validated subset

## Recommended Next Steps

- expand LoongArch64 ISA coverage under self-difftest
- improve entry-aware liveness and live-out flush reduction
- add a real host machine-code emitter for hot traces
- add larger guest programs and kernel-oriented validation
