#ifndef CORE_H
#define CORE_H

#include <stdint.h>
#include <stddef.h>

#include "pal.h"

/* ---- геометрия ---- */
#define FB_W 320
#define FB_H 200
#define TILE 16
#define GRID_W 20   /* 320 / 16 */
#define GRID_H 11   /* 176 / 16, нижние 24 px — полоса HUD */
#define HUD_Y  (GRID_H * TILE)

/* ---- тайлы ---- */
enum tile {
    T_EMPTY = 0,
    T_DIRT,
    T_WALL,
    T_BOULDER,
    T_DIAMOND,
    T_AMOEBA,
    T_FIREFLY,
    T_BUTTERFLY,
    T_EXIT_CLOSED,
    T_EXIT_OPEN,
    T_PLAYER,
    T_COUNT
};

/* ---- кадровый буфер ---- */
extern uint8_t g_fb[FB_W * FB_H];

void fb_clear(uint8_t color);
void fb_pixel(int x, int y, uint8_t color);
void fb_rect(int x, int y, int w, int h, uint8_t color);
void fb_blit_tile(int tile, int px, int py);
void fb_blit_sprite(const uint8_t *atlas, int atlas_w, int tile_index,
                    int px, int py);
void fb_text(int x, int y, const char *s, uint8_t color);
int  fb_text_width(const char *s);

/* ---- утилиты ---- */
uint32_t crc32_buf(const uint8_t *data, size_t len);
uint32_t rng_next(void);
void     rng_seed(uint32_t s);

/* ---- уровень ---- */
struct level {
    int w, h;
    uint8_t tiles[GRID_H][GRID_W];
    int diamonds_needed;
    int diamonds;
    int time_left;
    int px, py;          /* старт игрока */
    int has_exit;
    int exit_x, exit_y;
};

/* Разбор текста уровня. 0 — успех, -1 — ошибка. */
int level_parse(struct level *lv, const char *text, size_t len);

#endif /* CORE_H */
