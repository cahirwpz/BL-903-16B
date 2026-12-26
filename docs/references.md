# References and provenance

The board-specific observations are from photographs, measurements and a
local read of one privately owned specimen, examined on 2026-12-26.
No original firmware or media were retained in this repository. Device
serials, packaging photographs, game identifiers and individual binary
contents are deliberately omitted.

Use these labels when adding findings:

- **Observed / measured**: visible label, electrically measured net, programmer
  result or validated metadata from the private specimen.
- **Strong inference**: multiple independent matches but not a physical ID.
- **Candidate / reference**: matching external documentation or visual
  tracing; validate against the specimen before connecting hardware.
- **Unknown**: not yet measured or decoded.

External documentation is linked, not redistributed. The source projects
are independent of this repository; no endorsement is implied.

## R1

[Action Poland, product 3226176](https://www.action.com/pl-pl/p/3226176/konsola-do-gier-retro/) — retail identification, 100 games, product listing.

## R2

[yohanes/hoco-public](https://github.com/yohanes/hoco-public) — independent Q47
application SDK. Relevant files:
[README](https://github.com/yohanes/hoco-public/blob/HEAD/README.md),
[hardware](https://github.com/yohanes/hoco-public/blob/HEAD/docs/hardware.md),
[build](https://github.com/yohanes/hoco-public/blob/HEAD/docs/build.md),
[installation](https://github.com/yohanes/hoco-public/blob/HEAD/docs/install.md),
[provenance](https://github.com/yohanes/hoco-public/blob/HEAD/docs/provenance.md).
Read on 2026-12-26; HEAD may change.

## R3

[Taixin TXW81x product family](https://taixin-semi.com/en/products/txw81x) —
variant table, CPU, maximum clock, memory sizes and packages.

## R4

[TXW818 datasheet v1.2](https://www.txw.ac/assets/datasheets/txw818-1.2-e4655d5056438450.pdf) —
block diagram, pin assignment (printed p. 6), mechanical dimensions,
peripheral mux and CPU/memory characteristics. Copy hosted on txw.ac.

## R5

[Macronix MX25L25635F datasheet rev. 1.5](https://www.macronix.com/Lists/Datasheet/Attachments/8666/MX25L25635F%2C%203V%2C%20256Mb%2C%20v1.5.pdf) —
candidate 3 V-class 256 Mbit part and SOP16 pinout; not proof of exact SKU.

[Macronix high-density serial flash addressing application note (AN0209)](https://www.macronix.com/Lists/ApplicationNote/Attachments/1893/AN0209%20-%20High%20density_Serial_Flash_Addressing.pdf).

## R6

[Taixin programming and troubleshooting FAQ](https://taixin-semi.com/en/docs/wi-fi-soc/latest/TXW%20%E7%83%A7%E5%BD%95%E6%96%B9%E6%B3%95%E5%8F%8A%E7%83%A7%E5%BD%95%E5%BC%82%E5%B8%B8%E6%8E%92%E6%9F%A5%E6%96%B9%E6%B3%95?navigation=1&series=txw81x) —
TX-CLINK and TXLink-Lite wiring, pin multiplexing, supported flash prerequisite.

## R7

[Taixin TXW81x SDK quick-start manual](https://taixin-semi.com/en/docs/txw81x/latest/TXW81x%20SDK%E5%BF%AB%E9%80%9F%E5%85%A5%E9%97%A8%E6%89%8B%E5%86%8C?navigation=1&series=txw81x) —
debugger configuration, flash programming, application startup and peripherals.

## R8

[TXW817 CK-Link read/write experiment](https://www.elektroda.com/rtvforum/topic4123724.html) —
independent report, not this console; signal ordering differs from R6.

## R9

[Independent Linux C-SKY toolchain/debugger notes](https://github.com/cjacker/opensource-toolchain-w80x-air101-air103) —
T-Head Debug Server and GDB on related cores. Not a BL-903-16B compatibility claim.

## R10

[Taixin XuanTie C-SKY toolchain repository](https://github.com/Taixin-Semiconductor/XuanTie-CSKY-Toolchains) —
compiler distribution referenced by R2.

## R11

[8002D example manufacturer specification](https://en.chipsourcetek.com/Audio-Chip/2199.html) —
bridge-output audio amplifier; the actual supplier for U4 is unidentified.

## R12

[GNU binutils C-SKY opcode definitions](https://sourceware.org/git/?p=binutils-gdb.git;a=blob;f=opcodes/csky-opc.h;hb=HEAD) —
reference for matching instruction encodings. The earlier analysis manually
checked a few leading instructions, not a full disassembly.
