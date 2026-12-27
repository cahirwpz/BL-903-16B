#ifndef BL903_PANEL_H
#define BL903_PANEL_H

#include <stdint.h>

/* Wake the LCD panel if the menu did not leave it running. Call after
 * hoco_init(), which sets up the display pins and bus.
 *
 * A running or unrecognised panel is left alone: the menu's own setup includes
 * colour tuning that a reset would lose. */
void bl903_panel_ensure_awake(uint16_t board_id);

#endif /* BL903_PANEL_H */
