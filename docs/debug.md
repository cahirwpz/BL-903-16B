# Debug and programming

Debug interfaces, board-agnostic probing steps and bring-up plan for the
main SoC.

## Documented interfaces

TXW81x uses C-SKY two-wire JTAG2/CKHAD, not ARM SWD. Taixin documents
CK-Link / TX-CLINK for debug and TXLink-Lite for production [R6], [R7].

**Table 1.** Documented TXW81x debug and programming pins ([R4], [R6], [R14])

| Interface | Signal | TXW81x GPIO | TXW818 pin |
| --- | --- | --- | ---: |
| CK-Link / TX-CLINK | TMS / data | PA9 | 48 |
| CK-Link / TX-CLINK | TCK / clock | PA10 | 47 |
| TXLink-Lite | HDA | PA8 | 49 |
| TXLink-Lite | HCK | PA9 | 48 |
| Both | GND | Ground | Board GND |
| Both | VREF | I/O reference | `VCC` (3.3 V) |

Table 1 follows Taixin's FAQ [R6] and schematic guide [R14]. One TXW817 report
[R8] gives both pin orders, and another [R20] agrees with Table 1. Pin numbers
assume a TXW818 QFN68 package [R4].

## Probing your unit

This repo keeps no retail PCB pad or trace maps. With batteries removed,
locate pin 1 on your SoC. Check continuity from datasheet pins 47–49 to
accessible pads.

Check `PA9` and `PA10` for power nets before connecting a probe. Never attach
probes to unverified power pads.

### Shared pins

`PA9` and `PA10` carry JTAG2 but also serve as buttons. The decoded loader
drives `PA10` low, then makes both button inputs with a `PA10` IRQ. Stock apps
also drive `PA10` low [early](startup.md#clock-watchdog-and-log).

Attaching after boot may fail. Open switches are harmless unless
firmware remaps them.

## UART log

`UART0` opens TX-only on `PA12` at 921600 8N1 (`RX` unmapped; `UART1` unused)
[R2], [R17]. The loader keeps [the log off](apfd.md#uart-log-gate) except on
crashes/asserts.

Check for 3.3 V levels, then connect only GND and TX. Untested.

## Bring-up checklist

1. Confirm SoC package, pin-1 corner and datasheet rails (`VCC`, `VCC18`,
   `VDD`) on your unit [R14].
2. Unpowered, beep SoC pins 47–49 to accessible pads and measure resistance
   to GND and `VCC`.
3. Under normal power, measure the SoC I/O rail (not battery voltage).
   Restore isolated NOR VCC, share GND and avoid dual power sources.
4. Attach a [CK-Link probe](probe.md) at 120 kHz [R7]. Detect only—no
   erase, flash or load.
5. Record CPU type, debug ID, breakpoints and memory map. Inspect SRAM and
   PSRAM against the [memory map](format.md#cpu-memory-map).
6. With a tested recovery path, test a 32 MiB NOR algorithm on a spare
   chip. Skip chip erase.

TXLink-Lite is an untested alternative [R6].

Do not short flash pins or force rails.

## Tools

- [CK-Link probe and DebugServer](probe.md), with GDB [R9]. OpenOCD has no
  C-SKY target (checked at `3afb6b9`, 2026-12-24).
- A [RAM flasher](flash-jtag.md) could program flash; none exists yet.
- C-SKY Flash Programmer needs a target flash algorithm [R7], [R8]. TXW817
  success does not prove 32 MiB NOR support.
- TL866II+ remains the proven read and recovery tool.
- AVR ISP and ARM SWD probes are not substitutes.

A working debugger enables CPU ID, memory reads and RAM tests without a
clip. Flash support still needs verification.

[R2]: references.md#r2
[R4]: references.md#r4
[R6]: references.md#r6
[R7]: references.md#r7
[R8]: references.md#r8
[R9]: references.md#r9
[R14]: references.md#r14
[R17]: references.md#r17
[R20]: references.md#r20
