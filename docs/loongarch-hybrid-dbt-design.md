# LoongArch Hybrid DBT Design for NEMU

## Goal

Design a high-performance LoongArch simulation and binary translation system on top of this NEMU tree that is:

- materially faster than the current instruction-at-a-time interpreter
- more architecture-aware than a naive dynamic translator
- still suitable for system-mode research, OS bring-up, and realistic workload simulation

This design is not a generic emulator writeup. It is anchored to the current project layout:

- ISA frontend today: `src/isa/loongarch64/*`
- execution engine today: `src/engine/interpreter/*`
- hot loop today: `src/cpu/cpu-exec.c`
- device/system mode today: `src/device/*`, `src/memory/*`, `src/monitor/*`

The proposed system introduces a second execution engine for LoongArch:

- keep the current interpreter as the correctness baseline and slow-path fallback
- add a new hybrid DBT engine as a parallel engine implementation
- reuse the existing device, memory, monitor, and ISA-state definitions wherever practical

## Positioning

The design deliberately differentiates itself from a traditional QEMU-style “translate enough to run anywhere” model.

Primary emphasis:

- higher translation quality
- lower runtime dispatch overhead
- better translated-block reuse
- system-level co-design assumptions for LoongArch workloads

Secondary emphasis:

- maximum portability across many hosts
- strict 1:1 instruction lowering
- conservative full-state synchronization at every boundary

In other words, the target is a dynamic binary optimizer for LoongArch system simulation, not a pure correctness-first interpreter with a thin TCG layer.

## High-Level Execution Model

### 1. Hybrid translation pipeline

The engine combines:

- AOT translation for stable kernel, runtime, and system library regions
- block-based JIT translation for hot dynamic code
- interpreter fallback for cold code, privileged corner cases, self-modifying code windows, and debug-heavy paths

Execution priority:

1. persistent AOT block cache
2. in-memory JIT translation cache
3. fast decode-only cold translator
4. existing interpreter fallback

### 2. Translation granularity

Do not translate instruction-by-instruction.

Use:

- basic blocks as the minimum unit
- trace stitching for hot linear paths
- side exits for rare control-flow edges

A translated unit ends on:

- taken/not-taken control transfer
- indirect branch or return
- exception/interrupt boundary
- MMIO access requiring synchronization
- barrier or ordering-sensitive instruction
- page-crossing hazard or SMC watch region

### 3. Architectural state model

LoongArch guest state remains in the existing CPU object:

- `gpr[32]`
- `pc`
- CSR state
- FP/vector state

But translated code should not constantly spill/fill this full state.

Use:

- host-register mapped hot guest registers
- dirty masks for guest-state writeback
- lazy CSR/status materialization
- deferred flag/condition computation

## Engine Layout in This Repo

Add a new engine family:

```text
src/engine/hybrid_dbt/
  init.c
  dispatcher.c
  runtime.h
  runtime.c
  tb_cache.h
  tb_cache.c
  aot_cache.h
  aot_cache.c
  chain.h
  chain.c
  smc.h
  smc.c
  perf_model.h
  perf_model.c
  host/
    x86_64_emitter.c
    aarch64_emitter.c
  loongarch/
    frontend.h
    frontend.c
    ir.h
    ir.c
    lower.c
    opt.c
    regalloc.c
    memmodel.c
```

Corresponding repo changes:

- extend `Kconfig` engine choice with `ENGINE_HYBRID_DBT`
- keep `ENGINE="interpreter"` as default until feature maturity
- route `src/engine/filelist.mk` to `src/engine/hybrid_dbt`
- leave `src/cpu/cpu-exec.c` as the common control shell, but move instruction execution behind an engine-owned stepping interface

## Frontend: LoongArch Translation Strategy

### 1. Decode path

Current `src/isa/loongarch64/inst.c` directly executes decoded instructions.

For hybrid DBT, split this into:

- decode to normalized LoongArch micro-IR
- optimize the IR at block scope
- lower IR to host code

The current pattern macros remain useful for:

- opcode classification
- operand extraction
- correctness fallback

But direct execution bodies should no longer be the main hot path for the DBT engine.

### 2. IR style

Use a low-overhead SSA-like block IR with explicit side effects:

- `LOAD_GPR`, `STORE_GPR`
- `LOAD_MEM`, `STORE_MEM`
- `ALU_*`, `SHIFT_*`, `MUL/DIV`
- `CMP_*`, `BRANCH_*`
- `CSR_READ`, `CSR_WRITE`
- `BARRIER`
- `RAISE_EXC`
- `MMIO_CALL`
- `EXIT_TB`, `CHAIN_TB`

Keep the IR close to LoongArch semantics, not overly generic.

Reason:

- LoongArch-specific optimization is one of the differentiators
- generic IRs often push complexity into lowering and lose ISA intent too early

### 3. Block formation

For LoongArch blocks:

- aggressively fuse straight-line ALU/load/store sequences
- keep conditional branches as prediction-aware exits
- treat `jirl`, `b*`, `bl`, `eret/ertn`, CSR paths, and barriers as structural boundaries

Trace formation:

- start from a stable block entry
- record hottest successor edge
- stitch only when side-exit probability is low
- deopt to the block dispatcher when prediction quality drops

## AOT + Selective JIT Model

### AOT region selection

AOT is used for code regions that are usually stable across boots/runs:

- boot ROM / firmware images
- kernel text
- common system libraries
- static runtime support code
- trusted platform support code

Inputs for AOT identity:

- guest physical page hash
- build ID / image metadata
- ISA mode and enabled architectural extensions
- host backend type

Persistent cache key:

`(guest_code_hash, loongarch_feature_mask, host_backend, translation_version)`

### JIT selection

JIT is reserved for:

- user application hot paths
- workload-dependent library code
- dynamic loader trampolines
- code reached after profiling reveals heat

JIT tiers:

- Tier 0: decode-only, minimally optimized block translation
- Tier 1: register-mapped block translation with direct chaining
- Tier 2: hot-trace optimization with stronger block-local and trace-local transforms

Promotion policy:

- entry count threshold
- low invalidation rate
- stable page permissions
- low exception density

## Translation Cache and Reuse

### In-memory cache

Use a TB cache indexed by:

- guest PC
- ASID / address-space generation
- privilege mode
- page permissions
- code-page generation

Each TB stores:

- guest entry PC
- guest end PC / exit metadata
- host code pointer
- mapped guest register set
- dirty guest state mask
- branch targets / exit edges
- page dependency set
- profiling counters

### Persistent cache

Store AOT and promoted JIT artifacts under a repo-compatible cache directory:

```text
build/cache/loongarch64-dbt/
  manifest.json
  code/
  metadata/
```

Invalidate on:

- source translation version change
- ISA model change
- different host backend
- guest code hash mismatch
- page marked self-modifying or writable-executable

### Chaining

Support direct TB chaining:

- block end patches target host pointer directly when successor is stable
- indirect chains use a small per-site jump cache
- chain break on page invalidation, debug mode, watchpoint insertion, or interrupt window entry

## Register Mapping Strategy

This is one of the main performance levers.

### Principles

- map the hottest guest GPRs to host registers for the life of a block
- reserve a few host registers for:
  - guest state pointer
  - dispatcher scratch
  - memory base / TLB fast path
  - current PC / exit code
- use block-local liveness, not fixed 1:1 global mapping

### LoongArch-specific note

LoongArch has a regular integer register file. That makes it suitable for:

- aggressive block-local remapping
- copy coalescing
- elimination of redundant guest-state loads/stores

Suggested policy:

- pin `r0` as constant zero in IR, never materialize in host state
- pin a small set of frequent ABI/runtime registers when profiling shows stable usage
- spill only on calls, MMIO exits, exceptions, barriers, or register pressure spikes

### Host backend strategy

For x86-64 host:

- use a compact linear-scan allocator with fixed reserved registers
- use LEA/CMOV/setcc-style lowering when profitable

For AArch64 host:

- exploit the larger integer register file to keep more guest GPRs resident
- prefer branchless lowering for common compare/select idioms

## Lazy Flags and Status Handling

LoongArch does not impose x86-style implicit flags pressure, but status/CSR work can still become overhead if modeled eagerly.

Use lazy evaluation for:

- condition-producing compare results
- selected CSR-derived status values
- exception metadata only when architecturally consumed

Mechanism:

- record pending compare descriptor in block state
- materialize only if a later consumer actually needs the architectural form
- fold compare + branch directly when possible
- avoid computing rarely-read status fields unless a privileged path or exception handler observes them

This is especially important in:

- integer-heavy UI logic
- syscall-heavy control code
- runtime dispatch layers

## Memory Consistency and Barrier Handling

Do not conservatively emit barriers around all translated memory accesses.

### Policy

- ordinary guest loads/stores lower without host fence insertion
- LoongArch barrier instructions lower to explicit ordering points
- MMIO paths remain strongly ordered
- atomic sequences and synchronization primitives get exact modeled ordering

### Implementation

Add a LoongArch memory-model analysis pass:

- classify accesses as normal, atomic, MMIO, or barrier-constrained
- fuse ordinary accesses inside a block
- insert runtime fences only where the guest memory model requires them

### Why this matters

Over-synchronization is one of the easiest ways to destroy DBT performance while still “being correct.”

The design goal is:

- preserve guest-visible ordering
- avoid imposing stronger host ordering than required

## Memory Translation and Fast Paths

The current tree uses direct `vaddr_* -> paddr_*` calls and device/MMIO dispatch.

For DBT:

- add a software TLB fast path in generated code
- keep MMIO on a guarded slow path
- cache page permission / code generation metadata alongside TLB entries

Generated memory access sequence:

1. fast TLB tag check
2. direct host memory access for RAM
3. slow path call for MMIO, page miss, protection fault, watchpoint, or dirty-page bookkeeping

This avoids calling generic C helpers for every RAM access.

## Optimization-Aware Instruction Mapping

Do not translate LoongArch instructions as naive one-to-one host sequences.

Examples of intended lowering quality:

- address-generation patterns become host LEA/add-shift forms
- compare+branch lowers as a single host compare-branch pair or compare-select pattern
- constant-building sequences are folded across block boundaries where legal
- load-use pairs are scheduled to reduce artificial dependencies
- common CSR reads are hoisted or cached when safe within privilege boundaries

For complex instructions:

- use hand-crafted lowering templates
- select between fast and exact variants depending on block context
- split uncommon traps/exceptions into side exits rather than bloating the hot path

## Interrupts, Exceptions, and Precise State

This project now has a better interrupt/device basis than before:

- CLINT-style timer/software interrupt path
- PLIC external interrupt path
- monitor-visible MMIO probing

DBT integration rule:

- maintain precise architectural state at TB boundaries and side exits
- permit deferred writeback inside a TB
- insert interrupt check points only at safe commit boundaries, not after every guest instruction

Recommended interrupt model:

- block carries a `max_commit_window`
- long traces insert periodic interrupt poll safepoints
- privileged instructions, barriers, MMIO, and chain exits always force a pollable boundary

This is realistic and avoids per-instruction polling overhead.

## System-Level Co-Design Assumptions

This design intentionally assumes tighter hardware/OS/runtime integration than a fully generic emulator.

### Assumptions

- kernel and core runtime code are stable and AOT-cache friendly
- system libraries and drivers are known enough to be profiled and specialized
- common device interactions can use narrow, optimized slow paths
- not all guest code needs equal translation effort

### What this buys us

- much lower warm-start cost
- persistent translation reuse across runs
- less code forced through generic translation
- better steady-state behavior on real applications

### What it does not try to solve perfectly

- arbitrary self-modifying code
- hostile JIT engines with frequent code patching
- maximum throughput on very SIMD-heavy kernels before vector lowering matures

## Workload Model

The engine is optimized for workloads where translation overhead amortizes well:

- desktop/UI frameworks
- middleware and app services
- I/O-heavy services
- general application logic
- kernel + driver paths with repeated hot loops

Expected weak spots, especially in early versions:

- SIMD-heavy compute kernels
- guest-in-guest JIT compilers
- extremely branch-chaotic microbenchmarks
- workloads dominated by code invalidation

This should be stated explicitly rather than hidden.

## Performance Model

This repo already has a lightweight cache/branch performance model in `src/utils/perf.c`.

For the DBT engine, extend it to report:

- translated blocks created / reused
- AOT hits / misses
- JIT tier promotions
- chain hit rate
- average guest instructions per TB
- average host cycles per translated block
- deopt / invalidation causes
- interrupt poll density

Single-core performance target:

- model a modern OoO LoongArch-class core as the baseline execution substrate
- translation overhead should be represented as frontend/runtime overhead on top of that baseline
- do not model the translated core as an artificially slow in-order machine unless a study specifically asks for it

## Correctness Model

The engine is not allowed to trade away architectural correctness for speed.

Guardrails:

- interpreter remains the oracle fallback
- privileged and MMIO-heavy paths can drop to helper calls
- translated code must preserve precise exception points
- page invalidation breaks cached blocks deterministically
- differential checking can compare DBT vs interpreter on selected windows

Recommended validation modes:

- per-block shadow verification in debug builds
- sampled re-execution in interpreter mode
- register-state equivalence at selected exits
- exception/interrupt replay checks

## Rollout Plan

### Phase 1: Structural refactor

- add `ENGINE_HYBRID_DBT` to `Kconfig`
- split common engine hooks from interpreter-specific stepping
- factor LoongArch decode into reusable frontend pieces
- define IR and TB cache metadata types

### Phase 2: Minimal block translator

- translate LoongArch integer basic blocks
- support direct RAM fast paths
- keep CSR, MMIO, exception-heavy ops on helper calls
- implement in-memory TB cache and direct chaining

### Phase 3: Selective JIT optimization

- add profiling counters
- promote hot blocks to optimized tier
- add linear-scan register allocation
- add block-local IR passes

### Phase 4: Persistent AOT cache

- hash stable code regions
- materialize persistent translated artifacts
- add loader/validator for AOT cache reuse across runs

### Phase 5: Advanced system behavior

- better TLB fast paths
- barrier-aware memory model lowering
- vector/SIMD translation subset
- debugger and trace integration for translated blocks

## Minimal File Changes Needed First

If implementation starts now, the first concrete repo edits should be:

- `Kconfig`
  - add `ENGINE_HYBRID_DBT`
- `src/engine/filelist.mk`
  - support the new engine directory
- `src/cpu/cpu-exec.c`
  - abstract the instruction/block stepping entry
- `src/isa/loongarch64/inst.c`
  - split decode from execute
- `src/isa/loongarch64/include/isa-def.h`
  - formalize DBT-visible architectural state layout
- `src/utils/perf.c`
  - add DBT metrics

## Why This Beats a Naive Interpreter

Compared with the current interpreter:

- fewer dispatches
- fewer guest-state synchronizations
- fewer helper calls on ordinary RAM accesses
- higher-quality control-flow handling
- persistent reuse of translated regions
- workload-aware optimization instead of flat per-instruction cost

Compared with a generic portability-first translator:

- more LoongArch-specific lowering quality
- stronger use of AOT for stable system software
- less conservative memory-order handling
- more system-aware “do not translate what you can co-design away” behavior

## Summary

The right way to extend this project is not to bolt a JIT onto `inst.c`.

The right shape is:

- interpreter as oracle and fallback
- new `hybrid_dbt` engine
- block/trace translation
- AOT for stable code, JIT for hot dynamic code
- strong register mapping and lazy status handling
- precise but not over-conservative memory/interrupt behavior
- persistent translation cache

That gives this NEMU tree a path toward a LoongArch simulator that is both research-relevant and practically fast, while staying distinct from a traditional emulator whose main ambition is just correctness plus portability.
