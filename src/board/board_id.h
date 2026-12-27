#ifndef BL903_BOARD_ID_H
#define BL903_BOARD_ID_H

#include <stdint.h>

#include "board.h"

/* Stock apps send these IDs to separate display and input setup code. Every
 * other ID takes the default path, which HOCO's Q47 drivers follow.
 * See docs/board-id.md. */
static inline int bl903_id_is_default_path(uint32_t id) {
    switch (id) {
    case 0xac56u:
    case 0xad98u:
    case 0xbc34u:
    case 0xca13u:
    case 0xca14u:
        return 0;
    default:
        return 1;
    }
}

/* Present default-path IDs to the SDK as the one ID it accepts. */
static inline uint32_t bl903_sdk_id_word(uint32_t word) {
    if (!bl903_id_is_default_path(word & 0xffffu)) return word;
    return (word & 0xffff0000u) | BL903_ID_Q47;
}

#endif /* BL903_BOARD_ID_H */
