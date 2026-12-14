/* wasm: Emscripten + Canvas 2D.
 *
 * Ядро рисует в 8-битный буфер; JavaScript разворачивает палитру
 * в RGBA и кладёт результат в canvas. Кадры планирует requestAnimationFrame. */
#include "pal.h"
#include "core.h"
#include "assets.h"

#include <emscripten.h>
#include <emscripten/html5.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

EM_JS(void, js_init_canvas, (int w, int h), {
    var canvas = document.getElementById('game');
    canvas.width = w;
    canvas.height = h;
    canvas.style.imageRendering = 'pixelated';
    Module.ctx = canvas.getContext('2d');
    Module.image = Module.ctx.createImageData(w, h);
    Module.buf = Module.image.data;
    Module.offscreen = document.createElement('canvas');
    Module.offscreen.width = w;
    Module.offscreen.height = h;
    Module.octx = Module.offscreen.getContext('2d');
});
/* В EM_JS указатель приходит обычным числом-адресом, поэтому читаем
 * через HEAPU8, а не через индексацию параметра. */
EM_JS(void, js_present, (int fb, int pal), {
    var n = 320 * 200;
    var buf = Module.buf;
    var heap = HEAPU8;
    var i, c, p, r, g, b;
    for (i = 0; i < n; i++) {
        c = heap[fb + i] * 3;
        p = i * 4;
        buf[p]     = heap[pal + c];
        buf[p + 1] = heap[pal + c + 1];
        buf[p + 2] = heap[pal + c + 2];
        buf[p + 3] = 255;
    }
    Module.octx.putImageData(Module.image, 0, 0);
    var cv = document.getElementById('game');
    Module.ctx.imageSmoothingEnabled = false;
    Module.ctx.drawImage(Module.offscreen, 0, 0, cv.width, cv.height);
});

EM_JS(void, js_install_input, (void), {
    var canvas = document.getElementById('game');
    var ACT_UP = 1, ACT_DOWN = 2, ACT_LEFT = 3, ACT_RIGHT = 4;
    var ACT_PAUSE = 5, ACT_RESTART = 6, ACT_QUIT = 7;

    Module.pending = [];

    /* e.code есть не везде (синтезированные события, старые движки),
     * поэтому дублируем по key и keyCode. */
    function keyAction(e) {
        switch (e.code) {
        case 'ArrowUp': case 'KeyW': return ACT_UP;
        case 'ArrowDown': case 'KeyS': return ACT_DOWN;
        case 'ArrowLeft': case 'KeyA': return ACT_LEFT;
        case 'ArrowRight': case 'KeyD': return ACT_RIGHT;
        case 'Space': return ACT_PAUSE;
        case 'KeyR': return ACT_RESTART;
        case 'Escape': return ACT_QUIT;
        }
        switch (e.key) {
        case 'ArrowUp': case 'w': case 'W': case 'ц': case 'Ц': return ACT_UP;
        case 'ArrowDown': case 's': case 'S': case 'ы': case 'Ы': return ACT_DOWN;
        case 'ArrowLeft': case 'a': case 'A': case 'ф': case 'Ф': return ACT_LEFT;
        case 'ArrowRight': case 'd': case 'D': case 'в': case 'В': return ACT_RIGHT;
        case ' ': case 'Spacebar': return ACT_PAUSE;
        case 'r': case 'R': case 'к': case 'К': return ACT_RESTART;
        case 'Escape': return ACT_QUIT;
        }
        switch (e.keyCode) {
        case 38: return ACT_UP;
        case 40: return ACT_DOWN;
        case 37: return ACT_LEFT;
        case 39: return ACT_RIGHT;
        case 32: return ACT_PAUSE;
        case 82: return ACT_RESTART;
        case 27: return ACT_QUIT;
        }
        return 0;
    }

    window.addEventListener('keydown', function (e) {
        var a = keyAction(e);
        if (a) { Module.pending.push(a); e.preventDefault(); }
    });

    canvas.addEventListener('click', function (e) {
        Module.pending.push(ACT_PAUSE);
    });
    /* Тач: свайп с порогом 24 px, короткий тап — пауза.
     * Подписка безусловная: в DevTools (Ctrl+Shift+M) touch-события
     * синтезируются, и проверка maxTouchPoints там ненадёжна. */
    var tx = 0, ty = 0, tracking = false;
    var THRESHOLD = 24;

    canvas.addEventListener('touchstart', function (e) {
        var t = e.changedTouches[0];
        tx = t.clientX; ty = t.clientY;
        tracking = true;
        if (e.cancelable) e.preventDefault();
    }, { passive: false });

    canvas.addEventListener('touchend', function (e) {
        if (!tracking) return;
        tracking = false;
        var t = e.changedTouches[0];
        var dx = t.clientX - tx;
        var dy = t.clientY - ty;
        if (Math.abs(dx) < THRESHOLD && Math.abs(dy) < THRESHOLD) {
            Module.pending.push(ACT_PAUSE);
        } else if (Math.abs(dx) > Math.abs(dy)) {
            Module.pending.push(dx > 0 ? ACT_RIGHT : ACT_LEFT);
        } else {
            Module.pending.push(dy > 0 ? ACT_DOWN : ACT_UP);
        }
        if (e.cancelable) e.preventDefault();
    }, { passive: false });

    canvas.addEventListener('touchmove', function (e) {
        if (e.cancelable) e.preventDefault();
    }, { passive: false });

    canvas.style.touchAction = 'none';
    document.body.style.touchAction = 'none';
});

EM_JS(int, js_poll_count, (void), {
    if (!Module.pending || !Module.pending.length) return 0;
    Module.polled = Module.pending.splice(0, 16);
    return Module.polled.length;
});

EM_JS(int, js_poll_get, (int i), {
    return Module.polled[i];
});

EM_JS(double, js_now_ms, (void), {
    return performance.now();
});

static uint32_t g_start_ms = 0;

static int wasm_init(int w, int h)
{
    js_init_canvas(w, h);
    js_install_input();
    g_start_ms = (uint32_t)js_now_ms();
    return 0;
}

static void wasm_shutdown(void) {}

static int g_frames = 0;

static void wasm_present(const uint8_t *fb)
{
    g_frames++;
    js_present((int)(uintptr_t)fb, (int)(uintptr_t)&g_palette[0][0]);
}

EMSCRIPTEN_KEEPALIVE int boulder_frames(void) { return g_frames; }

static int wasm_poll(int *out, int max)
{
    int n = js_poll_count();
    int i;
    if (n > max) n = max;
    for (i = 0; i < n; i++) out[i] = js_poll_get(i);
    return n;
}

static int wasm_pointer(int *x, int *y) { (void)x; (void)y; return 0; }

static uint32_t wasm_ticks(void)
{
    return (uint32_t)js_now_ms() - g_start_ms;
}

static void wasm_sleep(uint32_t ms) { (void)ms; }

static uint8_t *wasm_read(const char *path, size_t *len)
{
    (void)path; (void)len;
    return NULL;   /* все ассеты встроены в бинарник */
}

static void wasm_release(void *p) { free(p); }
static void wasm_log(const char *s) { printf("%s\n", s); }

static struct pal g_pal;
static char *g_argv[] = { (char *)"boulder", NULL };

static void frame(void)
{
    core_iteration(&g_pal);
}

int main(void)
{
    memset(&g_pal, 0, sizeof(g_pal));
    g_pal.video.init = wasm_init;
    g_pal.video.shutdown = wasm_shutdown;
    g_pal.video.present = wasm_present;
    g_pal.input.poll = wasm_poll;
    g_pal.input.pointer = wasm_pointer;
    g_pal.time.ticks_ms = wasm_ticks;
    g_pal.time.sleep_ms = wasm_sleep;
    g_pal.fs.read_file = wasm_read;
    g_pal.fs.release = wasm_release;
    g_pal.log.puts = wasm_log;
    g_pal.title = "Boulderlike";

    if (core_init(&g_pal, 1, g_argv) < 0)
        return 1;

    printf("boulder: core initialized\n");
    emscripten_set_main_loop(frame, 0, 1);
    return 0;
}
