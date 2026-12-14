/* win32-бэкенд: GDI, 8-битный DIB, целочисленный масштаб. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>

#include "pal.h"
#include "core.h"
#include "assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIN_W (FB_W * 3)
#define WIN_H (FB_H * 3)

static HWND g_hwnd = NULL;
static int g_scale = 3;
static int g_running = 1;

/* BITMAPINFO с полной палитрой: 256 записей RGBQUAD. */
struct bmi256 {
    BITMAPINFOHEADER hdr;
    RGBQUAD colors[256];
};
static struct bmi256 g_bmi;

static int g_actions[64];
static int g_nactions = 0;
static int g_mouse_x = -1, g_mouse_y = -1;
static int g_mouse_down = 0;

static void push_action(int a)
{
    if (g_nactions < (int)(sizeof(g_actions) / sizeof(g_actions[0])))
        g_actions[g_nactions++] = a;
}

/* ---------------------------------------------------------------- видео */

static int win_init(int w, int h)
{
    (void)w; (void)h;
    return g_hwnd ? 0 : -1;
}

static void win_shutdown(void)
{
}

/* Ядро рисует в 8-битный буфер; здесь он отдаётся GDI как есть,
 * с палитрой из g_bmi. Копирования в DIB не нужно. */
static void win_present(const uint8_t *fb)
{
    HDC hdc;
    RECT rc;
    int cw, ch, sx, sy, dx, dy;

    if (!g_hwnd) return;

    hdc = GetDC(g_hwnd);
    GetClientRect(g_hwnd, &rc);
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;

    /* целочисленный масштаб, чтобы тайлы не «плыли» */
    sx = cw / FB_W;
    sy = ch / FB_H;
    g_scale = sx < sy ? sx : sy;
    if (g_scale < 1) g_scale = 1;

    dx = (cw - FB_W * g_scale) / 2;
    dy = (ch - FB_H * g_scale) / 2;

    SetStretchBltMode(hdc, COLORONCOLOR);
    StretchDIBits(hdc,
                  dx, dy, FB_W * g_scale, FB_H * g_scale,
                  0, 0, FB_W, FB_H,
                  fb, (const BITMAPINFO *)&g_bmi,
                  DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(g_hwnd, hdc);
}

/* ---------------------------------------------------------------- ввод */

static int win_poll(int *out, int max)
{
    int n = g_nactions < max ? g_nactions : max;
    int i;
    for (i = 0; i < n; i++) out[i] = g_actions[i];
    g_nactions = 0;
    return n;
}

static int win_pointer(int *x, int *y)
{
    if (g_mouse_down) {
        *x = g_mouse_x;
        *y = g_mouse_y;
        return 1;
    }
    return 0;
}

/* ---------------------------------------------------------------- время */

static uint32_t win_ticks(void)
{
    static LARGE_INTEGER freq = {0};
    static LARGE_INTEGER start = {0};
    LARGE_INTEGER now;

    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
        QueryPerformanceCounter(&start);
    }
    QueryPerformanceCounter(&now);
    return (uint32_t)((now.QuadPart - start.QuadPart) * 1000 / freq.QuadPart);
}

static void win_sleep(uint32_t ms)
{
    /* Насос сообщений: без него окно замёрзнет. */
    MSG msg;
    DWORD until = GetTickCount() + ms;

    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            g_running = 0;
            return;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    if (ms > 0) {
        DWORD now = GetTickCount();
        if (until > now) Sleep(until - now);
    }
}

/* ---------------------------------------------------------------- окно */

static void on_key(WPARAM vk, int down)
{
    if (!down) return;
    switch (vk) {
    case VK_UP:    case 'W': push_action(ACT_UP); break;
    case VK_DOWN:  case 'S': push_action(ACT_DOWN); break;
    case VK_LEFT:  case 'A': push_action(ACT_LEFT); break;
    case VK_RIGHT: case 'D': push_action(ACT_RIGHT); break;
    case VK_SPACE:           push_action(ACT_PAUSE); break;
    case 'R':                push_action(ACT_RESTART); break;
    case VK_ESCAPE:          push_action(ACT_QUIT); break;
    default: break;
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CLOSE:
    case WM_DESTROY:
        g_running = 0;
        PostQuitMessage(0);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_KEYDOWN:
        on_key(wp, 1);
        return 0;

    case WM_LBUTTONDOWN: {
        RECT rc;
        int cw, ch, sx, sy, scale, dx, dy;
        int mx = LOWORD(lp), my = HIWORD(lp);
        GetClientRect(hwnd, &rc);
        cw = rc.right; ch = rc.bottom;
        sx = cw / FB_W; sy = ch / FB_H;
        scale = sx < sy ? sx : sy;
        if (scale < 1) scale = 1;
        dx = (cw - FB_W * scale) / 2;
        dy = (ch - FB_H * scale) / 2;
        g_mouse_x = (mx - dx) / scale;
        g_mouse_y = (my - dy) / scale;
        g_mouse_down = 1;
        push_action(ACT_CLICK);
        return 0;
    }

    case WM_LBUTTONUP:
        g_mouse_down = 0;
        return 0;

    case WM_SETCURSOR:
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;

    default:
        return DefWindowProc(hwnd, msg, wp, lp);
    }
}

static int create_window(void)
{
    WNDCLASSA wc;
    RECT rc;
    HINSTANCE inst = GetModuleHandle(NULL);
    int i;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = "BoulderlikeWnd";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);

    if (!RegisterClassA(&wc)) return -1;

    rc.left = 0; rc.top = 0; rc.right = WIN_W; rc.bottom = WIN_H;
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

    g_hwnd = CreateWindowExA(0, "BoulderlikeWnd", "Boulderlike",
                             WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT,
                             rc.right - rc.left, rc.bottom - rc.top,
                             NULL, NULL, inst, NULL);
    if (!g_hwnd) return -1;

    /* 8-битный формат кадра: ровно то, что отдаёт ядро */
    memset(&g_bmi, 0, sizeof(g_bmi));
    g_bmi.hdr.biSize = sizeof(BITMAPINFOHEADER);
    g_bmi.hdr.biWidth = FB_W;
    g_bmi.hdr.biHeight = -FB_H;   /* top-down, как у нас в памяти */
    g_bmi.hdr.biPlanes = 1;
    g_bmi.hdr.biBitCount = 8;
    g_bmi.hdr.biCompression = BI_RGB;
    g_bmi.hdr.biClrUsed = 256;
    g_bmi.hdr.biClrImportant = 256;

    for (i = 0; i < 256; i++) {
        g_bmi.colors[i].rgbRed   = g_palette[i][0];
        g_bmi.colors[i].rgbGreen = g_palette[i][1];
        g_bmi.colors[i].rgbBlue  = g_palette[i][2];
        g_bmi.colors[i].rgbReserved = 0;
    }

    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    return 0;
}

/* ---------------------------------------------------------------- ФС */

static uint8_t *win_read(const char *path, size_t *len)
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

static void win_release(void *p) { free(p); }

static void win_log(const char *s)
{
    OutputDebugStringA(s);
    OutputDebugStringA("\n");
}

/* ---------------------------------------------------------------- main */

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    struct pal pal;
    int argc = 0;
    char *argv[8];

    (void)inst; (void)prev; (void)show;

    /* минимальный разбор командной строки */
    argv[argc++] = "boulder";
    if (cmd && *cmd) {
        static char buf[256];
        strncpy(buf, cmd, sizeof(buf) - 1);
        argv[argc++] = buf;
    }

    memset(&pal, 0, sizeof(pal));
    pal.video.init = win_init;
    pal.video.shutdown = win_shutdown;
    pal.video.present = win_present;
    pal.input.poll = win_poll;
    pal.input.pointer = win_pointer;
    pal.time.ticks_ms = win_ticks;
    pal.time.sleep_ms = win_sleep;
    pal.fs.read_file = win_read;
    pal.fs.release = win_release;
    pal.log.puts = win_log;
    pal.title = "Boulderlike";

    if (create_window() < 0) {
        MessageBoxA(NULL, "Не удалось создать окно", "Boulderlike", MB_ICONERROR);
        return 1;
    }

    /* главный цикл внутри core_run: он вызывает present и sleep */
    return core_run(&pal, argc, argv);
}
