#include "core.h"
#include "assets.h"
#include <string.h>

uint8_t g_fb[FB_W * FB_H];

void fb_clear(uint8_t color)
{
    memset(g_fb, color, sizeof(g_fb));
}

void fb_pixel(int x, int y, uint8_t color)
{
    if (x < 0 || y < 0 || x >= FB_W || y >= FB_H) return;
    g_fb[y * FB_W + x] = color;
}

void fb_rect(int x, int y, int w, int h, uint8_t color)
{
    int i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            fb_pixel(x + i, y + j, color);
}

/* Атлас: 16 тайлов в ряд, каждый 8x8. */
void fb_blit_sprite(const uint8_t *atlas, int atlas_w, int tile_index,
                    int px, int py)
{
    int tx = (tile_index % 16) * 8;
    int ty = (tile_index / 16) * 8;
    int y, x;

    for (y = 0; y < 8; y++) {
        int dy = py + y;
        if (dy < 0 || dy >= FB_H) continue;
        for (x = 0; x < 8; x++) {
            int dx = px + x;
            uint8_t c;
            if (dx < 0 || dx >= FB_W) continue;
            c = atlas[(ty + y) * atlas_w + tx + x];
            if (c != 0)                 /* 0 = прозрачный */
                g_fb[dy * FB_W + dx] = c;
        }
    }
}

/* Тайл игры 16x16 = спрайт 8x8 из атласа, увеличенный вдвое. */
void fb_blit_tile(int tile, int px, int py)
{
    int sx = (tile % 16) * 8;
    int sy = (tile / 16) * 8;
    int y, x;

    if (tile < 0 || tile >= g_tiles_count) return;

    for (y = 0; y < 16; y++) {
        int dy = py + y;
        int syy = sy + (y >> 1);
        if (dy < 0 || dy >= FB_H) continue;
        for (x = 0; x < 16; x++) {
            int dx = px + x;
            uint8_t c;
            if (dx < 0 || dx >= FB_W) continue;
            c = g_tiles[syy * g_tiles_w + sx + (x >> 1)];
            g_fb[dy * FB_W + dx] = c;
        }
    }
}

/* Шрифт 5x7, шаг 6 px, глифы в g_font по порядку g_font_order. */
static int font_index(char ch)
{
    const char *p = strchr(g_font_order, ch);
    if (!p) return 0;
    return (int)(p - g_font_order);
}

void fb_text(int x, int y, const char *s, uint8_t color)
{
    for (; *s; s++) {
        int gi = font_index(*s);
        const unsigned char *glyph = g_font + gi * 7;
        int row, bit;
        for (row = 0; row < 7; row++) {
            unsigned char bits = glyph[row];
            for (bit = 0; bit < 5; bit++) {
                if (bits & (1 << (4 - bit)))
                    fb_pixel(x + bit, y + row, color);
            }
        }
        x += 6;
    }
}

int fb_text_width(const char *s)
{
    return (int)strlen(s) * 6;
}
