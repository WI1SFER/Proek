#!/usr/bin/env python3
"""Запускает linux_term в псевдотерминале и снимает экран как PNG.

Использование:
    python tools/term_shot.py <binary> <out.png> [--keys RIGHT,RIGHT] [--secs 2]
"""
import os
import sys
import time
import select
import pty
import struct
import fcntl
import termios
import subprocess

try:
    from PIL import Image, ImageDraw, ImageFont
except ImportError:
    print("нужен Pillow: pip install pillow")
    sys.exit(1)

# xterm-256 -> RGB
def xterm256(i):
    if i < 16:
        base = [
            (0, 0, 0), (128, 0, 0), (0, 128, 0), (128, 128, 0),
            (0, 0, 128), (128, 0, 128), (0, 128, 128), (192, 192, 192),
            (128, 128, 128), (255, 0, 0), (0, 255, 0), (255, 255, 0),
            (0, 0, 255), (255, 0, 255), (0, 255, 255), (255, 255, 255),
        ]
        return base[i]
    if i < 232:
        i -= 16
        r, g, b = i // 36, (i % 36) // 6, i % 6
        conv = lambda v: 0 if v == 0 else 55 + v * 40
        return (conv(r), conv(g), conv(b))
    v = 8 + (i - 232) * 10
    return (v, v, v)


class Screen:
    def __init__(self, rows, cols):
        self.rows = rows
        self.cols = cols
        self.cells = [[(' ', 7)] * cols for _ in range(rows)]
        self.cx = 0
        self.cy = 0
        self.fg = 7
        self.tail = b''

    def clear(self):
        self.cells = [[(' ', 7)] * self.cols for _ in range(self.rows)]

    def put(self, ch):
        if self.cy < self.rows and self.cx < self.cols:
            self.cells[self.cy][self.cx] = (ch, self.fg)
        self.cx += 1

    def feed(self, data):
        # ESC-последовательность может прийти частями: держим хвост до
        # следующего чтения, иначе «[C» распечатается как текст.
        if self.tail:
            data = self.tail + data
            self.tail = b''

        i = 0
        n = len(data)
        while i < n:
            c = data[i]
            if c == 0x1b:
                if i + 1 >= n:
                    self.tail = data[i:]
                    break
                if data[i + 1] == ord('['):
                    j = i + 2
                    while j < n and not (0x40 <= data[j] <= 0x7e):
                        j += 1
                    if j >= n:
                        self.tail = data[i:]
                        break
                    final = chr(data[j])
                    params = data[i + 2:j].decode('ascii', 'ignore')
                    self.csi(params, final)
                    i = j + 1
                    continue
                i += 1
                continue
            if c == 0x0d:
                self.cx = 0
                i += 1
                continue
            if c == 0x0a:
                self.cy += 1
                if self.cy >= self.rows:
                    self.cells.pop(0)
                    self.cells.append([(' ', 7)] * self.cols)
                    self.cy = self.rows - 1
                i += 1
                continue
            if c == 0x08:
                self.cx = max(0, self.cx - 1)
                i += 1
                continue
            if c >= 0x20:
                self.put(chr(c))
            i += 1

    def csi(self, params, final):
        if params.startswith('?'):
            return
        args = [int(x) for x in params.split(';') if x.strip().isdigit()]
        if final == 'H' or final == 'f':
            row = args[0] if len(args) > 0 else 1
            col = args[1] if len(args) > 1 else 1
            self.cy = max(0, row - 1)
            self.cx = max(0, col - 1)
        elif final == 'C':
            self.cx += args[0] if args else 1
        elif final == 'J':
            self.clear()
        elif final == 'm':
            if not args:
                self.fg = 7
            else:
                k = 0
                while k < len(args):
                    a = args[k]
                    if a == 0:
                        self.fg = 7
                        k += 1
                    elif a == 38 and k + 2 < len(args) and args[k + 1] == 5:
                        self.fg = args[k + 2]
                        k += 3
                    elif a == 39:
                        self.fg = 7
                        k += 1
                    else:
                        k += 1


def render(screen, path, cell_w=16, cell_h=24):
    img = Image.new('RGB', (screen.cols * cell_w, screen.rows * cell_h), (0, 0, 0))
    d = ImageDraw.Draw(img)

    font = None
    for cand in ("/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
                 "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
                 "C:/Windows/Fonts/consola.ttf",
                 "C:/Windows/Fonts/arial.ttf"):
        try:
            font = ImageFont.truetype(cand, 18)
            break
        except Exception:
            continue
    if font is None:
        font = ImageFont.load_default()

    for y in range(screen.rows):
        for x in range(screen.cols):
            ch, fg = screen.cells[y][x]
            color = xterm256(fg)
            px, py = x * cell_w, y * cell_h

            if ch != ' ':
                # подложка цветом тайла — клетка читается как «плитка»
                dim = tuple(min(255, int(c * 0.55)) for c in color)
                d.rectangle([px, py, px + cell_w - 1, py + cell_h - 1], fill=dim)
                d.text((px + cell_w // 2, py + cell_h // 2), ch,
                       fill=(0, 0, 0), font=font, anchor="mm")

    img.save(path)
    return img.size


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1

    binary, out = sys.argv[1], sys.argv[2]
    keys = []
    secs = 2.0
    i = 3
    while i < len(sys.argv):
        if sys.argv[i] == '--keys':
            keys = sys.argv[i + 1].split(',')
            i += 2
        elif sys.argv[i] == '--secs':
            secs = float(sys.argv[i + 1])
            i += 2
        else:
            i += 1

    master, slave = pty.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack('HHHH', 24, 80, 0, 0))

    env = dict(os.environ)
    env['TERM'] = 'xterm-256color'
    env['LINES'] = '24'
    env['COLUMNS'] = '80'

    proc = subprocess.Popen([binary], stdin=slave, stdout=slave,
                            stderr=subprocess.DEVNULL, env=env, close_fds=True)
    os.close(slave)

    screen = Screen(24, 80)
    start = time.time()
    keymap = {'UP': b'\x1b[A', 'DOWN': b'\x1b[B',
              'RIGHT': b'\x1b[C', 'LEFT': b'\x1b[D'}

    sent = 0
    while time.time() - start < secs:
        r, _, _ = select.select([master], [], [], 0.05)
        if r:
            try:
                data = os.read(master, 65536)
            except OSError:
                break
            if not data:
                break
            screen.feed(data)
        # через секунду начинаем нажимать клавиши
        if keys and sent < len(keys) and time.time() - start > 1.0:
            k = keys[sent].strip().upper()
            if k in keymap:
                os.write(master, keymap[k])
            sent += 1
            time.sleep(0.15)

    proc.terminate()
    try:
        proc.wait(timeout=2)
    except subprocess.TimeoutExpired:
        proc.kill()
    os.close(master)

    # обрезаем пустую часть экрана до 20x11 (+ полоса HUD)
    used_rows = 0
    for y in range(screen.rows):
        for x in range(screen.cols):
            if screen.cells[y][x][0] != ' ':
                used_rows = y + 1
                break
    if used_rows == 0:
        used_rows = 12
    screen.rows = min(used_rows, 13)

    size = render(screen, out)
    print("wrote %s %s" % (out, size))
    return 0


if __name__ == '__main__':
    sys.exit(main())
