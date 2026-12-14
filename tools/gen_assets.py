#!/usr/bin/env python3
"""Генератор ассетов: тайлы, шрифт, скрипт, уровни -> core/assets.c"""
import os, sys, glob

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# ---------------------------------------------------------------- палитра
PALETTE = [
    (0x00, 0x00, 0x00),  # 0  чёрный
    (0x8b, 0x45, 0x13),  # 1  коричневый (земля)
    (0x5c, 0x2c, 0x0a),  # 2  тёмно-коричневый
    (0x80, 0x80, 0x80),  # 3  серый (стена)
    (0x40, 0x40, 0x40),  # 4  тёмно-серый (раствор)
    (0xc0, 0xc0, 0xc0),  # 5  светло-серый (камень)
    (0x70, 0x70, 0x70),  # 6  тень камня
    (0x00, 0xd0, 0xd0),  # 7  циан (алмаз)
    (0xa0, 0xff, 0xff),  # 8  светлый циан
    (0x00, 0xa0, 0x00),  # 9  зелёный (амёба)
    (0x00, 0x50, 0x00),  # 10 тёмно-зелёный
    (0xff, 0xff, 0x00),  # 11 жёлтый (светляк)
    (0xff, 0x80, 0x00),  # 12 оранжевый
    (0xff, 0x00, 0xff),  # 13 маджента (бабочка)
    (0x80, 0x00, 0x80),  # 14 тёмная маджента
    (0x80, 0x00, 0x00),  # 15 тёмно-красный (выход закрыт)
    (0xff, 0x40, 0x40),  # 16 ярко-красный (выход открыт)
    (0xff, 0xff, 0xff),  # 17 белый (игрок)
    (0x80, 0xc0, 0xff),  # 18 голубой
    (0xa0, 0xa0, 0xa0),  # 19 серый текст
]
PALETTE += [(0, 0, 0)] * (256 - len(PALETTE))

COL = {'.': 0, 'b': 1, 'B': 2, 'g': 3, 'G': 4, 'w': 5, 'W': 6,
       'c': 7, 'C': 8, 'n': 9, 'N': 10, 'y': 11, 'Y': 12,
       'm': 13, 'M': 14, 'r': 15, 'R': 16, '#': 17, '+': 18}

# ---------------------------------------------------------------- тайлы
TILES = [
    # 0 EMPTY
    ["........"] * 8,
    # 1 DIRT
    ["bbbbbbbb",
     "bBbbbbbb",
     "bbbbbbBb",
     "bbbbbbbb",
     "bbbBbbbb",
     "bbbbbbbb",
     "bBbbbbbb",
     "bbbbbbbb"],
    # 2 WALL
    ["gggggggg",
     "gGgggGgg",
     "gggggggg",
     "gggGgggg",
     "gggggggg",
     "gGgggGgg",
     "gggggggg",
     "gggGgggg"],
    # 3 BOULDER
    ["..wwww..",
     ".wwwwww.",
     "wwwwwwww",
     "wwWWWWww",
     "wwWWWWww",
     "wwwwwwww",
     ".wwwwww.",
     "..WWWW.."],
    # 4 DIAMOND
    ["...cc...",
     "..cCCc..",
     ".cCCCCc.",
     "cCCCCCCc",
     ".cCCCCc.",
     "..cCCc..",
     "...cc...",
     "........"],
    # 5 AMOEBA
    ["..nnnn..",
     ".nnnnnn.",
     "nnnNNnnn",
     "nnNNNNnn",
     "nnNNNNnn",
     "nnnNNnnn",
     ".nnnnnn.",
     "..nnnn.."],
    # 6 FIREFLY
    ["..yyyy..",
     ".yyyyyy.",
     "yyyYYyyy",
     "yyY..Yyy",
     "yyY..Yyy",
     "yyyYYyyy",
     ".yyyyyy.",
     "..yyyy.."],
    # 7 BUTTERFLY
    ["..mmmm..",
     ".mmmmmm.",
     "mmM..Mmm",
     "mmM..Mmm",
     "mmM..Mmm",
     "mmM..Mmm",
     ".mmmmmm.",
     "..mmmm.."],
    # 8 EXIT_CLOSED
    ["rrrrrrrr",
     "r......r",
     "r.rrrr.r",
     "r.r..r.r",
     "r.r..r.r",
     "r.rrrr.r",
     "r......r",
     "rrrrrrrr"],
    # 9 EXIT_OPEN
    ["RRRRRRRR",
     "R......R",
     "R.RRRR.R",
     "R.RyyR.R",
     "R.RyyR.R",
     "R.RRRR.R",
     "R......R",
     "RRRRRRRR"],
    # 10 PLAYER
    ["..####..",
     ".######.",
     ".##++##.",
     ".######.",
     "..####..",
     ".#.##.#.",
     ".#.##.#.",
     "..#..#.."],
    # 11 BOULDER_FALL (не используется, зарезервирован)
    ["........"] * 8,
]

# ---------------------------------------------------------------- шрифт 5x7
FONT_SRC = {
    '0': ["01110", "10001", "10011", "10101", "11001", "10001", "01110"],
    '1': ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    '2': ["01110", "10001", "00001", "00010", "00100", "01000", "11111"],
    '3': ["11111", "00010", "00100", "00010", "00001", "10001", "01110"],
    '4': ["00010", "00110", "01010", "10010", "11111", "00010", "00010"],
    '5': ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    '6': ["00110", "01000", "10000", "11110", "10001", "10001", "01110"],
    '7': ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    '8': ["01110", "10001", "10001", "01110", "10001", "10001", "01110"],
    '9': ["01110", "10001", "10001", "01111", "00001", "00010", "01100"],
    'A': ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    'B': ["11110", "10001", "10001", "11110", "10001", "10001", "11110"],
    'C': ["01110", "10001", "10000", "10000", "10000", "10001", "01110"],
    'D': ["11100", "10010", "10001", "10001", "10001", "10010", "11100"],
    'E': ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    'F': ["11111", "10000", "10000", "11110", "10000", "10000", "10000"],
    'G': ["01110", "10001", "10000", "10111", "10001", "10001", "01111"],
    'H': ["10001", "10001", "10001", "11111", "10001", "10001", "10001"],
    'I': ["01110", "00100", "00100", "00100", "00100", "00100", "01110"],
    'J': ["00111", "00010", "00010", "00010", "00010", "10010", "01100"],
    'K': ["10001", "10010", "10100", "11000", "10100", "10010", "10001"],
    'L': ["10000", "10000", "10000", "10000", "10000", "10000", "11111"],
    'M': ["10001", "11011", "10101", "10101", "10001", "10001", "10001"],
    'N': ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
    'O': ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    'P': ["11110", "10001", "10001", "11110", "10000", "10000", "10000"],
    'Q': ["01110", "10001", "10001", "10001", "10101", "10010", "01101"],
    'R': ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    'S': ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    'T': ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    'U': ["10001", "10001", "10001", "10001", "10001", "10001", "01110"],
    'V': ["10001", "10001", "10001", "10001", "10001", "01010", "00100"],
    'W': ["10001", "10001", "10001", "10101", "10101", "11011", "10001"],
    'X': ["10001", "10001", "01010", "00100", "01010", "10001", "10001"],
    'Y': ["10001", "10001", "01010", "00100", "00100", "00100", "00100"],
    'Z': ["11111", "00001", "00010", "00100", "01000", "10000", "11111"],
    ' ': ["00000"] * 7,
    ':': ["00000", "00100", "00100", "00000", "00100", "00100", "00000"],
    '/': ["00001", "00010", "00010", "00100", "01000", "01000", "10000"],
    '-': ["00000", "00000", "00000", "11111", "00000", "00000", "00000"],
    '.': ["00000", "00000", "00000", "00000", "00000", "00110", "00110"],
    '*': ["00000", "10101", "01110", "11111", "01110", "10101", "00000"],
    '!': ["00100", "00100", "00100", "00100", "00100", "00000", "00100"],
    '?': ["01110", "10001", "00001", "00010", "00100", "00000", "00100"],
    '%': ["10001", "00010", "00100", "00100", "01000", "10001", "00000"],
    '+': ["00000", "00100", "00100", "11111", "00100", "00100", "00000"],
    '=': ["00000", "00000", "11111", "00000", "11111", "00000", "00000"],
}

FONT_ORDER = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ :/-.*!?%+="


def build_tiles():
    """Возвращает bytes: 16 тайлов в ряд, 8x8, 8bpp."""
    n = len(TILES)
    cols = 16
    rows = (n + cols - 1) // cols
    w, h = cols * 8, rows * 8
    buf = bytearray(w * h)
    for i, art in enumerate(TILES):
        tx, ty = (i % cols) * 8, (i // cols) * 8
        for y in range(8):
            line = art[y] if y < len(art) else "........"
            for x in range(8):
                ch = line[x] if x < len(line) else '.'
                buf[(ty + y) * w + tx + x] = COL.get(ch, 0)
    return bytes(buf), w, h


def build_font():
    """Возвращает bytes: по 7 байт на глиф, младшие 5 бит = строка."""
    out = bytearray()
    for ch in FONT_ORDER:
        rows = FONT_SRC[ch]
        for r in rows:
            v = 0
            for i, c in enumerate(r):
                if c == '1':
                    v |= (1 << (4 - i))
            out.append(v)
    return bytes(out)


def build_levels():
    """Возвращает список (name, text) из game/levels/*.lvl."""
    files = sorted(glob.glob(os.path.join(ROOT, "game", "levels", "*.lvl")))
    out = []
    for f in files:
        with open(f, "r", encoding="utf-8") as fh:
            out.append((os.path.basename(f), fh.read()))
    return out


def c_array(name, data):
    lines = ["static const unsigned char %s[] = {" % name]
    for i in range(0, len(data), 16):
        chunk = ", ".join("0x%02x" % b for b in data[i:i + 16])
        lines.append("    " + chunk + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    tiles, tw, th = build_tiles()
    font = build_font()
    levels = build_levels()

    with open(os.path.join(ROOT, "game", "main.lua"), "r", encoding="utf-8") as fh:
        lua = fh.read().encode("utf-8")

    parts = []
    parts.append('/* Сгенерировано tools/gen_assets.py. Не править вручную. */')
    parts.append('#include "assets.h"')
    parts.append("")
    parts.append(c_array("g_tiles_data", tiles))
    parts.append("const unsigned char *const g_tiles = g_tiles_data;")
    parts.append("const int g_tiles_w = %d;" % tw)
    parts.append("const int g_tiles_h = %d;" % th)
    parts.append("const int g_tiles_count = %d;" % len(TILES))
    parts.append("")
    parts.append(c_array("g_font_data", font))
    parts.append("const unsigned char *const g_font = g_font_data;")
    parts.append('const char *const g_font_order = "%s";' % FONT_ORDER)
    parts.append("")
    parts.append(c_array("g_lua_data", lua))
    parts.append("const char *const g_lua_main = (const char *)g_lua_data;")
    parts.append("const unsigned int g_lua_main_len = %d;" % len(lua))
    parts.append("")

    # уровни
    for i, (name, text) in enumerate(levels):
        data = text.encode("utf-8")
        parts.append(c_array("g_level%d_data" % i, data))
        parts.append("const char *const g_level%d = (const char *)g_level%d_data;"
                     % (i, i))
        parts.append("const unsigned int g_level%d_len = %d;"
                     % (i, len(data)))
        parts.append("")

    parts.append("const int g_level_count = %d;" % len(levels))
    parts.append("")
    parts.append("const char *const g_level_names[] = {")
    for name, _ in levels:
        parts.append('    "%s",' % name.replace('"', '\\"'))
    if not levels:
        parts.append('    0,')
    parts.append("};")
    parts.append("")
    parts.append("const unsigned char g_palette[256][3] = {")
    for r, g, b in PALETTE:
        parts.append("    {%d, %d, %d}," % (r, g, b))
    parts.append("};")

    out = os.path.join(ROOT, "core", "assets.c")
    with open(out, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(parts) + "\n")

    print("assets.c: tiles %dx%d (%d), font %d glyphs, lua %d bytes, levels %d"
          % (tw, th, len(TILES), len(FONT_ORDER), len(lua), len(levels)))


if __name__ == "__main__":
    main()
