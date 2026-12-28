# References and provenance

Board notes come from measurements, public docs and one private flash read on
2026-12-26. This repo keeps no firmware, media, serials, photos, PCB
layouts, schematics, BOMs or board trace maps.

Use these labels when adding findings:

- **Observed / measured**: printed mark, meter reading, programmer output or
  checked image metadata.
- **Strong inference**: several matching clues, but no physical chip ID.
- **Candidate / reference**: outside docs or visual traces; verify before
  wiring hardware.
- **Unknown**: not yet measured or decoded.

External docs are linked, not copied. Linked projects are independent.

## R1

[Action Poland, product 3226176](https://www.action.com/pl-pl/p/3226176/konsola-do-gier-retro/)
— retail listing for the 100-game unit.

## R2

[yohanes/hoco-public](https://github.com/yohanes/hoco-public) — MIT Q47 app
SDK, pinned at `5c069552` in `third_party/hoco-public`. Docs:
[README](https://github.com/yohanes/hoco-public/blob/HEAD/README.md),
[hardware](https://github.com/yohanes/hoco-public/blob/HEAD/docs/hardware.md),
[audio](https://github.com/yohanes/hoco-public/blob/HEAD/docs/audio.md),
[build](https://github.com/yohanes/hoco-public/blob/HEAD/docs/build.md),
[install](https://github.com/yohanes/hoco-public/blob/HEAD/docs/install.md),
[provenance](https://github.com/yohanes/hoco-public/blob/HEAD/docs/provenance.md).
Read on 2026-12-26 and 2026-12-27; `HEAD` may change.

## R3

[Taixin TXW81x product family](https://taixin-semi.com/en/products/txw81x) —
chip variants, CPU, max clock, RAM sizes and packages.

## R4

[TXW818 datasheet v1.2](https://www.txw.ac/assets/datasheets/txw818-1.2-e4655d5056438450.pdf)
— block map, pinout (p. 6), package, pin mux and CPU/RAM specs.

## R5

[Macronix MX25L25635F datasheet rev. 1.5](https://www.macronix.com/Lists/Datasheet/Attachments/8666/MX25L25635F%2C%203V%2C%20256Mb%2C%20v1.5.pdf)
— candidate 3 V 256 Mbit NOR and SOP16 pinout; not SKU proof.

[Macronix high-density flash addressing note (AN0209)](https://www.macronix.com/Lists/ApplicationNote/Attachments/1893/AN0209%20-%20High%20density_Serial_Flash_Addressing.pdf).

## R6

[Taixin programming and troubleshooting FAQ](https://taixin-semi.com/en/docs/wi-fi-soc/latest/TXW%20%E7%83%A7%E5%BD%95%E6%96%B9%E6%B3%95%E5%8F%8A%E7%83%A7%E5%BD%95%E5%BC%82%E5%B8%B8%E6%8E%92%E6%9F%A5%E6%96%B9%E6%B3%95?navigation=1&series=txw81x)
— TX-CLINK and TXLink-Lite wiring, pin mux and flash setup.

## R7

[Taixin TXW81x SDK quick-start manual](https://taixin-semi.com/en/docs/txw81x/latest/TXW81x%20SDK%E5%BF%AB%E9%80%9F%E5%85%A5%E9%97%A8%E6%89%8B%E5%86%8C?navigation=1&series=txw81x)
— debugger setup, flash tools and peripherals.

## R8

[TXW817 CK-Link read/write experiment](https://www.elektroda.com/rtvforum/topic4123724.html)
— search extracts only; its text and example disagree on pin order.

## R9

[Independent Linux C-SKY toolchain/debugger notes](https://github.com/cjacker/opensource-toolchain-w80x-air101-air103)
— T-Head Debug Server and GDB on similar cores. Not a board match claim.

## R10

[Taixin XuanTie C-SKY toolchain repository](https://github.com/Taixin-Semiconductor/XuanTie-CSKY-Toolchains)
— compiler package cited by R2.

## R11

[8002D example manufacturer specification](https://en.chipsourcetek.com/Audio-Chip/2199.html)
— bridge-output audio amp; the console amp's actual maker is unknown.

## R12

[GNU binutils C-SKY opcode definitions](https://sourceware.org/git/?p=binutils-gdb.git;a=blob;f=opcodes/csky-opc.h;hb=HEAD)
— instruction table for checking leading bytes by hand.

## R13

[NonPIayerCharacter/OpenTXW81X](https://github.com/NonPIayerCharacter/OpenTXW81X/tree/05bd1742cd07e6d91f1276ca87baae374e156798)
— public TXW81x tree (commit `05bd1742`). Read its headers and
kernel source; no code imported.

## R14

[TXW81x Hardware Design Guide — Schematic](https://docs.txw.ac/docs/txw81x/hardware-design-guide/schematic/)
— TXW818-C08L minimum system, power rails and flash pins (read 2026-12-27).

## R15

[c-sky/csky-doc](https://github.com/c-sky/csky-doc/tree/9f7121f7d40970ba5cc0f15716da033db2bb9d07)
(commit `9f7121f7`, 2021-11-04) — official
[C-SKY V2 ISA guide](https://github.com/c-sky/csky-doc/blob/9f7121f7d40970ba5cc0f15716da033db2bb9d07/CSKY%20Architecture%20user_guide.pdf)
and
[ABI v2 manual](https://github.com/c-sky/csky-doc/blob/9f7121f7d40970ba5cc0f15716da033db2bb9d07/C-SKY_V2_CPU_Applications_Binary_Interface_Standards_Manual.pdf).

## R16

[T-Head XuanTie E803](https://www.xrvm.com/product/xuantie/E803) — official
E803/CK803 core overview (read 2026-12-27).

## R17

[tomek10861/bl903-homebrew](https://github.com/tomek10861/bl903-homebrew/tree/bf7d563)
(commit `bf7d563`, 2026-12-23) — GPL-3.0 SDK, emulator and demos for the same
board marking. Read for facts only. One stock app matches ours by SHA-256;
the flash images differ.

## R18

[GalaxyCore GC9307 datasheet](https://www.buydisplay.com/download/ic/GC9307.pdf)
(read 2026-12-27, SHA-256
`d66bcbdd8c4e0442ebf2bda09fa5ca9b954e3211c5455c3a53836d82c61877b3`).
Covers panel ID, status bits and commands of our likely LCD controller.

## R19

[cjacker/cklink-lite-fw-convertor](https://github.com/cjacker/cklink-lite-fw-convertor/tree/d4c5137300a03f2367e83b2f57e8ec991c063684)
(commit `d4c5137`, 2023-03-02) — Blue Pill CK-Link firmware and pin map.

## R20

[DIGIALLL/txw81x-jtag2-esp32c3](https://github.com/DIGIALLL/txw81x-jtag2-esp32c3/tree/5d2c8b626a812281f13e1978de16dcb2a94d77a2)
(commit `5d2c8b6`, 2026-11-10) — MIT JTAG2 programmer. On one TXW817 board,
`PA10` is clock and `PA9` is data.

## R21

[T-Head Debugger Server user guide V4.18](https://whycan.com/files/members/14484/T-Head+Debugger+Server+User+Guide.pdf)
(read 2026-12-27, SHA-256
`c45fd650f4fc1cd792202d3392a0b19d5434d68e99167676550ea014b090adf1`).

## R22

[Taixin-Semiconductor/TXW82x_FPV `fwinfo.h`](https://github.com/Taixin-Semiconductor/TXW82x_FPV/blob/5cd447a898a7254767e5ee3eba83919359d40342/sdk/include/lib/ota/fwinfo.h)
(commit `5cd447a`, 2026-12-24, Apache-2.0) — official SPI boot header layout.

## R23

[atc1441/TXW818_WalkieTalkie_Doom](https://github.com/atc1441/TXW818_WalkieTalkie_Doom/tree/3df4ed9938379f5cd633dc2ec46dff9146b0d54c)
(commit `3df4ed9`, 2026-06-29) — TXW818 project, plain boot image.
