/* LCD panel detection and wake-up over the LCDC's 8080 bus.
 * Uses standard MIPI DCS commands only. Evidence: docs/startup.md.
 */

#include "panel.h"

#include <stddef.h>

#include "board_io.h"
#include "hoco.h"

#define LCD_IFCON 0x40007004u
#define LCD_BAUD 0x40007008u
#define LCD_CMD 0x4000700cu
#define LCD_LEN 0x40007014u
#define LCD_IFSTA 0x40007018u

#define IFCON_CS (1u << 17)    /* high: deselected */
#define IFCON_DC (1u << 18)    /* high: parameter, low: command */
#define IFCON_WRITE (1u << 19) /* high: write, low: read */
#define IFSTA_BUSY (1u << 17)
#define IFSTA_VALID (1u << 18)
#define POLL_LIMIT 100000u

#define GPIOC_ODAT 0x40020c24u
#define PANEL_RESET (1u << 11) /* PC11, active low */

enum {
    DCS_READ_ID = 0x04,
    DCS_READ_STATUS = 0x09,
    DCS_SLEEP_OUT = 0x11,
    DCS_INVERT_ON = 0x21,
    DCS_DISPLAY_ON = 0x29,
    DCS_SET_COLUMNS = 0x2a,
    DCS_SET_ROWS = 0x2b,
    DCS_ADDRESS_MODE = 0x36,
    DCS_PIXEL_FORMAT = 0x3a
};

/* Bits of the 32-bit DCS_READ_STATUS reply. GC9307 does not document the
 * shorter power mode read (0x0a). */
#define STATUS_SLEEP_OUT (1u << 17)
#define STATUS_DISPLAY_ON (1u << 10)
#define STATUS_AWAKE (STATUS_SLEEP_OUT | STATUS_DISPLAY_ON)

struct panel_setup {
    uint8_t address_mode;
    uint8_t invert;
};

/* Orientation and inversion that stock apps select per panel and board. */
static int find_setup(uint32_t panel_id, uint16_t board_id, struct panel_setup *setup) {
    setup->invert = 0;
    switch (panel_id) {
    case 0x009206u:
    case 0x009306u: /* GC9306 */
        setup->address_mode = (board_id == 0xac57u || board_id == 0xad97u) ? 0xe8u : 0x28u;
        return 1;
    case 0x009307u: /* GC9307: stock apps do not know this ID and go by board */
        setup->address_mode =
            (board_id == 0xad97u || board_id == 0xad9bu || board_id == 0xad9cu) ? 0xe8u : 0x28u;
        return 1;
    case 0x009309u: /* GC9309 */
        setup->address_mode = 0x28u;
        setup->invert = board_id != 0xad84u;
        return 1;
    case 0x303001u:
    case 0x303030u:
        setup->address_mode = board_id == 0xad9bu ? 0xe8u : 0x60u;
        return 1;
    case 0x3e81f5u:
    case 0x858552u: /* ST7789V */
        setup->address_mode = 0xa0u;
        setup->invert = 1;
        return 1;
    default:
        return 0;
    }
}

static int wait_status(uint32_t mask, uint32_t wanted) {
    for (uint32_t i = 0; i < POLL_LIMIT; ++i) {
        if ((BOARD_READ(LCD_IFSTA) & mask) == wanted) return 1;
    }
    return 0;
}

static void change_ifcon(uint32_t clear, uint32_t set) {
    BOARD_WRITE(LCD_IFCON, (BOARD_READ(LCD_IFCON) & ~clear) | set);
}

static int panel_read(uint8_t command, uint8_t *data, uint32_t count) {
    uint32_t ifcon = BOARD_READ(LCD_IFCON);
    uint32_t length = BOARD_READ(LCD_LEN);
    uint32_t baud = BOARD_READ(LCD_BAUD);
    int ok = 1;

    BOARD_WRITE(LCD_BAUD, baud | 1u); /* the vendor driver reads at odd dividers */
    BOARD_WRITE(LCD_LEN, count - 1u);
    change_ifcon(IFCON_CS, 0);
    change_ifcon(IFCON_DC, 0);
    change_ifcon(IFCON_WRITE, 0);
    BOARD_WRITE(LCD_CMD, command);
    for (uint32_t i = 0; ok && i < count; ++i) {
        ok = wait_status(IFSTA_VALID, IFSTA_VALID);
        if (ok) data[i] = (uint8_t)BOARD_READ(LCD_CMD);
    }
    change_ifcon(0, IFCON_CS);

    BOARD_WRITE(LCD_LEN, length);
    BOARD_WRITE(LCD_BAUD, baud);
    BOARD_WRITE(LCD_IFCON, ifcon);
    return ok;
}

static void panel_write(uint8_t command, const uint8_t *data, uint32_t count) {
    for (uint32_t i = 0; i <= count; ++i) {
        change_ifcon(IFCON_CS, 0);
        change_ifcon(IFCON_DC, i ? IFCON_DC : 0);
        change_ifcon(0, IFCON_WRITE);
        BOARD_WRITE(LCD_CMD, i ? data[i - 1u] : command);
        (void)wait_status(IFSTA_BUSY, 0);
        change_ifcon(0, IFCON_CS);
    }
}

static void set_reset_pin(int high) {
    uint32_t value = BOARD_READ(GPIOC_ODAT) & ~PANEL_RESET;
    BOARD_WRITE(SYS_KEY, SYS_UNLOCK);
    BOARD_WRITE(GPIOC_ODAT, high ? value | PANEL_RESET : value);
    BOARD_WRITE(SYS_KEY, ~SYS_UNLOCK);
}

static void reset_and_wake(const struct panel_setup *setup) {
    static const uint8_t rgb565 = 0x55u;
    static const uint8_t columns[4] = { 0, 0, (HOCO_WIDTH - 1) >> 8, (HOCO_WIDTH - 1) & 0xff };
    static const uint8_t rows[4] = { 0, 0, (HOCO_HEIGHT - 1) >> 8, (HOCO_HEIGHT - 1) & 0xff };

    set_reset_pin(0);
    hoco_sleep_ms(100);
    set_reset_pin(1);
    hoco_sleep_ms(120);

    panel_write(DCS_ADDRESS_MODE, &setup->address_mode, 1);
    panel_write(DCS_PIXEL_FORMAT, &rgb565, 1);
    if (setup->invert) panel_write(DCS_INVERT_ON, NULL, 0);
    panel_write(DCS_SET_COLUMNS, columns, 4);
    panel_write(DCS_SET_ROWS, rows, 4);
    panel_write(DCS_SLEEP_OUT, NULL, 0);
    hoco_sleep_ms(120);
    panel_write(DCS_DISPLAY_ON, NULL, 0);
    hoco_sleep_ms(20);
}

void bl903_panel_ensure_awake(uint16_t board_id) {
    uint8_t id[4]; /* the first byte of a DCS read is a dummy */
    uint8_t reply[5];
    struct panel_setup setup;

    /* hoco_init() may have only just released the reset pin. */
    hoco_sleep_ms(120);
    if (!panel_read(DCS_READ_ID, id, 4)) return;
    uint32_t panel_id = (uint32_t)id[1] << 16 | (uint32_t)id[2] << 8 | id[3];
    if (!find_setup(panel_id, board_id, &setup)) return;
    if (!panel_read(DCS_READ_STATUS, reply, 5)) return;
    uint32_t status = (uint32_t)reply[1] << 24 | (uint32_t)reply[2] << 16 |
                      (uint32_t)reply[3] << 8 | reply[4];
    if ((status & STATUS_AWAKE) == STATUS_AWAKE) return;
    reset_and_wake(&setup);
}
