# SoC and reference-design delta

High-level hardware comparison against Taixin's public TXW818 minimum system
[R4], [R14]. Retail PCB design is third-party IP: we keep no photos,
layouts, schematics or trace maps.

## Candidate SoC

Stock apps use C-SKY ABI v2, SDK `hgSDK-v2.5.2.7-27685` and load base
`0x38000000` [R2]. That favours TXW818 QFN68 (CK803 ≤ 240 MHz, 272 KiB
SRAM, 4–8 MiB PSRAM [R3], [R4]). Exact SKU and silicon ID are still
unmeasured.

See [cpu](cpu.md) for CK803S pipeline/cache notes and
[peripherals](peripherals.md) for 2D, DMA and audio blocks. Verify TXW818
datasheet rails on your board [R14]. Look for ~3.3 V (`VCC`), ~1.8 V
(`VCC18`, pin 42) and ~1.1 V (`VDD`, pin 39).

## Reference design vs. console

**Table 1.** Functional delta from TXW818 minimum system ([R4], [R14]) to console

| Subsystem | TXW818 reference ([R4], [R14]) | Console delta |
| --- | --- | --- |
| Core power | `BOUT` (pin 38) + 4.7 µH buck inductor | Internal LDO bypass; 3.3 V regulator from 4× AAA |
| SPI flash | QSPI on `PB0..PB5` (pins 19–24) | Present: 32 MiB 3 V Macronix SOP16 NOR ([flash](flash.md)) |
| Clocks | Main crystal + optional 32.768 kHz RTC | Single main crystal (unmeasured); no 32 kHz RTC |
| Display / I/O | DVP camera (`PC0..5`, `PB6..15`) + GPIOs | 320 × 240 2.8" LCD bus + backlight; `PA` and `PC` buttons |
| Audio | `DACOUT` (pin 58) + analog mic (`MICP`) | `DACOUT` → `8002D` mono amp [R11] + volume wheel; no mic |
| Debug | JTAG2 (`PA10`/`PA9`, pins 47–48) + `PA8` | No populated header; pads unverified |
| Expansion | USB 2.0 (`PC6`/`PC7`), `SDHOST`, Wi-Fi (`ANT`) | All omitted (no USB port, SD slot or RF antenna) |

## Enabling extra SoC features

All pin numbers below come from the public TXW818 QFN68 datasheet [R4],
[R6], [R14]. Confirm every pin is unused with an unpowered meter before
soldering.

**Table 2.** Hardware and software steps to enable omitted TXW818 features

| Feature | Public TXW818 pins | What is needed |
| --- | --- | --- |
| **JTAG2** | `PA10` (47, `TCK`), `PA9` (48, `TMS`), `GND`, `VREF` | Trace pins 47–48 to free pads; attach CK-Link read-only ([debug](debug.md)) |
| **USB 2.0 HS** | `PC6/HSDP` (33), `PC7/HSDM` (34), `GND` | Loader uses `PC6`/`PC7` as buttons (no USB stack); check pins first |
| **SD card** | `PA2..PA7` (4-bit `SDHOST` [boot](boot.md#sd-card-boot)) + 3.3 V | Check `PA2..PA7` are free; loader already mounts `0:/` |
| **2.4 GHz Wi-Fi** | `ANT` (68), `VCCPA`/`RF` (1–2), `VDD15O/L/R` (65–67) | Add 50 Ω match + antenna, check RF caps/crystal and load Wi-Fi stack |

[R2]: references.md#r2
[R3]: references.md#r3
[R4]: references.md#r4
[R6]: references.md#r6
[R11]: references.md#r11
[R13]: references.md#r13
[R14]: references.md#r14
