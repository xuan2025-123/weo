#!/usr/bin/env python
"""右键菜单管理工具的图标：鼠标指针 + 弹出菜单"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ico_draw import Canvas, ico_build


def draw_contextmenu(n):
    """右键菜单：浅色弹出菜单 + 蓝色高亮条 + 鼠标指针"""
    c = Canvas(n)
    s = n / 32.0

    # 背景圆角方块（深蓝灰渐变）
    c.rrect(1.5 * s, 1.5 * s, 30.5 * s, 30.5 * s, 6.0 * s, 38, 52, 74)
    c.gradient_v(1.5 * s, 30.5 * s, (48, 66, 94), (26, 36, 52))

    # 弹出菜单面板（白色）
    c.rrect(6.0 * s, 4.5 * s, 25.5 * s, 23.5 * s, 1.8 * s, 246, 248, 251)
    # 面板阴影（下边缘）
    c.rrect(6.0 * s, 5.5 * s, 25.5 * s, 24.5 * s, 1.8 * s, 0, 0, 0, 40)

    # 菜单项：蓝色高亮条 + 深色文字条 + 复选标记
    c.rrect(7.4 * s, 6.6 * s, 24.1 * s, 11.2 * s, 0.9 * s, 46, 118, 208)
    for i, (yy, ww) in enumerate(((8.0, 11.0), (12.8, 13.5), (17.6, 9.5))):
        c.rrect(9.4 * s, yy * s, (9.4 + ww) * s, (yy + 1.5) * s, 0.4 * s,
                255, 255, 255) if i == 0 else c.rrect(
                9.4 * s, yy * s, (9.4 + ww) * s, (yy + 1.5) * s, 0.4 * s, 120, 134, 152)

    # 菜单分隔线
    c.rrect(9.4 * s, 21.0 * s, 22.0 * s, 21.7 * s, 0.15 * s, 198, 206, 216)

    # 鼠标指针（标准箭头光标），右下角
    px, py = 17.6 * s, 15.4 * s
    tip = [(0.0, 0.0), (0.0, 9.4), (2.55, 7.0), (4.25, 10.4),
           (5.85, 9.75), (4.25, 6.45), (7.2, 6.3)]
    # 先画粗深色线形成轮廓
    for i in range(len(tip)):
        x0, y0 = tip[i]
        x1, y1 = tip[(i + 1) % len(tip)]
        c.line(px + x0 * s, py + y0 * s, px + x1 * s, py + y1 * s,
               max(1.4, s * 2.3), 24, 33, 48)
    # 再画白色线填充内部
    for i in range(len(tip)):
        x0, y0 = tip[i]
        x1, y1 = tip[(i + 1) % len(tip)]
        c.line(px + x0 * s, py + y0 * s, px + x1 * s, py + y1 * s,
               max(1.0, s * 1.35), 255, 255, 255)
    # 尖端收拢
    c.px(px, py, 255, 255, 255)

    # 右键提示的小圆弧（鼠标右键符号）
    if n >= 24:
        cx, cy, rad = 25.6 * s, 26.4 * s, 3.8 * s
        c.circle(cx, cy, rad, 236, 240, 248)
        c.circle(cx, cy, rad * 0.86, 60, 132, 220)
        for k in range(9):
            a = math.pi * 0.35 + k * math.pi * 0.72 / 8
            c.px(cx + math.cos(a) * rad * 0.62, cy + math.sin(a) * rad * 0.62,
                 255, 255, 255)
        c.rrect(cx - rad * 0.12, cy - rad * 0.55, cx + rad * 0.12, cy + rad * 0.30,
                0.2 * s, 255, 255, 255)
    return c


def build_ico(path, sizes=(16, 24, 32, 48, 64, 128, 256)):
    images = []
    for n in sizes:
        c = draw_contextmenu(n)
        images.append((n, c.to_png()))
    data = ico_build(images)
    with open(path, 'wb') as f:
        f.write(data)
    return len(data)


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'icons/contextmenu.ico'
    os.makedirs(os.path.dirname(out), exist_ok=True)
    n = build_ico(out)
    print(f'{out}: {n:,} 字节')
