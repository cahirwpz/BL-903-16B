# Registers, reset, watchdog, clocks and interrupts

System registers of the SoC. Unless marked otherwise, facts are observed in the
decoded [boot loader](boot.md) (own dump, 2026-12-28). None are tested on
hardware.

## Register bases

Literal pools in stock `.dfxz` apps match the TXW81x bases in [R2] and [R13].
[Peripherals](peripherals.md) says what the display, DMA and audio blocks can do.

**Table 1.** Peripheral base addresses ([R2], [R13] `05bd1742`, local `.dfxz`)

| Base | Peripheral | Provenance |
| --- | --- | --- |
| `0x40000000` | `QSPI` (SPI NOR) | Observed in `.dfxz` + [R13] |
| `0x40004000`, `0x40004400` | `UART0`, `SPI0` | Observed in `.dfxz` + [R13] |
| `0x40005000..0x40005200` | `PRC`, `VPP`, `JPG` | [R13]; not seen in `.dfxz` |
| `0x40007000` | `LCDC` / `SCALE0` | Observed in `.dfxz` + [R2], [R13] |
| `0x40007100..0x40007200` | `SCALE1..3` | [R13]; not seen in `.dfxz` |
| `0x40008000` | `AUDAC` and audio DSP | Observed in `.dfxz` + [R2], [R13] |
| `0x400080c0..0x40008110` | `IIS0`, `IIS1`, `PDM` | [R13]; not seen in `.dfxz` |
| `0x40015000` | `WDT` | Observed in `.dfxz` + [R13] |
| `0x40015100..0x40015400` | `Timer0`–`Timer3` | Observed in `.dfxz` + [R2], [R13] |
| `0x40017000`, `0x40018000`, `0x4001a000` | `CRC32`, `PMU`, `ADKEY` | Observed in `.dfxz` + [R13] |
| `0x40020000` | `SYSCTRL` (`SYS_KEY` `0x3fac87e4`) | Observed in `.dfxz` + [R2], [R13] |
| `0x40020a00..0x40020e00` | `GPIOA`, `GPIOB`, `GPIOC`, `GPIOE` | Observed in `.dfxz` + [R2], [R13] |
| `0x40021200`, `0x40021400` | `M2M_DMA`, `SDHOST` | Observed in `.dfxz` + [R2], [R13] |
| `0xe000e100`, `0xe000f000` | `VIC`, `CACHE` | Observed in `.dfxz` + [R2], [R13] |

## Reset cause

**Table 2.** Reset-cause bits (decoded loader, 2026-12-28)

| Cause | Register | Bit |
| --- | --- | --- |
| Reset pin | `0x400180a4` | 28 |
| Soft reset | `0x40020090` | 31 |
| Watchdog | `0x40015000` | 6 |
| Deep sleep | `0x4002008c` | 2 |

The loader writes the soft-reset bit back early, which probably clears it. Apps
may not see it.

IRQ 32 reports low voltage and over-current on several rails. This may help to
diagnose weak batteries (candidate).

## Watchdog

The loader [stops the watchdog](boot.md#state-at-app-start) before an app. Stock
apps [start it again](startup.md#clock-watchdog-and-log).

Keys go to `0x40015004`: `0xaaaa` feeds, `0xcccc` starts and `0xdddd` stops.
We saw all three in one stock app; the loader also uses `0xdddd`.

First setup writes keys `0xaa55` and `0x5555` before the period. Later period
changes skip them.

## Clocks

- The code assumes a 40 MHz crystal.
- CPU speeds divide a 120, 160, 192 or 240 MHz source.
- Bits 0–5 of `0x40020048` hold the divider minus one.

## Interrupts

**Table 3.** IRQ numbers in the loader's device table (2026-12-28)

| Block | IRQ |
| --- | --- |
| `UART0`, `UART1` | 2, 3 |
| `LCDC` | 4 |
| `SPI0`, `SPI1` | 6, 7 |
| `Timer0`–`Timer3` | 10–13 |
| `SDHOST` | 20 |
| `AES`, `CRC32` | 26, 27 |
| `IIS0`, `IIS1` | 35, 36 |
| `GPIOA`, `B`, `C`, `E` | 37, shared |
| `PDM` | 45 |

## Boot information in SRAM

Byte `0x20043e87` holds a flash size code in bits 0–4. Code 25 means 32 MiB.
Bit 7 says that PSRAM is ready.

The mask ROM probably writes this byte (strong inference).

If bit 7 is clear, the loader picks a PSRAM setup from an eFuse ID. Its table
lists 2, 4 and 8 MiB parts. Our PSRAM size stays unknown.

[R2]: references.md#r2
[R13]: references.md#r13
