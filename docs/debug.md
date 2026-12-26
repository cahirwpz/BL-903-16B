# Debug and programming

## Documented interfaces

TXW81x uses C-SKY's two-wire debug protocol (JTAG2/CKHAD, not ARM SWD).
Taixin documents CK-Link / TX-CLINK for debugging and programming and a
separate TXLink-Lite production programmer [R6](references.md#r6), [R7](references.md#r7).

| Interface | Signal | TXW81x GPIO | TXW818 pin (conditional) |
| --- | --- | --- | ---: |
| CK-Link / TX-CLINK | TMS / data | PA9 | 48 |
| CK-Link / TX-CLINK | TCK / clock | PA10 | 47 |
| TXLink-Lite production | HDA | PA8 | 49 |
| TXLink-Lite production | HCK | PA9 | 48 |
| Both | GND | Ground | Board ground |
| Both | VREF | I/O supply reference | Board I/O rail |

The CK-Link mapping above follows Taixin's programming FAQ [R6]. An
independent TXW817 experiment [R8] reports PA9/PA10 clock/data in the
opposite order; confirm the target/device documentation and signal direction
before using either pin assignment. Do not treat the two interfaces as
interchangeable. The QFN68 pin numbers apply only if U1 is indeed TXW818.

## Candidate contact points

Based on PCB photographs only, with the LCD connector at right:

- Four resistors/footprints immediately below the left part of U1:
  R25, R23, R26 and R28. From visual tracing only, U1 pin 48 may reach
  the U1-facing pad of R25 and pin 49 may reach that of R23.
- Pin 47 appears to run left/down into the track group; endpoint unknown.
- The round pad near Z6/R25 and the nearby round pad near C44 are additional
  candidates. A pad on the far side of an unpopulated resistor is not
  automatically connected to the SoC.
- HOME, START, A and B have test pads; their U1 pin mappings remain unknown.
  If buttons share PA9/PA10, the probe may still be electrically usable
  when switches are open, but firmware pin multiplexing may prevent attach.
- Two square pad pairs near SW1 and FB8 are lower-priority candidates
  (near the supply network); do not attach debug signals on appearance alone.
- Staggered round pads next to CN1 appear associated with the LCD connector;
  not identified as a debug header.

No JTAG2 contact has been proven on the specimen. No debugger has been
connected and no debug-mediated flash write has been performed.

## Bring-up checklist

1. Confirm pin-1 orientation, pin count, package and independent oscillator/
   DAC traces.
2. With batteries and programmer disconnected, check continuity from U1
   47/48/49 to the candidate pads (both sides of any intervening resistor).
   Record resistance as well as continuity. Map HOME/START GPIO rather than
   assuming their pin numbers. Check whether a candidate is tied to power
   or ground, or shared with a peripheral.
3. Measure the actual SoC I/O rail with normal board power. The battery input
   is not a 3.3 V reference. Restore isolated U7 supply before normal
   CPU operation. Establish a common ground, appropriate level and no
   conflicting power sources.
4. Use a CK-Link Lite V2 and T-Head Debug Server with a conservative debug
   clock (Taixin suggests 120 kHz for initial debug [R7]). Use the correct
   C-SKY target and protocol. Start with detection only; do not request
   flash download, erase or an application load.
5. Record the reported CPU type, debug ID, breakpoints and memory regions.
   If a read-only attach works, test SRAM/PSRAM reads and compare against
   the local reference evidence before attempting any firmware changes.
6. Only after a verified recovery path, evaluate a flash programming algorithm
   that supports this exact NOR and the entire 32 MiB address range. Prefer
   a spare part; validate reads and targeted sector writes, not chip erase.

Taixin notes that PA9/PA10 may be taken over by running firmware; its
production programmer is an alternative in some cases [R6]. The technique
for this board is not established. Do not short unidentified flash pins
or force power rails as a first-line troubleshooting step.

## Tools

- CK-Link Lite V2 / T-Head Debug Server; Linux GDB integration is documented
  by an independent C-SKY toolchain project [R9].
- C-SKY Flash Programmer (vendor Windows utility) uses a target-specific
  flash algorithm [R7](references.md#r7), [R8](references.md#r8). A TXW817 read/write demonstration is not proof
  of support for this larger external NOR.
- TL866II+ remains the demonstrated physical read/recovery method.
- AVR ISP programmers and generic ARM SWD probes are not direct substitutes.

A successful debugger connection would permit CPU identification, memory/
register inspection and potentially RAM-loaded experiments, without a
physical SOIC clip for every iteration. Actual device capability and flash
support must be verified.

[R6]: references.md#r6
[R7]: references.md#r7
[R8]: references.md#r8
[R9]: references.md#r9
