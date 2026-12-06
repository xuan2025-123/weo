#!/usr/bin/env python
"""生成四个程序的多尺寸 ICO 图标（纯 Python，无第三方依赖）"""
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ico_draw import Canvas, ico_build

OUT = r'C:\tmp\icons'
os.makedirs(OUT, exist_ok=True)


def draw_calculator(n):
    """计算器：深色圆角机身 + 屏幕 + 按键"""
    c = Canvas(n)
    s = n / 32.0
    # 机身
    c.rrect(3 * s, 2 * s, 29 * s, 30 * s, 4 * s, 64, 68, 78)
    c.gradient_v(2 * s, 30 * s, (78, 84, 96), (46, 50, 58))
    # 屏幕
    c.rrect(6 * s, 5 * s, 26 * s, 11 * s, 1.2 * s, 24, 92, 74)
    c.rrect(7 * s, 6 * s, 25 * s, 10 * s, 0.8 * s, 46, 160, 120)
    # 屏幕里的数字
    if n >= 32:
        for i, x in enumerate((17, 19, 21, 23)):
            c.line(x * s, 9.4 * s, x * s, 8 * s, 1.3 * s, 220, 255, 235)
    # 按键区
    colors = [(240, 240, 245), (240, 240, 245), (250, 190, 70), (90, 150, 245)]
    for row in range(3):
        for col in range(4):
            x = 6 * s + col * 5.2 * s
            y = 13.5 * s + row * 5.4 * s
            cc = colors[col]
            c.rrect(x, y, x + 4.4 * s, y + 4.4 * s, 0.9 * s, cc[0], cc[1], cc[2])
    # 底部状态条
    c.rrect(6 * s, 27 * s, 26 * s, 28.6 * s, 0.6 * s, 100, 180, 120)
    return c


def draw_fileattr(n, v2=False):
    """文件属性工具：文档 + 齿轮/属性面板"""
    c = Canvas(n)
    s = n / 32.0
    # 背景圆角方块
    c.rrect(2 * s, 2 * s, 30 * s, 30 * s, 5 * s, 40, 108, 180)
    c.gradient_v(2 * s, 30 * s, (56, 132, 208), (28, 74, 132))
    # 文档
    c.rrect(7 * s, 6 * s, 21 * s, 25 * s, 1.2 * s, 248, 250, 252)
    # 折角
    for i in range(int(4 * s)):
        c.px(21 * s - i, 6 * s + i, 200, 214, 230)
    # 文档上的文字行
    for i, yy in enumerate((10, 13, 16)):
        wdt = (11, 9, 7)[i]
        c.rrect(9 * s, yy * s, (9 + wdt) * s, (yy + 1.3) * s, 0.4 * s, 120, 140, 165)
    # 右下角属性齿轮
    if v2:
        # v2: 橙色齿轮
        gx, gy, gr = 22 * s, 22 * s, 6.2 * s
        c.circle(gx, gy, gr, 250, 168, 58)
        c.circle(gx, gy, gr * 0.42, 56, 120, 40)
        for k in range(6):
            import math
            a = k * math.pi / 3.0
            tx = gx + math.cos(a) * gr * 0.92
            ty = gy + math.sin(a) * gr * 0.92
            c.circle(tx, ty, gr * 0.30, 250, 168, 58)
    else:
        # v1: 蓝色信息徽标（i）
        gx, gy, gr = 22 * s, 22 * s, 6.2 * s
        c.circle(gx, gy, gr, 236, 240, 248)
        c.circle(gx, gy, gr * 0.80, 40, 108, 180)
        if n >= 32:
            c.circle(gx, gy - gr * 0.42, max(1.0, s * 0.9), 255, 255, 255)
            c.rrect(gx - s * 0.45, gy - gr * 0.1, gx + s * 0.45, gy + gr * 0.55,
                    s * 0.3, 255, 255, 255)
    return c


def draw_games(n):
    """小游戏合集：游戏手柄 + 星光"""
    c = Canvas(n)
    s = n / 32.0
    # 背景
    c.rrect(2 * s, 2 * s, 30 * s, 30 * s, 6 * s, 106, 66, 190)
    c.gradient_v(2 * s, 30 * s, (140, 96, 226), (86, 48, 160))
    # 手柄主体
    c.rrect(4 * s, 11 * s, 28 * s, 24 * s, 4.5 * s, 38, 42, 56)
    # 十字键
    c.rrect(8 * s, 15 * s, 14 * s, 17.2 * s, 0.6 * s, 232, 236, 245)
    c.rrect(10.4 * s, 12.6 * s, 11.6 * s, 19.6 * s, 0.6 * s, 232, 236, 245)
    # 按键
    c.circle(21 * s, 15.4 * s, 1.7 * s, 244, 90, 96)
    c.circle(25 * s, 18.2 * s, 1.7 * s, 250, 196, 74)
    c.circle(18 * s, 19.2 * s, 1.7 * s, 108, 200, 120)
    c.circle(22.4 * s, 21.4 * s, 1.7 * s, 110, 168, 240)
    # 星星
    for (sx, sy, sr) in ((26.5, 5.5, 2.2), (6.0, 6.2, 1.5)):
        c.circle(sx * s, sy * s, sr * s, 255, 224, 120)
    return c


ICONS = {
    'calculator.ico': draw_calculator,
    'fileattr_v1.ico': lambda n: draw_fileattr(n, False),
    'fileattr_v2.ico': lambda n: draw_fileattr(n, True),
    'games.ico': draw_games,
}

SIZES = [16, 24, 32, 48, 64, 128, 256]

for name, fn in ICONS.items():
    imgs = []
    for sz in SIZES:
        c = fn(sz)
        imgs.append((sz, c.to_png()))
    path = os.path.join(OUT, name)
    open(path, 'wb').write(ico_build(imgs))
    print(f'{name}: {os.path.getsize(path):,} bytes  ({len(imgs)} 个尺寸)')
