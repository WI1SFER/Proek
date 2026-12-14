#!/usr/bin/env python3
"""Дамп кадра в PNG для визуальной проверки.

Использование:
    python tools/dump_frame.py <frame.raw> <out.png> [scale]
"""
import sys
from PIL import Image

sys.path.insert(0, __file__.rsplit("\\", 1)[0])
from gen_assets import PALETTE

W, H = 320, 200


def main():
    if len(sys.argv) < 3:
        print("usage: dump_frame.py <frame.raw> <out.png> [scale]")
        return 1

    src, dst = sys.argv[1], sys.argv[2]
    scale = int(sys.argv[3]) if len(sys.argv) > 3 else 3

    with open(src, "rb") as f:
        data = f.read()

    if len(data) != W * H:
        print("wrong size: %d (expected %d)" % (len(data), W * H))
        return 1

    pal = []
    for r, g, b in PALETTE:
        pal.extend((r, g, b))

    img = Image.new("P", (W, H))
    img.putdata(list(data))
    img.putpalette(pal)
    img = img.convert("RGB")
    img = img.resize((W * scale, H * scale), Image.NEAREST)
    img.save(dst)
    print("wrote %s (%dx%d)" % (dst, W * scale, H * scale))
    return 0


if __name__ == "__main__":
    sys.exit(main())
