# Debug and programming

Debug interfaces, candidate pads and bring-up plan for U1.

## Documented interfaces

TXW81x uses C-SKY two-wire JTAG2/CKHAD, not ARM SWD. Taixin documents
CK-Link / TX-CLINK for debug and TXLink-Lite for production [R6], [R7].

**Table 1.** Documented TXW81x debug and programming pins

| Interface | Signal | TXW81x GPIO | TXW818 pin |
| --- | --- | --- | ---: |
| CK-Link / TX-CLINK | TMS / data | PA9 | 48 |
| CK-Link / TX-CLINK | TCK / clock | PA10 | 47 |
| TXLink-Lite | HDA | PA8 | 49 |
| TXLink-Lite | HCK | PA9 | 48 |
| Both | GND | Ground | Board GND |
| Both | VREF | I/O reference | Board I/O rail |

Table 1 follows Taixin's FAQ [R6]. A TXW817 report [R8] swaps PA9/PA10
clock/data, so verify direction first. These interfaces are not
interchangeable, and pin numbers assume TXW818 QFN68.

## Candidate contact points

From PCB photos only, with CN1 on the right:

- Resistors R25, R23, R26 and R28 sit below U1's left side. Visually, pin 48
  may reach R25 (U1 side) and pin 49 may reach R23.
- Pin 47 runs left/down into a track group; its endpoint is unknown.
- Round pads near Z6/R25 and C44 are candidates. Far-side pads of empty
  resistors may not reach U1.
- HOME, START, A and B pads have unknown U1 pins. Shared PA9/PA10 switches
  work when open, unless firmware remaps the pins.
- Square pad pairs near SW1 and FB8 sit near power nets; do not attach probes
  blindly.
- Staggered pads by CN1 appear tied to the LCD, not debug.

No JTAG2 pad is proven yet. No debugger has been attached or used for flash
writes.

## Bring-up checklist

1. Confirm pin-1 orientation, pin count, package and Y1/DAC continuity.
2. Unpowered (no batteries or probe), trace U1 pins 47/48/49 to pads and
   measure resistance. Map HOME/START pins and check for rail or peripheral
   sharing.
3. Under normal power, measure the SoC I/O rail (not battery voltage).
   Restore isolated U7 VCC, share ground and avoid dual power sources.
4. Attach CK-Link Lite V2 and T-Head Debug Server at 120 kHz [R7]. Select
   C-SKY JTAG2 and detect only—no erase, flash or load.
5. Record CPU type, debug ID, breakpoints and memory map. If read-only attach
   works, inspect SRAM/PSRAM against reference data.
6. Only with a tested recovery path, evaluate a 32 MiB NOR flash algorithm.
   Test sector writes on a spare chip; skip chip erase.

Firmware may remap PA9/PA10; TXLink-Lite is an alternative [R6]. Neither is
proven here. Do not short flash pins or force rails.

## Tools

- CK-Link Lite V2 and T-Head Debug Server; independent notes cover Linux
  GDB [R9].
- C-SKY Flash Programmer needs a target flash algorithm [R7], [R8]. TXW817
  success does not prove 32 MiB NOR support.
- TL866II+ remains the proven read and recovery tool.
- AVR ISP and ARM SWD probes are not substitutes.

A working debugger enables CPU ID, memory reads and RAM tests without a clip.
Flash support still needs verification.

[R6]: references.md#r6
[R7]: references.md#r7
[R8]: references.md#r8
[R9]: references.md#r9
