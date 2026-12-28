# Executable runtime and MMIO map

Startup contract, MMIO bases and APFD handoff for `.dfxz` apps. Findings come
from disassembling local `.dfxz` binaries with `csky-elfabiv2-objdump`,
checked against Q47 [R2] and OpenTXW81X [R13]. None are live hardware tests.

## Flat binary startup (`0x38000000`)

All 101 stock `.dfxz` files unwrap to flat CK803 binaries linked at
`0x38000000` (observed). Every file shares the same leading vectors: `vec[0] =
0x38000a68` (reset) and `vec[1..15] = 0x380009b8` (default trap).

At `0x38000a68`, startup clears IRQs (`psrclr ee, ie`), sets `cr<0,0>` to
`0x80000200` and clears bit 3 of `cr<31,0>`. It sets stack `r14` in SRAM
(`0x20002680`), copies `.data` to `0x20001000` and zeroes `.bss`. It then
calls init and `main`.

## Verified TXW81x MMIO bases

Literal pools in stock `.dfxz` binaries match the TXW81x peripheral bases in
[R2] and [R13]. See [peripherals](peripherals.md) for display, DMA and audio
capabilities.

**Table 1.** SoC peripheral base addresses and provenance

| Base | Peripheral | Provenance |
| --- | --- | --- |
| `0x40000000` | `QSPI` (SPI NOR) | Observed in `.dfxz` + [R13] |
| `0x40004000` / `0x4400` | `UART0` / `SPI0` | Observed in `.dfxz` + [R13] |
| `0x40007000` | `LCDC` / `SCALE0` | Observed in `.dfxz` + [R2], [R13] |
| `0x40008000` | `Audio DAC` | Observed in `.dfxz` + [R2], [R13] |
| `0x40015000` | `WDT` | Observed in `.dfxz` + [R13] |
| `0x40015100..0x40015400` | `Timer0`–`Timer3` | Observed in `.dfxz` + [R2], [R13] |
| `0x40017000` / `0x8000` / `0xa000` | `CRC32` / `PMU` / `ADKEY` | Observed in `.dfxz` + [R13] |
| `0x40020000` | `SYSCTRL` (`SYS_KEY` `0x3fac87e4`) | Observed in `.dfxz` + [R2], [R13] |
| `0x40020a00..0x40020e00` | `GPIOA`, `GPIOB`, `GPIOC`, `GPIOE` | Observed in `.dfxz` + [R2], [R13] |
| `0x40021200` / `0x1400` | `M2M_DMA` / `SDHOST` | Observed in `.dfxz` + [R2], [R13] |
| `0xe000e100` / `0xf000` | `VIC` / `CACHE` | Observed in `.dfxz` + [R2], [R13] |

## APFD handoff and board ID

The stock runtime reads a 1024-byte `APFD` block at SRAM `0x20043800`
(observed, matching [R2]).

**Table 2.** `APFD` handoff fields at `0x20043800`

| Offset | Field | Provenance |
| --- | --- | --- |
| `+0x0` | Magic `'APFD'` (`0x44465041`) | Observed in `.dfxz` + [R2] |
| `+0x4` | 16-bit board ID (`get_board_id`) | Observed; loader sets `0xad91` ([board-id](board-id.md)) |
| `+0x7` | Next app path (`1:/YogaGameData/...`) | Observed in `.dfxz` + [R2] |
| `+0x156` | `PA12` use: `0` = [UART log](startup.md#uart-log-gate), else speaker mute | Observed; loader sets `1` |
| `+0x169` | Storage: `0` = NOR (`1:/`), `1` = SD (`0:/`) | Observed in `.dfxz`; Q47 uses `1` |
| `+0x17c` / `+0x180` | Speaker mute pin and active level | Observed; loader sets `PA12`, `1` |
| `+0x184` | 200-byte LCD panel descriptor | Observed in [boot loader](boot.md); see [panel](panel.md) |
| `+0x3ff` | Zero-sum checksum over 1024 bytes | Observed in `.dfxz` + [R2] |

Button, LCD and mute pins depend on the ID at `0x20043804`. See
[board-id](board-id.md) for the known paths.

## Toolchain workflow

```sh
source ./activate
python3 tools/dfxz.py unwrap app.dfxz /tmp/app.bin
csky-elfabiv2-objdump -D -b binary -m csky --adjust-vma=0x38000000 /tmp/app.bin
```

Build apps with `csky-elfabiv2-gcc -mcpu=ck803 -Os` and flatten with
`csky-elfabiv2-objcopy -O binary`. Wrap via `tools/dfxz.py wrap` and repack
with `tools/flash.py pack`, keeping `boot.bin` and `tail.bin` intact.

[R2]: references.md#r2
[R13]: references.md#r13
