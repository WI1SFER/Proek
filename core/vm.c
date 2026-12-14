/* vm.c — мост между C и Lua.
 *
 * Вся игровая логика живёт в game/main.lua. Ядро предоставляет только
 * доступ к сетке, позиции игрока, счётчикам и ГПСЧ. Ни одного правила
 * в C нет. */
#include "core.h"
#include "game.h"
#include "assets.h"

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

#include <string.h>
#include <stdio.h>

static lua_State *L = NULL;
static int g_vm_ok = 0;

/* ---------------- привязки ---------------- */

static int l_grid_get(lua_State *l)
{
    int x = luaL_checkinteger(l, 1);
    int y = luaL_checkinteger(l, 2);
    if (x < 0 || y < 0 || x >= GRID_W || y >= GRID_H) {
        lua_pushinteger(l, T_WALL);
        return 1;
    }
    lua_pushinteger(l, g_game.lv.tiles[y][x]);
    return 1;
}

static int l_grid_set(lua_State *l)
{
    int x = luaL_checkinteger(l, 1);
    int y = luaL_checkinteger(l, 2);
    int t = luaL_checkinteger(l, 3);
    if (x >= 0 && y >= 0 && x < GRID_W && y < GRID_H &&
        t >= 0 && t < T_COUNT) {
        g_game.lv.tiles[y][x] = (uint8_t)t;
    }
    return 0;
}

static int l_grid_w(lua_State *l)
{
    lua_pushinteger(l, g_game.lv.w);
    return 1;
}

static int l_grid_h(lua_State *l)
{
    lua_pushinteger(l, g_game.lv.h);
    return 1;
}

static int l_player_get(lua_State *l)
{
    lua_pushinteger(l, g_game.px);
    lua_pushinteger(l, g_game.py);
    return 2;
}

static int l_player_set(lua_State *l)
{
    g_game.px = luaL_checkinteger(l, 1);
    g_game.py = luaL_checkinteger(l, 2);
    return 0;
}

static int l_collected(lua_State *l)
{
    lua_pushinteger(l, g_game.collected);
    return 1;
}

static int l_collected_set(lua_State *l)
{
    g_game.collected = luaL_checkinteger(l, 1);
    return 0;
}

static int l_needed(lua_State *l)
{
    lua_pushinteger(l, g_game.lv.diamonds_needed);
    return 1;
}

static int l_time_left(lua_State *l)
{
    lua_pushinteger(l, g_game.lv.time_left);
    return 1;
}

static int l_time_set(lua_State *l)
{
    g_game.lv.time_left = luaL_checkinteger(l, 1);
    return 0;
}

static int l_status_set(lua_State *l)
{
    g_game.status = luaL_checkinteger(l, 1);
    return 0;
}

static int l_status_get(lua_State *l)
{
    lua_pushinteger(l, g_game.status);
    return 1;
}

static int l_exit_set(lua_State *l)
{
    int on = lua_toboolean(l, 1);
    g_game.exit_open = on;
    if (g_game.lv.has_exit) {
        g_game.lv.tiles[g_game.lv.exit_y][g_game.lv.exit_x] =
            on ? T_EXIT_OPEN : T_EXIT_CLOSED;
    }
    return 0;
}

static int l_score_add(lua_State *l)
{
    g_game.score += luaL_checkinteger(l, 1);
    return 0;
}

static int l_rand(lua_State *l)
{
    int n = luaL_checkinteger(l, 1);
    if (n <= 0) { lua_pushinteger(l, 0); return 1; }
    lua_pushinteger(l, (lua_Integer)(rng_next() % (uint32_t)n));
    return 1;
}

static int l_log(lua_State *l)
{
    const char *s = luaL_checkstring(l, 1);
    (void)s;
    return 0;
}

static const luaL_Reg g_bindings[] = {
    { "grid_get",      l_grid_get },
    { "grid_set",      l_grid_set },
    { "grid_w",        l_grid_w },
    { "grid_h",        l_grid_h },
    { "player_get",    l_player_get },
    { "player_set",    l_player_set },
    { "collected",     l_collected },
    { "collected_set", l_collected_set },
    { "needed",        l_needed },
    { "time_left",     l_time_left },
    { "time_set",      l_time_set },
    { "status_set",    l_status_set },
    { "status_get",    l_status_get },
    { "exit_set",      l_exit_set },
    { "score_add",     l_score_add },
    { "rand",          l_rand },
    { "log",           l_log },
    { NULL, NULL }
};

/* ---------------- жизненный цикл ---------------- */

int vm_init(void)
{
    L = luaL_newstate();
    if (!L) return -1;

    luaL_openlibs(L);

    /* Ограничение: логика не должна трогать ФС и процессы. */
    lua_pushnil(L); lua_setglobal(L, "dofile");
    lua_pushnil(L); lua_setglobal(L, "loadfile");
    lua_pushnil(L); lua_setglobal(L, "io");
    lua_pushnil(L); lua_setglobal(L, "os");

    lua_newtable(L);
    for (const luaL_Reg *r = g_bindings; r->name; r++) {
        lua_pushcfunction(L, r->func);
        lua_setfield(L, -2, r->name);
    }
    lua_setglobal(L, "core");

    if (luaL_loadbuffer(L, g_lua_main, g_lua_main_len, "main.lua") != LUA_OK) {
        fprintf(stderr, "lua load: %s\n", lua_tostring(L, -1));
        return -1;
    }
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        fprintf(stderr, "lua init: %s\n", lua_tostring(L, -1));
        return -1;
    }

    g_vm_ok = 1;
    return 0;
}

void vm_shutdown(void)
{
    if (L) {
        lua_close(L);
        L = NULL;
    }
    g_vm_ok = 0;
}

/* Вызов game.reset(). Нужен после загрузки уровня и рестарта:
 * переменные Lua живут в состоянии VM и не обнуляются вместе с g_game. */
void vm_reset(void)
{
    if (!g_vm_ok) return;

    lua_getglobal(L, "reset");
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        return;
    }
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        fprintf(stderr, "lua reset: %s\n", lua_tostring(L, -1));
        lua_pop(L, 1);
    }
}

/* Вызов game.step(dx, dy, flags). Возвращает 1 если что-то изменилось. */
int vm_step(const int *actions, int n)
{
    int i;
    int changed = 0;

    if (!g_vm_ok) return 0;

    lua_getglobal(L, "step");
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        return 0;
    }

    lua_newtable(L);
    for (i = 0; i < n; i++) {
        lua_pushinteger(L, actions[i]);
        lua_rawseti(L, -2, i + 1);
    }

    if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
        fprintf(stderr, "lua step: %s\n", lua_tostring(L, -1));
        lua_pop(L, 1);
        return 0;
    }

    changed = lua_toboolean(L, -1);
    lua_pop(L, 1);
    return changed;
}
