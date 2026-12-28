# Reset, watchdog, clocks and interrupts

System registers that the decoded [boot loader](boot.md) uses. All rows are
observed in its code (own dump, 2026-12-28). None are tested on hardware.

## Reset cause

**Table 1.** Reset-cause bits (decoded loader, 2026-12-28)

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

The loader stops the watchdog with key `0xdddd` just before it starts an app.
An app therefore starts with the watchdog off. Stock apps
[start it again](startup.md#clock-watchdog-and-log).

First setup writes keys `0xaa55` and `0x5555` before the period. Later period
changes skip them.

## Clocks

- The code assumes a 40 MHz crystal.
- CPU speeds divide a 120, 160, 192 or 240 MHz source.
- Bits 0–5 of `0x40020048` hold the divider minus one.

## Interrupts

**Table 2.** IRQ numbers in the loader's device table (2026-12-28)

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
