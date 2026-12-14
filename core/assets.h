#ifndef ASSETS_H
#define ASSETS_H

#ifdef __cplusplus
extern "C" {
#endif

extern const unsigned char *const g_tiles;
extern const int g_tiles_w;
extern const int g_tiles_h;
extern const int g_tiles_count;

extern const unsigned char *const g_font;
extern const char *const g_font_order;

extern const char *const g_lua_main;
extern const unsigned int g_lua_main_len;

extern const int g_level_count;
extern const char *const g_level_names[];
extern const char *const g_level0;
extern const unsigned int g_level0_len;
extern const char *const g_level1;
extern const unsigned int g_level1_len;
extern const char *const g_level2;
extern const unsigned int g_level2_len;

extern const unsigned char g_palette[256][3];

#ifdef __cplusplus
}
#endif

#endif /* ASSETS_H */
