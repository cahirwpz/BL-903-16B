# Registers, reset, watchdog, clocks and interrupts

System registers of the SoC. Facts come from the decoded [boot loader](boot.md)
and `.dfxz` apps (own dump, 2026-12-28). None are tested on hardware.

## Register bases

Literal pools and device structs match TXW81x bases in [R2] and [R13]. See
[peripherals](peripherals.md) for graphics, DMA, crypto and audio capabilities.

**Table 1.** Peripheral base addresses ([R2], [R13] `05bd1742`, loader & `.dfxz`, 2026-12-28)

| Base | Peripheral | Provenance |
| --- | --- | --- |
| `0x40000000`, `0x40001000` | `QSPI` (SPI NOR), `OSPI`/SPI bus (loader) | Observed + [R13] |
| `0x40004000`..`0x40004600` | `UART0/1`, `SPI0/1`, `I2C1` (`0x40004600`) | Observed + [R13] |
| `0x40005000..0x40005200` | `PRC`, `VPP`, `JPG` | [R13]; not in `.dfxz` |
| `0x40007000`, `0x40007100..200` | `LCDC`/`SCALE0` (obs.), `SCALE1..3` ([R13]) | Observed + [R2], [R13] |
| `0x40008000`, `0x400080c0..110` | `AUDAC`/DSP (obs.), `IIS0/1`, `PDM` (loader) | Observed + [R2], [R13] |
| `0x40012000`, `0x40017000` | `SYS_AES`, `CRC32` | Observed + [R13] |
| `0x40015000`..`0x40015b00` | `WDT`, `Timer0`–`Timer3`, aux timer `0x40015b00` | Observed + [R2], [R13] |
| `0x40018000`, `0x40019000`, `0x4001a000` | `PMU`, `EFUSE`, `ADKEY` | Observed + [R13] |
| `0x40020000` | `SYSCTRL` (`SYS_KEY` `0x3fac87e4`, `CLK_CON3` `+0x50`) | Observed + [R2], [R13] |
| `0x40020a00..0x40020e00` | `GPIOA`, `GPIOB`, `GPIOC`, `GPIOE` | Observed + [R2], [R13] |
| `0x40021200`, `0x40021400` | `M2M_DMA`, `SDHOST` | Observed + [R2], [R13] |
| `0xe000e010`, `0xe000e100`, `0xe000f000` | `CORET`, `VIC`, `CACHE` | Observed + [R2], [R13] |

## Reset cause

**Table 2.** Reset-cause bits (decoded loader, 2026-12-28)

| Cause | Register | Bit |
| --- | --- | --- |
| Reset pin | `0x400180a4` | 28 |
| Soft reset | `0x40020090` | 31 |
| Watchdog | `0x40015000` | 6 |
| Deep sleep | `0x4002008c` | 2 |

The loader clears the soft-reset bit early.

## Watchdog

Watchdog keys go to `0x40015004`: `0xaaaa` feeds, `0xcccc` starts and `0xdddd`
stops. Keys `0xaa55`/`0x5555` unlock period writes to `0x40015000` bits 0–3.

## Clocks

Code assumes a 40 MHz crystal and 120, 160, 192 or 240 MHz clocks. Register
`0x40020048` bits 0–5 hold the divider minus one.

## Interrupts

**Table 3.** IRQ numbers in the loader's device table (2026-12-28)

| Block | IRQ |
| --- | --- |
| `UART0`, `UART1`, `LCDC`, `QSPI` | 2, 3, 4, 5 |
| `SPI0`, `SPI1`, `I2C1`, `OSPI` (`0x40001000`) | 6, 7, 8, 9 |
| `Timer0`–`Timer3`, `AUDAC`/`AUADC` | 10–13, 16–17 |
| `SDHOST`, `SYS_AES`, `CRC32`, `ADKEY` | 20, 26, 27, 28 |
| `PMU`/LVD (candidate), `IIS0`, `IIS1` | 32, 35, 36 |
| `GPIOA`/`B`/`C`/`E`, aux timer, `PDM` | 37 (shared), 44, 45 |

## Boot information in SRAM

High SRAM (`0x20043C00..0x20043FFF`) holds mask-ROM boot fields (strong
inference). Bit 1 of `0x20043c5c` is a fallback watchdog-reset flag when the
WDT clock gate is off. The loader also copies `0x20043e58` and
`0x20043e74[0x20043e86]` to SRAM (unused later).

Byte `0x20043e87` holds flash size (`25` = 32 MiB) in bits 0–4 and PSRAM-ready
in bit 7. If bit 7 is clear, `EFUSE` (`0x40019000`) selects 2, 4 or 8 MiB
PSRAM timing. Physical PSRAM size stays unknown.

[R2]: references.md#r2
[R13]: references.md#r13
