/* linux_term: ANSI-терминал, 20x11 тайлов, 256 цветов.
 *
 * Каждый тайл 16x16 сжимается в один символ с цветом переднего плана.
 * Печатаются только изменившиеся клетки. */
#define _POSIX_C_SOURCE 200809L

#include "pal.h"
#include "core.h"
#include "assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <signal.h>
#include <time.h>

static struct termios g_saved;
static int g_raw = 0;
static int g_actions[32];
static int g_nactions = 0;

/* Предыдущий кадр в виде символов: для diff-рендера. */
static char g_prev[GRID_H][GRID_W];
static unsigned char g_prev_fg[GRID_H][GRID_W];
static int g_prev_valid = 0;

/* write() помечен warn_unused_result, а нам важен только сам факт записи:
 * терминал не отвечает, ошибку вывода показать некуда. */
static void write_out(const char *s, size_t n)
{
    ssize_t r = write(STDOUT_FILENO, s, n);
    (void)r;
}

/* ---------------------------------------------------------------- ввод */

static void restore_term(void)
{
    if (g_raw) {
        tcsetattr(STDIN_FILENO, TCSANOW, &g_saved);
        g_raw = 0;
    }
    /* выйти из альтернативного экрана, вернуть курсор */
    write_out("\x1b[?25h\x1b[?1049l", 14);
}

static void on_signal(int sig)
{
    (void)sig;
    restore_term();
    _exit(0);
}

static void push(int a)
{
    if (g_nactions < (int)(sizeof(g_actions) / sizeof(g_actions[0])))
        g_actions[g_nactions++] = a;
}

/* Читает всё, что есть в stdin, и превращает в действия. */
static void read_input(void)
{
    char buf[64];
    ssize_t n;
    ssize_t i;

    n = read(STDIN_FILENO, buf, sizeof(buf));
    if (n <= 0) return;

    for (i = 0; i < n; i++) {
        char c = buf[i];
        if (c == 0x1b) {
            /* escape-последовательность стрелки: ESC [ A/B/C/D */
            if (i + 2 < n && buf[i + 1] == '[') {
                switch (buf[i + 2]) {
                case 'A': push(ACT_UP);    i += 2; continue;
                case 'B': push(ACT_DOWN);  i += 2; continue;
                case 'C': push(ACT_RIGHT); i += 2; continue;
                case 'D': push(ACT_LEFT);  i += 2; continue;
                default: break;
                }
            }
            /* одиночный ESC — выход */
            push(ACT_QUIT);
            continue;
        }
        switch (c) {
        case 'w': case 'W': push(ACT_UP); break;
        case 's': case 'S': push(ACT_DOWN); break;
        case 'a': case 'A': push(ACT_LEFT); break;
        case 'd': case 'D': push(ACT_RIGHT); break;
        case ' ':           push(ACT_PAUSE); break;
        case 'r': case 'R': push(ACT_RESTART); break;
        case 'q': case 'Q': push(ACT_QUIT); break;
        default: break;
        }
    }
}

static int term_poll(int *out, int max)
{
    int n;
    read_input();
    n = g_nactions < max ? g_nactions : max;
    for (int i = 0; i < n; i++) out[i] = g_actions[i];
    g_nactions = 0;
    return n;
}

static int term_pointer(int *x, int *y) { (void)x; (void)y; return 0; }

/* ---------------------------------------------------------------- видео */

static int term_init(int w, int h)
{
    struct termios raw;
    int is_tty;

    (void)w; (void)h;

    is_tty = isatty(STDIN_FILENO);

    if (is_tty) {
        if (tcgetattr(STDIN_FILENO, &g_saved) < 0) return -1;
        raw = g_saved;
        raw.c_lflag &= (tcflag_t)~(ICANON | ECHO);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) < 0) return -1;
        g_raw = 1;
    }

    atexit(restore_term);
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    /* альтернативный экран, спрятать курсор, очистить */
    if (is_tty)
        write_out("\x1b[?1049h\x1b[?25l\x1b[2J", 18);
    return 0;
}

static void term_shutdown(void)
{
    restore_term();
}

/* Классификация тайла по гистограмме палитровых индексов.
 *
 * Средний цвет смешивает фон и рисунок, поэтому тайл определяется по
 * самому частому «красочному» индексу. Палитра фиксирована в
 * tools/gen_assets.py, индексы ниже — её ключевые цвета. */
enum {
    PAL_BLACK = 0,
    PAL_DIRT = 1, PAL_DIRT_D = 2,
    PAL_WALL = 3, PAL_WALL_D = 4,
    PAL_ROCK = 5, PAL_ROCK_D = 6,
    PAL_DIAM = 7, PAL_DIAM_L = 8,
    PAL_AMO = 9, PAL_AMO_D = 10,
    PAL_FIRE = 11, PAL_FIRE_D = 12,
    PAL_BUTT = 13, PAL_BUTT_D = 14,
    PAL_EXIT = 15, PAL_EXIT_O = 16,
    PAL_PLAYER = 17, PAL_BLUE = 18, PAL_TEXT = 19
};

static int tile_classify(const uint8_t *fb, int tx, int ty)
{
    int hist[256];
    int filled = 0;
    int y, x, i;

    memset(hist, 0, sizeof(hist));

    for (y = 0; y < TILE; y++) {
        for (x = 0; x < TILE; x++) {
            int px = tx * TILE + x;
            int py = ty * TILE + y;
            uint8_t idx;
            if (px >= FB_W || py >= FB_H) continue;
            idx = fb[py * FB_W + px];
            hist[idx]++;
            if (idx != PAL_BLACK) filled++;
        }
    }

    /* Почти пусто — пустой тайл. */
    if (filled * 8 < TILE * TILE) return PAL_BLACK;

    /* Самый частый непустой цвет и есть тип тайла. */
    {
        int best = PAL_BLACK, bestn = 0;
        for (i = 1; i < 256; i++) {
            if (hist[i] > bestn) { bestn = hist[i]; best = i; }
        }
        return best;
    }
}

/* Индекс палитры -> символ терминала. */
static char tile_glyph(int cls)
{
    switch (cls) {
    case PAL_DIRT: case PAL_DIRT_D:     return ':';
    case PAL_WALL: case PAL_WALL_D:     return '#';
    case PAL_ROCK: case PAL_ROCK_D:     return 'O';
    case PAL_DIAM: case PAL_DIAM_L:     return '*';
    case PAL_AMO: case PAL_AMO_D:       return '%';
    case PAL_FIRE: case PAL_FIRE_D:     return '^';
    case PAL_BUTT: case PAL_BUTT_D:     return '~';
    case PAL_EXIT:                      return 'E';
    case PAL_EXIT_O:                    return 'X';
    case PAL_PLAYER:                    return '@';
    case PAL_BLUE:                      return '+';
    case PAL_TEXT:                      return '"';
    default:                            return ' ';
    }
}
/* Индекс палитры -> цвет xterm-256 (куб 6x6x6). */
static int tile_color(int cls)
{
    int r = g_palette[cls][0];
    int g = g_palette[cls][1];
    int b = g_palette[cls][2];
    int ri = r * 5 / 255, gi = g * 5 / 255, bi = b * 5 / 255;
    return 16 + 36 * ri + 6 * gi + bi;
}

static void tile_to_char(const uint8_t *fb, int tx, int ty,
                         char *ch, int *fg)
{
    int cls = tile_classify(fb, tx, ty);
    *ch = tile_glyph(cls);
    *fg = (cls == PAL_BLACK) ? 16 : tile_color(cls);
}

static void term_present(const uint8_t *fb)
{
    char out[8192];
    int n = 0;
    int y, x;

    n += snprintf(out + n, sizeof(out) - (size_t)n, "\x1b[H");

    for (y = 0; y < GRID_H; y++) {
        for (x = 0; x < GRID_W; x++) {
            char ch;
            int fg;

            tile_to_char(fb, x, y, &ch, &fg);

            if (g_prev_valid &&
                g_prev[y][x] == ch &&
                g_prev_fg[y][x] == (unsigned char)fg) {
                /* не изменилось — сдвиг курсора на одну клетку */
                n += snprintf(out + n, sizeof(out) - (size_t)n, "\x1b[C");
                continue;
            }
            g_prev[y][x] = ch;
            g_prev_fg[y][x] = (unsigned char)fg;

            n += snprintf(out + n, sizeof(out) - (size_t)n,
                          "\x1b[38;5;%dm%c", fg, ch == ' ' ? ' ' : ch);
            if (n > (int)sizeof(out) - 32) {
                write_out(out, (size_t)n);
                n = 0;
            }
        }
        n += snprintf(out + n, sizeof(out) - (size_t)n, "\x1b[0m\r\n");
        if (n > (int)sizeof(out) - 32) {
            write_out(out, (size_t)n);
            n = 0;
        }
    }
    if (n) write_out(out, (size_t)n);
    g_prev_valid = 1;
}

/* ---------------------------------------------------------------- время */

static uint32_t term_ticks(void)
{
    static struct timeval start;
    static int inited = 0;
    struct timeval now;

    if (!inited) {
        gettimeofday(&start, NULL);
        inited = 1;
    }
    gettimeofday(&now, NULL);
    return (uint32_t)((now.tv_sec - start.tv_sec) * 1000 +
                      (now.tv_usec - start.tv_usec) / 1000);
}

static void term_sleep(uint32_t ms)
{
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

/* ---------------------------------------------------------------- ФС */

static uint8_t *term_read(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    uint8_t *buf;
    long n;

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

static void term_release(void *p) { free(p); }
static void term_log(const char *s) { fprintf(stderr, "%s\n", s); }

int main(int argc, char **argv)
{
    struct pal pal;

    memset(&pal, 0, sizeof(pal));
    pal.video.init = term_init;
    pal.video.shutdown = term_shutdown;
    pal.video.present = term_present;
    pal.input.poll = term_poll;
    pal.input.pointer = term_pointer;
    pal.time.ticks_ms = term_ticks;
    pal.time.sleep_ms = term_sleep;
    pal.fs.read_file = term_read;
    pal.fs.release = term_release;
    pal.log.puts = term_log;
    pal.title = "Boulderlike";

    return core_run(&pal, argc, argv);
}
