# CK803S CPU and cache microarchitecture

Core pipeline, ISA, cache and memory notes for TXW818. Sources: [R2]
(`5c069552`), [R4], [R10], [R12], [R13] (`05bd1742`), [R15] (`9f7121f7`)
and [R16] (2026-12-27). None are measured on BL-903-16B silicon yet.

## Core overview

Treat this chip like a **Cortex-M3 / M4 without FPU**. It runs a 3-stage
in-order scalar pipeline up to 240 MHz ([R4], [R16]).
Stock apps [request that speed](startup.md).

Clocks, register bases and IRQ numbers are in [system](system.md). See [R15] for the
C-SKY V2 ISA and ABI v2 manuals.

**Table 1.** TXW818 CK803S microarchitecture ([R2] `5c069552`, [R4], [R10], [R13] `05bd1742`, [R15] `9f7121f7`, [R16] 2026-12-27)

| Feature | TXW818 / CK803S detail | Confidence & source |
| --- | --- | --- |
| Pipeline | 3-stage in-order scalar (~1.5 DMIPS/MHz class) | Candidate / reference ([R16]) |
| Branch predictor | None (no BTB; short 3-stage branch penalty) | Candidate / reference ([R16]) |
| ISA & ABI | C-SKY V2 little-endian, mixed 16/32-bit ops | Observed (`.dfxz`, [R12], [R15]) |
| Registers | 16 × 32-bit GPRs (`r0..r15`), `cr<0..4,0>`, `cr<31,0>`, `cr<15,1>` | Observed (loader, `.dfxz`) |
| Integer ALU | Hardware `mult`, `divs`, `divu`, `ff1`, `revb`, `revh` | Observed (loader, `.dfxz`) |
| FPU & DSP | No FPU (soft-float only); no DSP/SIMD enabled | Strong inference ([R10], [R13]) |
| MMU / MPU | No MMU; no MPU (`__MPU_PRESENT = 0`) | Candidate / reference ([R13]) |
| Interrupts | `VIC`, 3-bit priority, `CORET` timer | Candidate / reference ([R13]) |
| Debug | JTAG2 (`PA9`/`PA10`); 1 HW breakpoint typical | Candidate / reference ([R16]) |

## Unified cache

`core_803.h` [R13] exposes a **unified I+D cache** with **16-byte lines**
(`CIR[31:4]`) and four `CRCR` regions. Stock apps enable write-back caching
(`CER = 0x15`) over PSRAM (`0x38000000`) and clean 16-byte lines before DMA
(`sys_dcache_clean_range`). The 272 KiB SRAM stays uncached for DMA [R2].

The loader enables the cache clock (`CLK_CON3` bit 25) and starts `CPFCR`
counters. It sets `CRCR0 = 0x1800002d` for the 8 MiB flash window (observed,
2026-12-28). PSRAM size itself is unmeasured.

Caching PSRAM is mandatory: Q47 render time fell from 64 ms to 2 ms [R2].
Total cache size and associativity (typically 2-way on CK803) are still
**unknown** on this silicon.

The controller includes hardware counters: `CPFCR` (`+0xFF4`), `CPFATR`
accesses (`+0xFF8`) and `CPFMTR` misses (`+0xFFC`) [R13]. Read them over JTAG2 to
measure the cache.

## Coding rules

- **No floating point:** Use integer or fixed-point math only. The `txw818`
  build links with `-nostdlib` (no `-lgcc`/`-lm`), so soft-float ops fail at
  link time.
- **Mind the unified cache:** Large linear PSRAM reads can evict hot loop
  code. Keep DMA buffers in uncached SRAM and hot assets aligned to 16 bytes.

[R2]: references.md#r2
[R4]: references.md#r4
[R10]: references.md#r10
[R12]: references.md#r12
[R13]: references.md#r13
[R15]: references.md#r15
[R16]: references.md#r16
