/* game.c — состояние игры и отрисовка. Правил здесь нет: они в Lua. */
#include "core.h"
#include "game.h"
#include "assets.h"

#include <string.h>
#include <stdlib.h>

struct game g_game;

static const char *level_src[3] = { NULL, NULL, NULL };
static unsigned int level_len[3] = { 0, 0, 0 };

static void init_level_table(void)
{
    if (level_src[0]) return;
    level_src[0] = g_level0; level_len[0] = g_level0_len;
    level_src[1] = g_level1; level_len[1] = g_level1_len;
    level_src[2] = g_level2; level_len[2] = g_level2_len;
}

int game_load(int index)
{
    init_level_table();
    if (index < 0 || index >= g_level_count) return -1;

    memset(&g_game, 0, sizeof(g_game));
    if (level_parse(&g_game.lv, level_src[index], level_len[index]) < 0)
        return -1;

    g_game.px = g_game.lv.px;
    g_game.py = g_game.lv.py;
    g_game.status = GS_PLAYING;
    g_game.level_index = index;
    g_game.lives = 3;
    g_game.frozen = 0;
    return 0;
}

void game_reset(void)
{
    game_load(g_game.level_index);
    vm_reset();
}

/* Переход на следующий уровень. Возвращает 1, если уровень сменился. */
int game_next_level(void)
{
    int next = g_game.level_index + 1;

    if (next >= g_level_count) return 0;
    if (game_load(next) < 0) return 0;
    vm_reset();
    return 1;
}

int game_level_count(void)
{
    return g_level_count;
}

/* ---- отрисовка ---- */

/* Печатает целое в буфер, возвращает указатель на конец. */
static char *put_int(char *p, int v)
{
    char tmp[12];
    int j = 0;

    if (v <= 0) { *p++ = '0'; return p; }
    while (v) { tmp[j++] = (char)('0' + v % 10); v /= 10; }
    while (j) *p++ = tmp[--j];
    return p;
}

static void draw_hud(void)
{
    int x;
    char num[16];
    char *p;

    fb_rect(0, HUD_Y, FB_W, FB_H - HUD_Y, 0);
    fb_rect(0, HUD_Y, FB_W, 1, 4);

    /* жизни: маркеры 5x5 */
    for (x = 0; x < g_game.lives; x++)
        fb_rect(5 + x * 8, HUD_Y + 9, 5, 5, 17);

    /* номер уровня */
    fb_text(32, HUD_Y + 8, "LV", 19);
    p = put_int(num, g_game.level_index + 1);
    *p++ = '/';
    p = put_int(p, g_level_count);
    *p = 0;
    fb_text(32 + 3 * 6, HUD_Y + 8, num, 7);

    /* алмазы */
    fb_text(76, HUD_Y + 8, "DIAM", 19);
    p = put_int(num, g_game.collected);
    *p++ = '/';
    p = put_int(p, g_game.lv.diamonds_needed);
    *p = 0;
    fb_text(76 + fb_text_width("DIAM") + 4, HUD_Y + 8, num, 7);

    /* время */
    fb_text(150, HUD_Y + 8, "TIME", 19);
    p = put_int(num, g_game.lv.time_left);
    *p = 0;
    fb_text(150 + fb_text_width("TIME") + 4, HUD_Y + 8, num,
            g_game.lv.time_left < 30 ? 16 : 17);

    /* счёт */
    fb_text(236, HUD_Y + 8, "SCORE", 19);
    p = put_int(num, g_game.score);
    *p = 0;
    fb_text(236 + fb_text_width("SCORE") + 4, HUD_Y + 8, num, 19);
}

static void draw_overlay(void)
{
    int w = 180, h = 46;
    int x = (FB_W - w) / 2;
    int y = (FB_H - h) / 2;
    const char *msg = NULL;

    if (g_game.frozen && g_game.status == GS_PLAYING) {
        msg = "PAUSED";
        w = 120; h = 30;
        x = (FB_W - w) / 2;
        y = (FB_H - h) / 2;
        fb_rect(x, y, w, h, 0);
        fb_rect(x, y, w, 1, 17);
        fb_rect(x, y + h - 1, w, 1, 17);
        fb_rect(x, y, 1, h, 17);
        fb_rect(x + w - 1, y, 1, h, 17);
        fb_text(x + (w - fb_text_width(msg)) / 2, y + 11, msg, 17);
        return;
    }

    switch (g_game.status) {
    case GS_WIN:  msg = "LEVEL COMPLETE"; break;
    case GS_LOSE: msg = "OUT OF TIME"; break;
    case GS_DEAD: msg = "YOU DIED"; break;
    default: return;
    }

    fb_rect(x, y, w, h, 0);
    fb_rect(x, y, w, 1, 17);
    fb_rect(x, y + h - 1, w, 1, 17);
    fb_rect(x, y, 1, h, 17);
    fb_rect(x + w - 1, y, 1, h, 17);

    fb_text(x + (w - fb_text_width(msg)) / 2, y + 8, msg, 17);
    {
        const char *hint;
        if (g_game.status == GS_WIN) {
            hint = (g_game.level_index + 1 < g_level_count)
                 ? "ANY KEY - NEXT LEVEL" : "R - RESTART";
        } else {
            hint = "R - RESTART";
        }
        fb_text(x + (w - fb_text_width(hint)) / 2, y + 24, hint, 19);
    }
}

void game_render(void)
{
    int x, y;

    fb_clear(0);

    for (y = 0; y < g_game.lv.h && y < GRID_H; y++) {
        for (x = 0; x < g_game.lv.w && x < GRID_W; x++) {
            int t = g_game.lv.tiles[y][x];
            fb_blit_tile(t, x * TILE, y * TILE);
        }
    }

    fb_blit_tile(T_PLAYER, g_game.px * TILE, g_game.py * TILE);

    draw_hud();
    draw_overlay();
}
