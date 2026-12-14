#include "core.h"
#include <string.h>

/* Разбор уровня. Формат:
 *   name=...
 *   diamonds=N
 *   time=N
 *   map=
 *   <строки карты>
 *
 * Побайтовое чтение, без структур — одинаково на любом порядке байт.
 */

static int sym_to_tile(char c)
{
    switch (c) {
    case '.': return T_EMPTY;
    case ':': return T_DIRT;
    case '#': return T_WALL;
    case 'O': return T_BOULDER;
    case '*': return T_DIAMOND;
    case 'A': return T_AMOEBA;
    case 'F': return T_FIREFLY;
    case 'B': return T_BUTTERFLY;
    case 'E': return T_EXIT_CLOSED;
    case 'P': return T_PLAYER;
    default:  return -1;
    }
}

/* Простой парсер: читает строку до \n, возвращает указатель на следующую. */
static const char *next_line(const char *p, const char *end,
                             const char **line_end)
{
    const char *q = p;
    while (q < end && *q != '\n' && *q != '\r') q++;
    *line_end = q;
    while (q < end && (*q == '\n' || *q == '\r')) q++;
    return q;
}

static int parse_int(const char *p, const char *e, int *out)
{
    int v = 0, n = 0;
    while (p < e && (*p == ' ' || *p == '\t')) p++;
    while (p < e && *p >= '0' && *p <= '9') {
        v = v * 10 + (*p - '0');
        p++;
        n++;
        if (v > 1000000) return -1;
    }
    if (!n) return -1;
    *out = v;
    return 0;
}

int level_parse(struct level *lv, const char *text, size_t len)
{
    const char *p = text;
    const char *end = text + len;
    int in_map = 0;
    int row = 0;
    int found_player = 0;
    int found_exit = 0;

    if (!lv) return -1;
    memset(lv, 0, sizeof(*lv));
    lv->diamonds_needed = 0;
    lv->time_left = 0;

    while (p < end) {
        const char *le;
        const char *nl = next_line(p, end, &le);
        size_t linelen = (size_t)(le - p);

        if (in_map) {
            int col;
            if (linelen == 0) { p = nl; continue; }
            if (row >= GRID_H) return -1;
            if (linelen > (size_t)GRID_W) return -1;
            for (col = 0; col < (int)linelen; col++) {
                int t = sym_to_tile(p[col]);
                if (t < 0) return -1;
                lv->tiles[row][col] = (uint8_t)t;
                if (t == T_PLAYER) {
                    if (found_player) return -1;
                    found_player = 1;
                    lv->px = col;
                    lv->py = row;
                    lv->tiles[row][col] = T_EMPTY;
                } else if (t == T_EXIT_CLOSED) {
                    if (found_exit) return -1;
                    found_exit = 1;
                    lv->exit_x = col;
                    lv->exit_y = row;
                } else if (t == T_DIAMOND) {
                    lv->diamonds++;
                }
            }
            if (row == 0) lv->w = (int)linelen;
            else if (lv->w != (int)linelen) return -1;
            row++;
        } else {
            if (linelen > 5 && memcmp(p, "name=", 5) == 0) {
                /* имя не нужно ядру */
            } else if (linelen > 9 && memcmp(p, "diamonds=", 9) == 0) {
                if (parse_int(p + 9, le, &lv->diamonds_needed) < 0) return -1;
            } else if (linelen > 5 && memcmp(p, "time=", 5) == 0) {
                if (parse_int(p + 5, le, &lv->time_left) < 0) return -1;
            } else if (linelen >= 4 && memcmp(p, "map=", 4) == 0) {
                in_map = 1;
            }
        }
        p = nl;
    }

    if (!in_map || row == 0) return -1;
    if (!found_player) return -1;
    lv->h = row;
    lv->has_exit = found_exit;

    /* Требуемое число алмазов не может превышать их количество на карте. */
    if (lv->diamonds_needed > lv->diamonds)
        lv->diamonds_needed = lv->diamonds;
    if (lv->time_left <= 0)
        lv->time_left = 150;

    return 0;
}
