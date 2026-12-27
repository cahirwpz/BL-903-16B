/* Portable SDL2 "Hello World" for TXW818 (bare-metal shim) and desktop SDL2. */

#include <stdint.h>
#include <SDL2/SDL.h>

#define SCREEN_W 320
#define SCREEN_H 240

typedef struct {
    char ch;
    uint8_t rows[7];
} Glyph5x7;

static const Glyph5x7 k_font[] = {
    { ' ', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
    { '-', { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } },
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
    { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F } },
    { '3', { 0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E } },
    { '6', { 0x0E, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x0E } },
    { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'D', { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E } },
    { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
    { 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
    { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
    { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
    { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11 } },
};

static uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((uint16_t)(r & 0xF8u) << 8) |
                      ((uint16_t)(g & 0xFCu) << 3) |
                      ((uint16_t)b >> 3));
}

static void draw_glyph(uint16_t *fb, int pitch_px, int x, int y, int scale, char c, uint16_t color) {
    const uint8_t *rows = NULL;
    for (unsigned i = 0; i < sizeof(k_font) / sizeof(k_font[0]); ++i) {
        if (k_font[i].ch == c) {
            rows = k_font[i].rows;
            break;
        }
    }
    if (!rows) return;
    for (int ry = 0; ry < 7; ++ry) {
        for (int rx = 0; rx < 5; ++rx) {
            if (!(rows[ry] & (1u << (4 - rx)))) continue;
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

static void draw_text(uint16_t *fb, int pitch_px, int x, int y, int scale, const char *s, uint16_t color) {
    for (int i = 0; s[i] != '\0'; ++i) {
        draw_glyph(fb, pitch_px, x + i * 6 * scale, y, scale, s[i], color);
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
        for (int y = 164; y < 196; ++y) {
            for (int x = x0; x < x0 + 32; ++x) {
                fb[y * pitch_px + x] = bars[i];
            }
        }
    }
    draw_text(fb, pitch_px, 28, 44, 4, "HELLO WORLD", rgb565(255, 255, 255));
    draw_text(fb, pitch_px, 68, 96, 2, "BL-903-16B SDL2", rgb565(120, 220, 255));
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow("BL-903-16B Hello",
                                       SDL_WINDOWPOS_CENTERED,
                                       SDL_WINDOWPOS_CENTERED,
                                       SCREEN_W, SCREEN_H,
                                       SDL_WINDOW_SHOWN);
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
    int box_y = 128;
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
