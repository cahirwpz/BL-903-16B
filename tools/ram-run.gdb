# Load a debug build into RAM in place of the stock menu. Writes no flash.
# `bl903 upload` runs this; see tools/upload.py for the steps around it.
# Afterwards the CPU is halted at the program's first instruction.

set pagination off
target remote localhost:1025

# DebugServer keeps the CPU halted when GDB leaves, unless told otherwise.
# The spelling is DebugServer's.
monitor set detech-resume-target on

# Stop at the entry point that all stock apps share. By then the loader has
# set up PSRAM and the board record.
delete
hbreak *0x38000a68
continue

if $pc != 0x38000a68 || *(unsigned int *)0x20043800 != 0x44465041
  echo ram-run: not at the menu's entry with a valid board record\n
  delete
  detach
  quit 3
end
printf "ram-run: board ID 0x%04x\n", *(unsigned short *)0x20043804

# The address lies inside our program too.
delete

# Feed, then stop the watchdog, or it resets the chip while halted.
set *(unsigned int *)0x40015004 = 0xaaaa
set *(unsigned int *)0x40015004 = 0xdddd

# The ELF loads only to PSRAM at 0x38000000.
load
set $pc = &_start
