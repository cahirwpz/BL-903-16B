# Flash a Blue Pill as CK-Link

How to put CK-Link Lite firmware onto an STM32F103 Blue Pill. Use an
ST-Link, a 3.3 V serial adapter, or an RP2040 board as an SWD probe.

Do not use a pre-installed USB bootloader (such as on KAmod BluePill+).
This image must start at `0x08000000` and replace any stock bootloader.

## Get the CK-Link image

Download firmware 2.36 from [R19] outside the repository and check its hash:

```sh
curl -fLO https://raw.githubusercontent.com/cjacker/cklink-lite-fw-convertor/d4c5137300a03f2367e83b2f57e8ec991c063684/cklink_lite-2.36_for-stm32f103.hex
echo "da320873fa4d18f569044f83c74061ba0c32002148d440988e7a8a660ec77db3  cklink_lite-2.36_for-stm32f103.hex" | sha256sum -c
```

## Option A: RP2040 board as SWD probe

An RP2040 board (RP2040-Zero or Pico) can run the official
[Raspberry Pi Debug Probe](https://github.com/raspberrypi/debugprobe/releases/tag/debugprobe-v2.3.1)
(`debugprobe-v2.3.1`).

Hold `BOOTSEL` while plugging the RP2040 in so it mounts as `RPI-RP2`.
Verify the download and copy it to the drive:

```sh
curl -fLO https://github.com/raspberrypi/debugprobe/releases/download/debugprobe-v2.3.1/debugprobe_on_pico.uf2
echo "6649ebba11df46cfa6cfa1faec9706bd21303893cf3f1e40067284bd4e3792d4  debugprobe_on_pico.uf2" | sha256sum -c
cp debugprobe_on_pico.uf2 /run/media/"$USER"/RPI-RP2/
```

The RP2040 reboots as USB `2e8a:000c` (CMSIS-DAP) plus `/dev/ttyACM0`
(**observed** on RP2040-Zero, 2026-12-29).

Wire by silkscreen GPIO labels, not physical pin counts. Power the Blue Pill
from only one source: USB-C **or** `3V3`, never both.

**Table 1.** RP2040 Debug Probe to Blue Pill SWD wiring (`debugprobe-v2.3.1`, **observed** 2026-12-29)

| RP2040 pin | Signal | Blue Pill SWD (`J3`) | Note |
| --- | --- | --- | --- |
| `GND` | Ground | `G` (`GND`) | Connect first |
| `GP2` | `SWCLK` | `C` (`SWCLK`) | Clock |
| `GP3` | `SWDIO` | `D` (`SWDIO`) | Data |
| `3V3` | Power | `V` (`3V3`) | Omit if Blue Pill uses USB |

Install `openocd` on the host and flash over SWD (**observed** on KAmod
BluePill+, 2026-12-29). Put `adapter speed 100` after `stm32f1x.cfg`, whose
1000 kHz default dropped SWD writes over jumper wires:

```sh
openocd \
  -f interface/cmsis-dap.cfg -c "transport select swd" \
  -f target/stm32f1x.cfg -c "adapter speed 100" \
  -c "program cklink_lite-2.36_for-stm32f103.hex verify reset exit"
```

Run with `sudo` if your host lacks USB permission for `2e8a:000c`.

After flashing, disconnect SWD and move on to [probe](probe.md). Later, reuse
the RP2040 (`GP5` RX, `GND`) for [UART0 logs](debug.md#uart-log).

## Option B: ST-Link or serial adapter

With an ST-Link (`stlink-tools`, **untested**):

```sh
st-flash --format ihex write cklink_lite-2.36_for-stm32f103.hex
```

With a 3.3 V serial adapter, hold `BOOT0` high on reset to enter ROM boot.
Then flash over `PA9`/`PA10` with `stm32flash` (**untested**).

[R19]: references.md#r19
