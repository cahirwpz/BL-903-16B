#ifndef BL903_SDL2_HOCO_KEYMAP_H
#define BL903_SDL2_HOCO_KEYMAP_H

#include <stdint.h>
#include "SDL.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Optional target-side remap for the 11 HOCO_* button bits (0..10).
 * Default mapping:
 *   HOCO_START  -> SDLK_RETURN
 *   HOCO_SELECT -> SDLK_ESCAPE
 *   HOCO_UP     -> SDLK_UP
 *   HOCO_DOWN   -> SDLK_DOWN
 *   HOCO_LEFT   -> SDLK_LEFT
 *   HOCO_RIGHT  -> SDLK_RIGHT
 *   HOCO_A      -> SDLK_z
 *   HOCO_B      -> SDLK_x
 *   HOCO_X      -> SDLK_a
 *   HOCO_Y      -> SDLK_s
 *   HOCO_ON_VOL -> SDL_QUIT (via quit mask)
 */
void sdl2_hoco_set_button_key(uint16_t hoco_button_bit,
                              SDL_Keycode sym,
                              SDL_Scancode scancode);
void sdl2_hoco_set_quit_mask(uint16_t hoco_button_mask);
void sdl2_hoco_reset_keymap(void);

#ifdef __cplusplus
}
#endif

#endif /* BL903_SDL2_HOCO_KEYMAP_H */
