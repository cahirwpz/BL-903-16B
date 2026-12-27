#ifndef BL903_BOARD_H
#define BL903_BOARD_H

#include <stdint.h>

/* Board ID that the unmodified HOCO SDK accepts. */
#define BL903_ID_Q47 0xad9au

enum {
    BL903_ERR_NO_RECORD = -100, /* no APFD record: board ID unknown */
    BL903_ERR_BOARD = -101      /* board needs wiring we do not support */
};

/* Check the board, enable the PSRAM cache, run hoco_init() and wake the panel.
 * Returns 0, a BL903_ERR_* code or a negative hoco_init() error. */
int bl903_board_init(void);

/* Loader-supplied board ID; meaningful only with a valid APFD record. */
uint16_t bl903_board_id(void);

/* HOCO_* button bits whose pins are known to be buttons on this board. */
uint16_t bl903_board_button_mask(void);

/* The SDK feeds the watchdog whenever it reads its timer (see sdk_io.h).
 * Call this from longer computations that make no SDK or SDL call. */
void bl903_watchdog_feed(void);

/* Restart into the stock menu. Apps get this when main() returns. */
void bl903_exit_to_menu(void) __attribute__((noreturn));

#endif /* BL903_BOARD_H */
