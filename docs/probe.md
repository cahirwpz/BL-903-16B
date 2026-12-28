# CK-Link probe on a Blue Pill

How to turn an STM32F103 "Blue Pill" into a CK-Link Lite and attach to the
console. We have run only DebugServer; the probe and the attach are
**untested**. Check the pins in [debug](debug.md#probing-your-unit) first.

## Flash the Blue Pill

Use the ready-made firmware 2.36 from [R19]:

```sh
curl -LO https://raw.githubusercontent.com/cjacker/cklink-lite-fw-convertor/d4c5137300a03f2367e83b2f57e8ec991c063684/cklink_lite-2.36_for-stm32f103.hex
echo "da320873fa4d18f569044f83c74061ba0c32002148d440988e7a8a660ec77db3  cklink_lite-2.36_for-stm32f103.hex" | sha256sum -c
st-flash --format ihex write cklink_lite-2.36_for-stm32f103.hex
```

`st-flash` needs an ST-Link and comes from `stlink-tools`. With a 3.3 V serial
adapter, use `stm32flash` and the BOOT0 jumper instead.

## Install the software

```sh
source ./activate
make -s -f setup/Makefile debugserver
```

This installs DebugServer 5.16.7, which is closed source. It bundles the
original of the firmware above. Decline any probe upgrade: this build has no
CK-Link bootloader to recover with.

Allow USB access once, then replug the probe:

```sh
echo 'SUBSYSTEM=="usb", ATTR{idVendor}=="32bf", ATTR{idProduct}=="b210", MODE="0660", GROUP="plugdev", TAG+="uaccess"' |
  sudo tee /etc/udev/rules.d/70-cklink.rules
sudo udevadm control --reload
```

`lsusb -d 32bf:b210` should now list it.

## Wire it

**Table 1.** Blue Pill to console ([R6], [R19], [R20]; 2026-12-27)

| Blue Pill | Console | Note |
| --- | --- | --- |
| `A1` (TCK) | `PA10` | Through about 330 Ω |
| `A5` (TMS) | `PA9` | Through about 330 Ω |
| `GND` | `GND` | Connect first |
| `3V3` | Leave open | Supply output; it would fight the batteries |

The resistors limit current when both ends drive a line. Leave the other probe
pins open and power the console from its batteries.

## Attach

Start the server without the console first. It should name the probe and then
find no target ([R21] lists the options):

```sh
csky-debugserver -setclk 120k -setcdi 2 -port 1025
```

Then connect the console and start the server right after power-on. Firmware
soon [takes over the JTAG pins](debug.md#shared-pins), so this may take several
tries.

[One TXW817 camera](https://www.elektroda.com/news/news4124009.html) uses
`PA10` for an LED too. It reportedly needs the same early catch (search
extract, 2026-12-27). If ours never attaches, swap the two signal wires.

In a second shell, run `csky-elfabiv2-gdb`:

```text
target remote localhost:1025
hbreak *0x38000a68
continue
x/1wx 0x20043800
x/1hx 0x20043804
```

The breakpoint is the [entry point](runtime.md) that all stock apps share. The
first word should be `0x44465041`; only then trust the second value, our
[board ID](board-id.md).

Never use `load`, erase or program commands on flash addresses. If the console
resets while halted, suspect the watchdog.

## Run an app from RAM

```sh
bl903 upload hello        # run it
bl903 upload --gdb hello  # stop at main() in GDB
```

Switch the console off and on when asked. The command builds the app, starts the
server and retries until the console answers. It then loads the app over the
menu in PSRAM and starts it.

This writes no flash. A power cycle brings the menu back.

[ram-run.gdb](../tools/ram-run.gdb) holds the GDB steps. We tested all this only
against a simulated server.

### Raise the clock

Uploads start at a safe 120 kHz. Once that works, try 500, 1000 and 2000:

```sh
bl903 upload --clock 1000 hello  # kHz, 100 to 24000
```

GDB prints the transfer rate. The command then reads the app back from RAM. If
it differs, the app does not start; use a lower clock.

### Debug builds

Uploads use a debug build. The normal one turns `PA9` and `PA10` into buttons,
which may cut the probe off. SELECT and X do nothing in debug builds.

[R6]: references.md#r6
[R19]: references.md#r19
[R20]: references.md#r20
[R21]: references.md#r21
