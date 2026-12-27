#ifndef BL903_BOARD_IO_H
#define BL903_BOARD_IO_H

#include <stdint.h>

/* Register access for the board layer; host tests replace these macros. */
#ifndef BOARD_READ
#define BOARD_READ(a) (*(volatile const uint32_t *)(uintptr_t)(a))
#define BOARD_WRITE(a, v) (*(volatile uint32_t *)(uintptr_t)(a) = (v))
#define BOARD_SYNC() __asm__ volatile("sync" ::: "memory")
#endif

/* Write SYS_UNLOCK here before changing clock or GPIO registers. */
#define SYS_KEY 0x40020000u
#define SYS_UNLOCK 0x3fac87e4u

#endif /* BL903_BOARD_IO_H */
