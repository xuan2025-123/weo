#!/usr/bin/env python
"""右键菜单管理工具的图标：鼠标指针 + 弹出菜单

按尺寸分级绘制：
  16px  —— 极简：深蓝底 + 白色菜单面板 + 一条菜单行（细节在小尺寸必然糊成一团）
  24px  —— 简化：菜单面板 + 高亮条 + 两行菜单 + 小箭头
  32px+ —— 完整：菜单面板 + 高亮条 + 菜单行 + 鼠标箭头
  48px+ —— 再加右键提示圆圈
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ico_draw import Canvas, ico_build

BG_TOP = (48, 66, 94)
BG_BOTTOM = (26, 36, 52)
PANEL = (246, 248, 251)
ACCENT = (46, 118, 208)
LINE = (120, 134, 152)


def draw_arrow(c, px, py, s, outline_w, fill_w):
    """标准箭头光标"""
    tip = [(0.0, 0.0), (0.0, 9.4), (2.55, 7.0), (4.25, 10.4),
           (5.85, 9.75), (4.25, 6.45), (7.2, 6.3)]
    for i in range(len(tip)):
        x0, y0 = tip[i]
        x1, y1 = tip[(i + 1) % len(tip)]
        c.line(px + x0 * s, py + y0 * s, px + x1 * s, py + y1 * s, outline_w, 24, 33, 48)
    for i in range(len(tip)):
        x0, y0 = tip[i]
        x1, y1 = tip[(i + 1) % len(tip)]
        c.line(px + x0 * s, py + y0 * s, px + x1 * s, py + y1 * s, fill_w, 255, 255, 255)
    c.px(px, py, 255, 255, 255)


def draw_contextmenu(n):
    c = Canvas(n)
    s = n / 32.0

    # 背景圆角方块
    c.rrect(1.0 * s, 1.0 * s, 31.0 * s, 31.0 * s, 6.0 * s, BG_TOP[0], BG_TOP[1], BG_TOP[2])
    c.gradient_v(1.0 * s, 31.0 * s, BG_TOP, BG_BOTTOM)

    # 白色菜单面板（小尺寸占更大比例，保证可辨识）
    if n <= 16:
        px0, py0, px1, py1 = 4.0, 5.0, 28.0, 27.0
    elif n <= 24:
        px0, py0, px1, py1 = 4.0, 5.0, 24.0, 27.0
    else:
        px0, py0, px1, py1 = 5.0, 5.5, 24.0, 26.5
    c.rrect(px0 * s, py0 * s, px1 * s, py1 * s, 1.6 * s, PANEL[0], PANEL[1], PANEL[2])

    # 蓝色高亮条
    c.rrect((px0 + 1.2) * s, (py0 + 1.4) * s, (px1 - 1.2) * s, (py0 + 5.4) * s,
            0.7 * s, ACCENT[0], ACCENT[1], ACCENT[2])

    # 菜单行
    if n <= 16:
        c.rrect((px0 + 2.6) * s, (py0 + 9.0) * s, (px1 - 2.6) * s, (py0 + 11.2) * s,
                0.4 * s, LINE[0], LINE[1], LINE[2])
    elif n <= 24:
        c.rrect((px0 + 2.6) * s, (py0 + 8.0) * s, (px1 - 4.0) * s, (py0 + 9.8) * s,
                0.3 * s, LINE[0], LINE[1], LINE[2])
        c.rrect((px0 + 2.6) * s, (py0 + 12.0) * s, (px1 - 6.0) * s, (py0 + 13.8) * s,
                0.3 * s, LINE[0], LINE[1], LINE[2])
    else:
        for yy, ww in ((py0 + 8.4, 10.0), (py0 + 12.6, 12.0), (py0 + 16.8, 8.0)):
            c.rrect((px0 + 2.6) * s, yy * s, (px0 + 2.6 + ww) * s, (yy + 1.7) * s,
                    0.35 * s, LINE[0], LINE[1], LINE[2])

    # 鼠标箭头
    if n >= 32:
        draw_arrow(c, 17.6 * s, 15.4 * s, s, max(1.4, s * 2.3), max(1.0, s * 1.35))
    elif n >= 24:
        draw_arrow(c, 18.5 * s, 16.5 * s, s * 0.72, max(1.3, s * 1.9), max(1.0, s * 1.1))

    # 右键提示圆圈（仅大尺寸）
    if n >= 48:
        cx, cy, rad = 25.6 * s, 26.4 * s, 3.8 * s
        c.circle(cx, cy, rad, 236, 240, 248)
        c.circle(cx, cy, rad * 0.86, 60, 132, 220)
        for k in range(9):
            a = math.pi * 0.35 + k * math.pi * 0.72 / 8
            c.px(cx + math.cos(a) * rad * 0.62, cy + math.sin(a) * rad * 0.62, 255, 255, 255)
        c.rrect(cx - rad * 0.12, cy - rad * 0.55, cx + rad * 0.12, cy + rad * 0.30,
                0.2 * s, 255, 255, 255)
    return c


def build_ico(path, sizes=(16, 24, 32, 48, 64, 128, 256)):
    images = []
    for n in sizes:
        images.append((n, draw_contextmenu(n).to_png()))
    data = ico_build(images)
    with open(path, 'wb') as f:
        f.write(data)
    return len(data)


def build_sheet(path, sizes=(16, 24, 32, 48, 64)):
    """并排对比图"""
    import struct
    import zlib
    imgs = [draw_contextmenu(k) for k in sizes]
    W = sum(sizes) + 24 * (len(sizes) + 1)
    H = 80
    canvas = bytearray([245, 245, 248, 255] * W * H)
    x = 24
    for k, c in zip(sizes, imgs):
        for y in range(k):
            for xx in range(k):
                i = (y * k + xx) * 4
                a = c.buf[i + 3]
                if a:
                    d = (y * W + x + xx) * 4
                    for ch in range(3):
                        canvas[d + ch] = (c.buf[i + ch] * a + canvas[d + ch] * (255 - a)) // 255
                    canvas[d + 3] = 255
        x += k + 24
    raw = bytearray()
    for y in range(H):
        raw.append(0)
        raw.extend(canvas[y * W * 4:(y + 1) * W * 4])

    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)

    png = (b'\x89PNG\r\n\x1a\n'
           + chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 6, 0, 0, 0))
           + chunk(b'IDAT', zlib.compress(bytes(raw), 9))
           + chunk(b'IEND', b''))
    with open(path, 'wb') as f:
        f.write(png)


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'icons/contextmenu.ico'
    os.makedirs(os.path.dirname(out), exist_ok=True)
    n = build_ico(out)
    print(f'{out}: {n:,} 字节')
    build_sheet(r'C:\tmp\icons\ctx_sizes2.png')
    print('对比图: C:\\tmp\\icons\\ctx_sizes2.png')
