#ifndef GAME_H
#define GAME_H

#include "core.h"

enum game_status {
    GS_PLAYING = 0,
    GS_WIN,
    GS_LOSE,
    GS_DEAD
};

struct game {
    struct level lv;
    int px, py;          /* позиция игрока */
    int collected;       /* собрано алмазов */
    int status;
    int ticks;
    int exit_open;
    int score;
    int lives;
    int level_index;
    int frozen;          /* пауза */
};

extern struct game g_game;

int  game_load(int index);
void game_reset(void);
int  game_next_level(void);
int  game_level_count(void);
void game_render(void);

/* Lua-мост */
int  vm_init(void);
void vm_shutdown(void);
void vm_reset(void);
int  vm_step(const int *actions, int n);

#endif /* GAME_H */
