/* Board selection, cache, backlight, watchdog and menu return for BL-903-16B.
 * Evidence and confidence for each step: docs/board-id.md.
 */

#include "board.h"

#include "apfd.h"
#include "board_id.h"
#include "board_io.h"
#include "hoco.h"
#include "panel.h"

#define WDT_KEY 0x40015004u
#define WDT_FEED 0xaaaau

#define CLK_CON3 0x40020050u
#define CLK_CACHE (1u << 25)

#define CACHE_CER 0xe000f000u
#define CACHE_CIR 0xe000f004u
#define CACHE_CRCR0 0xe000f008u

#define APFD_BRIGHTNESS_WORD 0x20043954u
#define APFD_MENU_FLAGS_WORD 0x20043968u
#define APFD_LAST_WORD 0x20043bfcu
#define TIMER1_COMPARE 0x4001521cu
#define TIMER1_COMPARE_SHADOW 0x40015224u

/* Stock apps drive this board's backlight PWM the other way round. */
#define ID_INVERTED_BACKLIGHT 0xad94u

void bl903_watchdog_feed(void) {
    BOARD_WRITE(WDT_KEY, WDT_FEED);
}

uint16_t bl903_board_id(void) {
    return (uint16_t)(BOARD_READ(BL903_APFD_ID_ADDR) & 0xffffu);
}

uint16_t bl903_board_button_mask(void) {
    /* HOCO reads PA1 as ON_VOL. Stock apps drive PA1 as an output on many
     * other boards, where it could look like a held button and quit the app. */
    unsigned mask = 0xffffu;
    if (bl903_board_id() != BL903_ID_Q47) mask &= ~(unsigned)HOCO_ON_VOL;
#ifdef BL903_KEEP_JTAG
    /* PA9 and PA10 carry JTAG, which would look like key presses. */
    mask &= ~((unsigned)HOCO_SELECT | (unsigned)HOCO_X);
#endif
    return (uint16_t)mask;
}

/* Same register sequence as q47_cache_configure in the HOCO SDK's startup.S
 * (MIT), which accepts only the Q47 board ID. */
static void enable_psram_cache(void) {
    BOARD_WRITE(SYS_KEY, SYS_UNLOCK);
    BOARD_WRITE(CLK_CON3, BOARD_READ(CLK_CON3) | CLK_CACHE);
    BOARD_WRITE(SYS_KEY, ~SYS_UNLOCK);

    BOARD_SYNC();
    BOARD_WRITE(CACHE_CIR, 5u); /* clean and invalidate */
    BOARD_SYNC();
    BOARD_WRITE(CACHE_CER, BOARD_READ(CACHE_CER) & ~1u);
    BOARD_SYNC();
    BOARD_WRITE(CACHE_CRCR0, 0x3800002du); /* 8 MiB from 0x38000000 */
    for (uint32_t i = 1; i < 4; ++i) BOARD_WRITE(CACHE_CRCR0 + 4u * i, 0u);
    BOARD_WRITE(CACHE_CIR, 1u); /* invalidate */
    BOARD_SYNC();
    BOARD_WRITE(CACHE_CER, 0x15u);
    BOARD_SYNC();
}

static void invert_backlight(void) {
    uint32_t level = (BOARD_READ(APFD_BRIGHTNESS_WORD) >> 8) & 0xffu;
    if (level > 100u) level = 100u;
    BOARD_WRITE(TIMER1_COMPARE, 100u * level);
    BOARD_WRITE(TIMER1_COMPARE_SHADOW, 100u * level);
}

int bl903_board_init(void) {
    bl903_watchdog_feed();
    if (BOARD_READ(BL903_APFD_MAGIC_ADDR) != BL903_APFD_MAGIC) return BL903_ERR_NO_RECORD;

    uint16_t id = bl903_board_id();
    if (!bl903_id_is_default_path(id)) return BL903_ERR_BOARD;

    /* startup.S has already done this for the Q47 ID. */
    if (id != BL903_ID_Q47) enable_psram_cache();

    int rc = hoco_init();
    if (rc != 0) return rc;
    if (id == ID_INVERTED_BACKLIGHT) invert_backlight();
    bl903_panel_ensure_awake(id);
    return 0;
}

/* HOCO SDK startup.S */
void hoco_reset(void) __attribute__((noreturn));

/* Same record changes as a stock app's exit: an empty next-app path selects
 * the menu. HOCO's own exit names an SD card path, which this console lacks. */
void bl903_exit_to_menu(void) {
    if (BOARD_READ(BL903_APFD_MAGIC_ADDR) == BL903_APFD_MAGIC) {
        /* Path bytes +0x7..+0xa, then the menu selection byte +0x168. */
        BOARD_WRITE(BL903_APFD_ID_ADDR, BOARD_READ(BL903_APFD_ID_ADDR) & 0x00ffffffu);
        BOARD_WRITE(BL903_APFD_ID_ADDR + 4u, BOARD_READ(BL903_APFD_ID_ADDR + 4u) & 0xff000000u);
        BOARD_WRITE(APFD_MENU_FLAGS_WORD, BOARD_READ(APFD_MENU_FLAGS_WORD) & 0xffffff00u);

        /* The last byte makes all 1024 bytes sum to zero. */
        uint32_t last = BOARD_READ(APFD_LAST_WORD) & 0x00ffffffu;
        uint32_t sum = 0;
        for (uint32_t a = BL903_APFD_MAGIC_ADDR; a <= APFD_LAST_WORD; a += 4u) {
            uint32_t word = a == APFD_LAST_WORD ? last : BOARD_READ(a);
            sum += (word & 0xffu) + (word >> 8 & 0xffu) + (word >> 16 & 0xffu) + (word >> 24);
        }
        BOARD_WRITE(APFD_LAST_WORD, last | (0u - sum) << 24);
    }
    hoco_reset();
}

#if defined(__CSKY__)
/* The linker's --wrap=main sends startup.S here. */
int __real_main(void);
int __wrap_main(void);
int __wrap_main(void) {
    (void)__real_main();
    bl903_exit_to_menu();
}
#endif
