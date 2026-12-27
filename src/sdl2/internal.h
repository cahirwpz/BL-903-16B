/* Shared by the shim's own files; apps include only <SDL2/SDL.h>. */
#ifndef BL903_SDL2_INTERNAL_H
#define BL903_SDL2_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

/* Set between SDL_Init() and SDL_Quit(). */
extern int sdl2_initialized;

/* Message for SDL_GetError(); must outlive the call, as literals do. */
void sdl2_set_error(const char *msg);

/* SDL_Init() and SDL_Quit() run these for each part. */
void sdl2_video_init(void);
void sdl2_video_quit(void);
void sdl2_events_init(void);
void sdl2_audio_init(void);
void sdl2_audio_quit(void);

static inline void zero_bytes(void *dst, size_t n) {
    uint8_t *p = (uint8_t *)dst;
    while (n--) *p++ = 0;
}

static inline void copy_bytes(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) *d++ = *s++;
}

#endif /* BL903_SDL2_INTERNAL_H */
