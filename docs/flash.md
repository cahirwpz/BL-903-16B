# SPI NOR and flash layout

SPI NOR identification, read procedure, raw flash map and FAT16 layout.
See [application format](format.md) for directories, DFXZ and CPU memory.

## SPI NOR identification and read procedure

**Table 1.** Observed SPI NOR parameters on the specimen

| Parameter | Observation |
| --- | --- |
| JEDEC RDID | `C2 20 19` |
| Manufacturer | Macronix (`C2`) |
| Density | 256 Mbit / 32 MiB (`33,554,432` bytes) |
| Package | SOP16 / SOIC16 |
| Supply | ~2.98 V observed (conditions not fully recorded) |
| Candidate | MX25L256xx family; exact SKU unknown |
| Supply pins | Pin 2 VCC, pin 10 GND confirmed |
| Other checks | Pin 11 not tied to VCC; pin 6 not tied to GND |

MX25L25635F [R5] is a candidate pinout: `2=VCC, 7=CS#, 8=SO/IO1, 9=WP#/IO2,
10=GND, 15=SI/IO0, 16=SCLK`. Other pins (like `HOLD#/RESET#/IO3`) vary by
SKU. Confirm pinout, status registers, erase size and addressing before
writing.

The flash was read with a TL866II+, SOIC16 clip and `minipro` 0.7.4. First
reads gave all ones and overcurrent with batteries out and power OFF.
Isolating the flash VCC pin gave the JEDEC ID and a 32 MiB dump.

Bridge the cut with a removable jumper. Never isolate GND alone, remove
batteries first and avoid dual supplies. Check for backfeeding before normal
power-up.

```sh
minipro -a 16
```

Read two full backups and compare with `cmp` and `sha256sum`. The programmer
must support 32 MiB (4-byte) addressing. Write profiles are unvalidated: avoid
`Chip Erase`, keep overcurrent protection on, and preserve the original chip.

## Physical flash map

Offsets are **raw SPI NOR byte addresses** (half-open `[start, end)`), not
CPU addresses.

**Table 2.** Physical flash regions in the 32 MiB SPI NOR

| Start | End | Size | Description |
| --- | --- | --- | --- |
| `0x0000000` | `0x0065000` | 404 KiB | Non-FAT boot (`0x5A69`, `0x18000000`), high entropy |
| `0x0065000` | `0x0066000` | 4 KiB | FAT16 boot sector |
| `0x0066000` | `0x006A000` | 16 KiB | Single FAT (4 logical sectors) |
| `0x006A000` | `0x006E000` | 16 KiB | Root directory (512 entries) |
| `0x006E000` | `0x1FF4000` | ~31.5 MiB | Cluster data area |
| `0x1FF4000` | `0x2000000` | 48 KiB | Tail: `0xFF` except 520 B `syscfg` at `0x1FFE000` |

`boot.bin` starts with `0x5A69` and `0x55AA` at `0x24`, with ~7.99 entropy in
`0x4000..0x64000` (observed; undecoded). The tail holds `0x1234` and SDK
`syscfg` bytes at `0x1FFE000` (strong inference). Keep both intact.

### FAT16 volume

**Table 3.** FAT16 BIOS Parameter Block at offset `0x65000`

| BPB field | Value |
| --- | ---: |
| Volume offset | `0x65000` (413,696) |
| Bytes per sector | 4096 |
| Sectors per cluster | 1 |
| Reserved / FATs / Sec per FAT | 1 / 1 / 4 |
| Root entries | 512 |
| Total sectors | 8079 (`33,091,584` B, `0x1F8F000`) |
| Free clusters | 10 (40 KiB) in examined read |

The image holds 377 files, including 101 valid DFXZ apps (1 menu, 100 games).
Its 16 MiB halves differ, with zero cross-links, length errors or orphans.
Software checks do not replace a second physical read.

Read-only loop mount (untested in this workspace; geometry checked directly):

```sh
sudo mkdir -p /mnt/bl903
sudo mount -o ro,loop,offset=$((0x65000)),sizelimit=$((0x1f8f000)) \
    /path/to/your-own-backup.bin /mnt/bl903
sudo umount /mnt/bl903
```

Extract only the FAT volume outside the repo (still proprietary data):

```sh
dd if=/path/to/your-own-backup.bin of=/path/outside/repo/volume.img \
   bs=4096 skip=101 count=8079 status=progress
```

`tools/flash.py` inspects, lists, unpacks and packs images with no mount or
root rights.

[R5]: references.md#r5
