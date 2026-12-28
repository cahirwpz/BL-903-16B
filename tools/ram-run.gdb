# Load a debug build into RAM in place of the stock menu. Writes no flash.
# `bl903 upload` runs this; see tools/upload.py for the steps around it.
# Afterwards the CPU is halted at the program's first instruction, or in an
# idle loop if the program did not read back correctly.
# Writes sections.log and verdict.gdb to GDB's current directory.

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

# Until the program is verified, park the CPU in SRAM on "br ." (0x0400).
set *(unsigned short *)0x20000000 = 0x0400
set $pc = 0x20000000

# The ELF loads only to PSRAM at 0x38000000. GDB prints the transfer rate.
# `load` also moves the PC to the entry point, so park the CPU again.
load
set $pc = 0x20000000

# compare-sections only warns about a mismatch, so its output must be searched.
set logging file sections.log
set logging overwrite on
set logging on
compare-sections
set logging off
set $verified = 0
shell rm -f verdict.gdb; if grep -q 'matched' sections.log && ! grep -q 'MIS-MATCHED' sections.log; then echo 'set $verified = 1'; fi >verdict.gdb
source verdict.gdb

if $verified
  set $pc = &_start
  echo ram-run: verified\n
else
  echo ram-run: the program did not read back correctly; not started\n
end
