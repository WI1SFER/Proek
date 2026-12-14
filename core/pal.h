/* pal.h — контракт между ядром и платформой.
 * В core/ нет ни одного #ifdef: всё платформенное приходит через эту структуру. */
#ifndef PAL_H
#define PAL_H

#include <stdint.h>
#include <stddef.h>

enum pal_action {
    ACT_NONE = 0,
    ACT_UP,
    ACT_DOWN,
    ACT_LEFT,
    ACT_RIGHT,
    ACT_PAUSE,
    ACT_RESTART,
    ACT_QUIT,
    ACT_CLICK
};

struct pal_video {
    int  (*init)(int w, int h);
    void (*shutdown)(void);
    void (*present)(const uint8_t *fb);
};

struct pal_input {
    /* Неблокирующий опрос. Возвращает число действий, записанных в out. */
    int (*poll)(int *out, int max);
    /* Состояние мыши/тача: 1 если нажата, координаты в пикселях кадра. */
    int (*pointer)(int *x, int *y);
};

struct pal_time {
    uint32_t (*ticks_ms)(void);
    void   (*sleep_ms)(uint32_t ms);
};

struct pal_fs {
    /* Возвращает буфер, выделенный malloc, или NULL. */
    uint8_t *(*read_file)(const char *path, size_t *len);
    void     (*release)(void *p);
};

struct pal_log {
    void (*puts)(const char *s);
};

struct pal {
    struct pal_video video;
    struct pal_input input;
    struct pal_time  time;
    struct pal_fs    fs;
    struct pal_log   log;
    const char      *title;
};

/* Главная точка входа ядра. Возвращает код выхода. */
int core_run(const struct pal *pal, int argc, char **argv);

/* Пошаговый API для платформ с собственным циклом кадров (браузер). */
int  core_init(const struct pal *pal, int argc, char **argv);
int  core_iteration(const struct pal *pal);
void core_shutdown(const struct pal *pal);

#endif /* PAL_H */
