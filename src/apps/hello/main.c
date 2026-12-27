/* Portable SDL2 "Hello World" for TXW818 (bare-metal shim) and desktop SDL2. */

#include <stdint.h>
#include <SDL2/SDL.h>

#include "base7mono8x8.h"

#define SCREEN_W 320
#define SCREEN_H 240
#define HOST_SCALE 3

static uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((uint16_t)(r & 0xF8u) << 8) |
                      ((uint16_t)(g & 0xFCu) << 3) |
                      ((uint16_t)b >> 3));
}

static void draw_glyph(uint16_t *fb, int pitch_px, int x, int y, int scale,
                       char c, uint16_t fg, uint16_t shadow) {
    unsigned code = (unsigned)(uint8_t)c;
    if (code < BASE7MONO8X8_FIRST_CHAR ||
        code >= BASE7MONO8X8_FIRST_CHAR + BASE7MONO8X8_COUNT) {
        return;
    }
    const uint16_t *rows = base7mono8x8_glyphs[code - BASE7MONO8X8_FIRST_CHAR];
    for (int ry = 0; ry < BASE7MONO8X8_TILE_H; ++ry) {
        uint16_t bits = rows[ry];
        for (int rx = 0; rx < BASE7MONO8X8_TILE_W; ++rx) {
            unsigned idx = (bits >> (14 - 2 * rx)) & 3u;
            if (idx == 0) continue;
            uint16_t color = (idx == 1u) ? shadow : fg;
            for (int sy = 0; sy < scale; ++sy) {
                int py = y + ry * scale + sy;
                if (py < 0 || py >= SCREEN_H) continue;
                for (int sx = 0; sx < scale; ++sx) {
                    int px = x + rx * scale + sx;
                    if (px >= 0 && px < SCREEN_W) {
                        fb[py * pitch_px + px] = color;
                    }
                }
            }
        }
    }
}

static void draw_text(uint16_t *fb, int pitch_px, int x, int y, int scale,
                      const char *s, uint16_t fg, uint16_t shadow) {
    for (int i = 0; s[i] != '\0'; ++i) {
        draw_glyph(fb, pitch_px, x + i * BASE7MONO8X8_TILE_W * scale,
                   y, scale, s[i], fg, shadow);
    }
}

static void render_backdrop(uint16_t *fb, int pitch_px) {
    static const uint16_t bars[8] = {
        0x1082u, 0x039Eu, 0x07E0u, 0xFFE0u,
        0xFC00u, 0xF81Fu, 0x07FFu, 0xFFFFu
    };
    for (int y = 0; y < SCREEN_H; ++y) {
        uint16_t bg = (y < 24 || y >= SCREEN_H - 24)
            ? rgb565(20, 28, 48)
            : rgb565(12, 16, 28);
        for (int x = 0; x < SCREEN_W; ++x) {
            fb[y * pitch_px + x] = bg;
        }
    }
    for (int i = 0; i < 8; ++i) {
        int x0 = 16 + i * 36;
        for (int y = 160; y < 192; ++y) {
            for (int x = x0; x < x0 + 32; ++x) {
                fb[y * pitch_px + x] = bars[i];
            }
        }
    }
    uint16_t shadow = rgb565(0, 0, 0);
    draw_text(fb, pitch_px, 16, 36, 3, "HELLO WORLD!", rgb565(255, 255, 255), shadow);
    draw_text(fb, pitch_px, 40, 76, 2, "BL-903-16B SDL2", rgb565(120, 220, 255), shadow);
    draw_text(fb, pitch_px, 72, 224, 1, "D-Pad: move   A: color", rgb565(200, 210, 230), shadow);
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        return 1;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

    SDL_Window *win = SDL_CreateWindow("BL-903-16B Hello",
                                       SDL_WINDOWPOS_CENTERED,
                                       SDL_WINDOWPOS_CENTERED,
                                       SCREEN_W * HOST_SCALE,
                                       SCREEN_H * HOST_SCALE,
                                       SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!win) {
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) {
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(ren, SCREEN_W, SCREEN_H);
    SDL_RenderSetIntegerScale(ren, SDL_TRUE);

    SDL_Texture *backdrop = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565,
                                              SDL_TEXTUREACCESS_STREAMING,
                                              SCREEN_W, SCREEN_H);
    if (!backdrop) {
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    void *pixels = NULL;
    int pitch = 0;
    if (SDL_LockTexture(backdrop, NULL, &pixels, &pitch) == 0) {
        render_backdrop((uint16_t *)pixels, pitch / 2);
        SDL_UnlockTexture(backdrop);
    }

    static const uint8_t palette[4][3] = {
        { 255, 210,  40 },
        {  80, 240, 120 },
        {  80, 180, 255 },
        { 255,  96, 160 }
    };
    int box_x = (SCREEN_W - 24) / 2;
    int box_y = 120;
    int color_idx = 0;
    int running = 1;

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = 0;
            } else if (ev.type == SDL_KEYDOWN) {
                switch (ev.key.keysym.sym) {
                case SDLK_ESCAPE:
                    running = 0;
                    break;
                case SDLK_LEFT:
                    box_x -= 8;
                    break;
                case SDLK_RIGHT:
                    box_x += 8;
                    break;
                case SDLK_UP:
                    box_y -= 8;
                    break;
                case SDLK_DOWN:
                    box_y += 8;
                    break;
                case SDLK_z:
                case SDLK_SPACE:
                case SDLK_RETURN:
                    color_idx = (color_idx + 1) & 3;
                    break;
                default:
                    break;
                }
            }
        }

        if (box_x < 4) box_x = 4;
        if (box_x > SCREEN_W - 28) box_x = SCREEN_W - 28;
        if (box_y < 4) box_y = 4;
        if (box_y > SCREEN_H - 28) box_y = SCREEN_H - 28;

        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, backdrop, NULL, NULL);

        SDL_Rect box = { box_x, box_y, 24, 24 };
        SDL_SetRenderDrawColor(ren, palette[color_idx][0],
                               palette[color_idx][1],
                               palette[color_idx][2], 255);
        SDL_RenderFillRect(ren, &box);
        SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
        SDL_RenderDrawRect(ren, &box);

        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    SDL_DestroyTexture(backdrop);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
