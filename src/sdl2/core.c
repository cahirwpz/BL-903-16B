/* Bare-metal SDL2-subset shim over third_party/hoco-public (<hoco.h>):
 * startup, errors, time and miscellany.
 * Freestanding C99, zero malloc, zero floating-point math.
 */

#include "internal.h"

#include "board.h"
#include "hoco.h"
#include "SDL2/SDL.h"

int sdl2_initialized;
static const char *g_error = "";
static int g_cursor_visible = 1;

void sdl2_set_error(const char *msg) {
    g_error = msg ? msg : "";
}

#if defined(__CSKY__)
/* GCC may emit calls to memcpy/memset for struct copies under -nostdlib. */
void *memcpy(void *dst, const void *src, size_t n) {
    copy_bytes(dst, src, n);
    return dst;
}

void *memset(void *dst, int c, size_t n) {
    uint8_t *p = (uint8_t *)dst;
    while (n--) *p++ = (uint8_t)c;
    return dst;
}
#endif

int SDL_Init(Uint32 flags) {
    (void)flags;
    if (sdl2_initialized) {
        sdl2_set_error("");
        return 0;
    }
    int rc = bl903_board_init();
    if (rc != 0) {
        sdl2_set_error(rc == BL903_ERR_BOARD ? "unsupported board"
                       : rc == BL903_ERR_NO_RECORD ? "no board ID from loader"
                       : "hoco_init failed");
        return -1;
    }
    sdl2_video_init();
    sdl2_events_init();
    sdl2_audio_init();
    sdl2_initialized = 1;
    sdl2_set_error("");
    return 0;
}

void SDL_Quit(void) {
    sdl2_audio_quit();
    sdl2_video_quit();
    sdl2_initialized = 0;
}

const char *SDL_GetError(void) {
    return g_error;
}

SDL_bool SDL_SetHint(const char *name, const char *value) {
    (void)name;
    (void)value;
    return SDL_TRUE;
}

int SDL_ShowCursor(int toggle) {
    if (toggle == SDL_DISABLE) g_cursor_visible = 0;
    else if (toggle == SDL_ENABLE) g_cursor_visible = 1;
    return g_cursor_visible;
}

Uint32 SDL_GetTicks(void) {
    return sdl2_initialized ? hoco_ticks_ms() : 0u;
}

void SDL_Delay(Uint32 ms) {
    if (sdl2_initialized) hoco_sleep_ms(ms);
}
