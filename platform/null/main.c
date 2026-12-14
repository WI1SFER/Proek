/* null-бэкенд: без окна, для отладки логики и проверки CRC. */
#include "pal.h"
#include "core.h"
#include "game.h"
#include "assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int null_init(int w, int h) { (void)w; (void)h; return 0; }
static void null_shutdown(void) {}

static int g_frames = 0;
static uint32_t g_crc = 0;

static void null_present(const uint8_t *fb)
{
    g_crc = crc32_buf(fb, FB_W * FB_H);
    g_frames++;
}

static int null_poll(int *out, int max) { (void)out; (void)max; return 0; }
static int null_pointer(int *x, int *y) { (void)x; (void)y; return 0; }

static uint32_t null_ticks(void)
{
    static uint32_t t = 0;
    t += 50;
    return t;
}
static void null_sleep(uint32_t ms) { (void)ms; }

static uint8_t *null_read(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    uint8_t *buf;
    long n;

    (void)len;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (uint8_t *)malloc((size_t)n + 1);
    if (buf) {
        size_t got = fread(buf, 1, (size_t)n, f);
        buf[got] = 0;
        if (len) *len = got;
    }
    fclose(f);
    return buf;
}

static void null_release(void *p) { free(p); }
static void null_puts(const char *s) { printf("%s\n", s); }

/* Прохождение уровня: обход в ширину по правилам игры.
 *
 * Нужен, чтобы убедиться, что уровень проходим, а не только рисуется.
 * Правила повторяют Lua: стена не проходима, земля и пусто — да,
 * камень/алмаз толкаются, если за ними пусто или земля. */
struct bfs_node { short x, y; };

static int is_free(int t)
{
    return t == T_EMPTY || t == T_DIRT || t == T_DIAMOND ||
           t == T_EXIT_OPEN || t == T_EXIT_CLOSED;
}

/* Возвращает 1, если из (px,py) можно дойти до открытого выхода,
 * собрав нужное число алмазов. Грубая проверка: достижимость клеток
 * алмазов и выхода без учёта физики падения. */
static int level_reachable(int need)
{
    static unsigned char seen[GRID_H][GRID_W];
    static struct bfs_node q[GRID_W * GRID_H];
    int head = 0, tail = 0;
    int got = 0;
    int found_exit = 0;
    int i;

    memset(seen, 0, sizeof(seen));
    q[tail].x = (short)g_game.px;
    q[tail].y = (short)g_game.py;
    tail++;
    seen[g_game.py][g_game.px] = 1;

    while (head < tail) {
        int x = q[head].x, y = q[head].y;
        static const int dx[4] = { 1, -1, 0, 0 };
        static const int dy[4] = { 0, 0, 1, -1 };
        head++;

        for (i = 0; i < 4; i++) {
            int nx = x + dx[i], ny = y + dy[i];
            int t;
            if (nx < 0 || ny < 0 || nx >= GRID_W || ny >= GRID_H) continue;
            if (seen[ny][nx]) continue;
            t = g_game.lv.tiles[ny][nx];
            if (!is_free(t)) continue;
            seen[ny][nx] = 1;
            if (t == T_DIAMOND) got++;
            if (t == T_EXIT_CLOSED || t == T_EXIT_OPEN) found_exit = 1;
            q[tail].x = (short)nx;
            q[tail].y = (short)ny;
            tail++;
        }
    }

    printf("reachable: diamonds=%d/%d exit=%s\n",
           got, need, found_exit ? "yes" : "no");
    return got >= need && found_exit;
}

/* Печатает сетку символами того же формата, что и .lvl. */
static void dump_grid(void);

/* Выполняет сценарий вида "RRRDDL": R/D/L/U — ходы, '.' — пропуск тика,
 * 'r' — рестарт уровня. */
static void run_script(const char *script, int level)
{
    const char *p;

    if (game_load(level) < 0) { printf("level load failed\n"); return; }
    if (vm_init() < 0) { printf("vm init failed\n"); return; }
    vm_reset();
    rng_seed(1u);
    game_render();
    null_present(g_fb);

    for (p = script; *p; p++) {
        int acts[1];
        int n = 0;
        switch (*p) {
        case 'R': acts[0] = ACT_RIGHT; n = 1; break;
        case 'L': acts[0] = ACT_LEFT;  n = 1; break;
        case 'U': acts[0] = ACT_UP;    n = 1; break;
        case 'D': acts[0] = ACT_DOWN;  n = 1; break;
        case 'r': game_reset(); break;
        default: break;
        }
        vm_step(acts, n);
        game_render();
        null_present(g_fb);
    }

    printf("script=%s status=%d player=(%d,%d) collected=%d/%d "
           "exit_open=%d score=%d\n",
           script, g_game.status, g_game.px, g_game.py,
           g_game.collected, g_game.lv.diamonds_needed,
           g_game.exit_open, g_game.score);
    {
        FILE *f = fopen("frame.raw", "wb");
        if (f) { fwrite(g_fb, 1, FB_W * FB_H, f); fclose(f); }
    }
    dump_grid();
    vm_shutdown();
}

/* Печатает сетку символами того же формата, что и .lvl. */
static void dump_grid(void)
{
    static const char sym[T_COUNT] = {
        '.', ':', '#', 'O', '*', 'A', 'F', 'B', 'E', 'E', 'P'
    };
    int x, y;

    for (y = 0; y < g_game.lv.h; y++) {
        for (x = 0; x < g_game.lv.w; x++) {
            if (x == g_game.px && y == g_game.py) putchar('P');
            else putchar(sym[g_game.lv.tiles[y][x]]);
        }
        putchar('\n');
    }
}

int main(int argc, char **argv)
{
    struct pal pal;
    int i;

    memset(&pal, 0, sizeof(pal));
    pal.video.init = null_init;
    pal.video.shutdown = null_shutdown;
    pal.video.present = null_present;
    pal.input.poll = null_poll;
    pal.input.pointer = null_pointer;
    pal.time.ticks_ms = null_ticks;
    pal.time.sleep_ms = null_sleep;
    pal.fs.read_file = null_read;
    pal.fs.release = null_release;
    pal.log.puts = null_puts;
    pal.title = "Boulderlike (null)";

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--run") == 0 && i + 1 < argc) {
            int lv = 0;
            const char *script = argv[++i];
            if (i + 2 < argc && strcmp(argv[i + 1], "--level") == 0)
                lv = atoi(argv[i + 2]);
            run_script(script, lv);
            return 0;
        }
        if (strcmp(argv[i], "--check") == 0) {
            int lv, ok = 1;
            for (lv = 0; lv < g_level_count; lv++) {
                if (game_load(lv) < 0) {
                    printf("level %d: load failed\n", lv);
                    ok = 0;
                    continue;
                }
                printf("level %d (%s): ", lv, g_level_names[lv]);
                if (!level_reachable(g_game.lv.diamonds_needed)) ok = 0;
            }
            return ok ? 0 : 1;
        }
        if (strcmp(argv[i], "--sim") == 0 && i + 1 < argc) {
            int want = atoi(argv[++i]);
            int k;
            if (game_load(0) < 0) { printf("level load failed\n"); return 1; }
            if (vm_init() < 0) { printf("vm init failed\n"); return 1; }
            vm_reset();
            rng_seed(1u);
            game_render();
            null_present(g_fb);
            for (k = 0; k < want; k++) {
                int acts[1];
                int n = 0;
                /* простой сценарий: вправо, вправо, вниз, влево... */
                if (k % 7 == 0) { acts[0] = ACT_RIGHT; n = 1; }
                else if (k % 7 == 3) { acts[0] = ACT_DOWN; n = 1; }
                else if (k % 7 == 5) { acts[0] = ACT_LEFT; n = 1; }
                vm_step(acts, n);
                game_render();
                null_present(g_fb);
            }
            printf("sim ticks=%d status=%d player=(%d,%d) collected=%d "
                   "exit_open=%d crc=%08x\n",
                   want, g_game.status, g_game.px, g_game.py,
                   g_game.collected, g_game.exit_open, (unsigned)g_crc);
            {
                FILE *f = fopen("frame.raw", "wb");
                if (f) { fwrite(g_fb, 1, FB_W * FB_H, f); fclose(f); }
            }
            vm_shutdown();
            return 0;
        }
        if (strcmp(argv[i], "--frames") == 0) {
            int k;
            for (k = 0; k < 200; k++) {
                game_load(0);
                game_render();
                null_present(g_fb);
            }
            printf("frames=%d crc=%08x\n", g_frames, (unsigned)g_crc);
            return 0;
        }
    }

    printf("Boulderlike core: %dx%d, %d level(s)\n",
           FB_W, FB_H, g_level_count);
    printf("tile atlas %dx%d, %d tiles\n", g_tiles_w, g_tiles_h, g_tiles_count);
    printf("lua source %u bytes\n", g_lua_main_len);
    for (i = 0; i < g_level_count; i++)
        printf("  level %d: %s\n", i, g_level_names[i]);

    game_load(0);
    game_render();
    printf("frame crc = %08x\n", (unsigned)crc32_buf(g_fb, FB_W * FB_H));

    return 0;
}
