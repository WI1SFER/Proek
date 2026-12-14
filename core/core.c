/* core.c — главный цикл ядра. Платформа передаётся через struct pal. */
#include "core.h"
#include "game.h"
#include "assets.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Состояние между кадрами: у платформ с собственным циклом
 * (requestAnimationFrame в браузере) нет права на бесконечный цикл. */
static uint32_t g_acc = 0;
static uint32_t g_last = 0;
static int g_ready = 0;

/* Действия копятся здесь и сбрасываются только в шаг логики:
 * иначе нажатие, пришедшее между тиками, теряется.
 * За тик снимается ровно одно действие — иначе быстрые нажатия
 * склеиваются в одно и игрок «съедает» часть ходов. */
static int g_pending[8];
static int g_npending = 0;

static void push_pending(int a)
{
    if (g_npending < (int)(sizeof(g_pending) / sizeof(g_pending[0])))
        g_pending[g_npending++] = a;
}

static int take_pending(void)
{
    int a, i;

    if (g_npending == 0) return ACT_NONE;
    a = g_pending[0];
    for (i = 1; i < g_npending; i++)
        g_pending[i - 1] = g_pending[i];
    g_npending--;
    return a;
}

static void clear_pending(void)
{
    g_npending = 0;
}

/* Отрисовка в кадровый буфер + отдача платформе. */
static void present(const struct pal *pal)
{
    game_render();
    pal->video.present(g_fb);
}

static void step_logic(int *acts, int n)
{
    if (g_game.status != GS_PLAYING || g_game.frozen) return;
    g_game.ticks++;
    vm_step(acts, n);
}

/* Инициализация ядра: уровень, Lua, видео, RNG. */
int core_init(const struct pal *pal, int argc, char **argv)
{
    int level = 0;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--level") == 0 && i + 1 < argc)
            level = atoi(argv[++i]);
    }

    if (game_load(level) < 0) {
        pal->log.puts("не удалось загрузить уровень");
        return -1;
    }
    if (vm_init() < 0) {
        pal->log.puts("не удалось инициализировать Lua");
        return -1;
    }
    vm_reset();
    if (pal->video.init(FB_W, FB_H) < 0) {
        pal->log.puts("не удалось создать окно");
        return -1;
    }

    rng_seed(1u);
    present(pal);
    g_last = pal->time.ticks_ms();
    g_ready = 1;
    return 0;
}

/* Один кадр. Возвращает 1, если пора выходить. */
int core_iteration(const struct pal *pal)
{
    int acts[16];
    int nacts;
    int i;
    uint32_t now, dt;
    const uint32_t step_ms = 50;   /* 20 тиков в секунду */

    if (!g_ready) return 1;

    now = pal->time.ticks_ms();
    dt = now - g_last;
    g_last = now;

    /* Управляющие действия срабатывают сразу, движения — копятся до тика. */
    nacts = pal->input.poll(acts, 16);
    for (i = 0; i < nacts; i++) {
        switch (acts[i]) {
        case ACT_PAUSE:
        case ACT_CLICK:            /* клик мышью = пауза, как тап в браузере */
            if (g_game.status != GS_PLAYING) break;
            g_game.frozen = !g_game.frozen;
            if (g_game.frozen) clear_pending();
            break;
        case ACT_RESTART:
            game_reset();
            g_acc = 0;
            clear_pending();
            break;
        case ACT_QUIT:
            return 1;
        default:
            /* После победы любое действие ведёт на следующий уровень. */
            if (g_game.status == GS_WIN) {
                game_next_level();
                g_acc = 0;
                clear_pending();
                break;
            }
            if (g_game.status != GS_PLAYING) break;
            push_pending(acts[i]);
            break;
        }
    }

    g_acc += dt;
    if (g_acc > 250) g_acc = 250;   /* защита от «спирали смерти» */

    while (g_acc >= step_ms) {
        int one[1];
        g_acc -= step_ms;
        one[0] = take_pending();
        step_logic(one, one[0] == ACT_NONE ? 0 : 1);
    }

    present(pal);
    return 0;
}

void core_shutdown(const struct pal *pal)
{
    vm_shutdown();
    pal->video.shutdown();
    g_ready = 0;
}

/* Платформы с собственным циклом событий (Win32, терминал). */
int core_run(const struct pal *pal, int argc, char **argv)
{
    if (core_init(pal, argc, argv) < 0)
        return 1;

    for (;;) {
        if (core_iteration(pal))
            break;
        pal->time.sleep_ms(4);
    }

    core_shutdown(pal);
    return 0;
}
