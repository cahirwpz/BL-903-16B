# SoC peripherals for games and demos

Graphics, DMA and audio blocks for programmers porting games or demos.
Specs come from [R4] and `OpenTXW81X` `05bd1742` [R13], checked against
[R2] and 101 `.dfxz` files. None are tested on BL-903-16B silicon yet.

## Programming model

IRQ numbers are in [system](system.md).

Treat this chip as a CPU-rendered framebuffer machine, not a 2D GPU. It has
no sprite blitter, color-keyed blit, per-pixel alpha or rasterizer. It also
lacks a hardware PSG, FM synth or multi-voice mixer.

Render sprites and mix audio on the CK803 CPU ([cpu](cpu.md)). Enable PSRAM
[cache](cpu.md) early. Use the blocks
below for fast copies, smaller buffers and free post-FX.

## Display, 2D and DMA

**Table 1.** TXW81x display and DMA blocks ([R2], [R4], [R13] `05bd1742`, local `.dfxz`)

| Block & base | Candidate capabilities | Local `.dfxz` |
| --- | --- | --- |
| `M2M_DMA` `0x40021200` | 2 ch: `MEMCPY`, 8-bit `MEMSET`, byte-swap; 2D `BLKCPY` registers (`DMA_ISIZE`, `DMA_DLEN`) | Observed (101/101) |
| `LCDC` `0x40007000` | Planar YUV Video + OSD0 (`RGB_256` LUT, `RGB_565`, `RGB_888`), global `ALPHA` | Observed (101/101) |
| `LCDC` FX & rot | 3×3 `CCM`, RGB gamma LUTs, contrast, saturation, OSD RLE, 0/90/180/270° YUV rotate | Observed base |
| `SCALE1..3` `0x40007100`..`7200` | Fractional planar YUV zoom/crop (`256 * src / dst`) | Not seen (0/101) |
| `PRC`/`VPP`/`JPG` `0x40005000`..`5200` | RGB→YUV convert, camera VPP, hardware MJPEG | Not seen (0/101) |

- **Double-buffer in SRAM:** 320 × 240 RGB565 takes 150 KiB. Paletted
  `OSD_RGB_256` uses 75 KiB, fitting two buffers in 272 KiB SRAM with free
  palette cycling.
- **Zero-CPU FX:** Use `LCDC` gamma, contrast, saturation, 3×3 `CCM` or
  global `ALPHA` for fades and overlays.
- **Verify 2D DMA:** `OpenTXW81X` `hg_m2m_dma.c` loops 1D `MEMCPY` per
  line instead of `BLKCPY`. Test single-kick 2D on hardware.
- **OSD color key:** Q47 reserves RGB565 `0xf800` [R2], matching `LCDC`'s
  OSD RLE/key registers.
- **YUV-only scale/rotate:** `SCALE1..3` and `LCDC` rotate expect planar YUV
  (backdrops or FMV, not RGB565 sprites).

## Audio subsystem

**Table 2.** TXW81x audio blocks ([R2], [R4], [R13] `05bd1742`, local `.dfxz`)

| Block & base | Candidate capabilities | Local `.dfxz` |
| --- | --- | --- |
| `AUDAC` `0x40008000` | Mono s16 PCM DMA ring (half/full IRQ); 8–48 kHz; gain, soft mute | Observed (101/101) |
| Audio DSP (`0x40008000`) | `AUEQ` (5-band EQ), `AUFADE` (ramp), `AUALAW` (G.711); `AUADC`/`AUVAD`/`AUHS` | Base only |
| `IIS0/1`/`PDM` `0x400080c0`..`8110` | 8/16/24-bit I2S (8–48 kHz) and PDM mic | Not seen (0/101) |

Mix voices in software into the mono s16 PCM ring. [R13] lists 8, 11.025,
12, 16, 22.05, 24, 32, 44.1 and 48 kHz. Q47 verifies 8 and 16 kHz with
~150 ms startup [R2].

Output drives the mono speaker via the `8002D` amp and volume wheel; see
[hardware](hardware.md). Stock apps on the default path mute with
`PA12` ([startup](startup.md#uart-log-gate)).

## Bring-up checks

- Benchmark PSRAM cache and `M2M_DMA` (1D and single-kick `BLKCPY`).
- Test `OSD_RGB_256` scanout, global `ALPHA`, gamma LUTs and `CCM`.
- Test `AUDAC` above 16 kHz plus hardware `AUALAW` and `AUFADE`.
- Confirm `PA12` speaker mute (active high in `APFD+0x17c/+0x180`) on hardware.

[R2]: references.md#r2
[R4]: references.md#r4
[R13]: references.md#r13
