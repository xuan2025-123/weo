#!/usr/bin/env python
"""生辰钟 AgeClock 图标生成器（纯 Python，无第三方依赖）

设计概念：
  · 蓝紫渐变圆角底板 — 与工作区其他工具图标保持统一视觉语言
  · 中央生日蛋糕 + 三根蜡烛 + 火焰 — 表达「生辰 / 生日」
  · 外圈时钟刻度与指针 — 表达「钟 / 计时」
"""
import sys
import os
import math

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ico_draw import Canvas, ico_build

SIZES = [16, 24, 32, 48, 64, 128, 256]


def draw_ageclock(n):
    c = Canvas(n)
    s = n / 32.0

    # ---- 底板：蓝紫渐变圆角方块 ----
    c.rrect(1.4*s, 1.4*s, 30.6*s, 30.6*s, 6.2*s, 76, 92, 214)
    c.gradient_v(1.4*s, 30.6*s, (108, 124, 236), (56, 40, 150))
    c.rrect(2.8*s, 2.4*s, 29.2*s, 4.0*s, 1.3*s, 190, 200, 255, 80)

    # ---- 时钟外圈（淡色圆弧刻度）----
    cx, cy, R = 16*s, 16.6*s, 12.6*s
    if n >= 48:
        for ang in range(0, 360, 30):
            a = math.radians(ang)
            r1 = R - 1.3*s
            r2 = R - 0.2*s
            c.line(cx+math.cos(a)*r1, cy+math.sin(a)*r1,
                   cx+math.cos(a)*r2, cy+math.sin(a)*r2,
                   max(0.55*s, 0.9), 176, 190, 250, 210)
    elif n >= 24:
        for ang in (0, 90, 180, 270):
            a = math.radians(ang)
            c.line(cx+math.cos(a)*(R-1.2*s), cy+math.sin(a)*(R-1.2*s),
                   cx+math.cos(a)*(R-0.2*s), cy+math.sin(a)*(R-0.2*s),
                   max(0.6*s, 0.9), 176, 190, 250, 210)

    # ---- 蛋糕盘 ----
    c.rrect(7.0*s, 24.6*s, 25.0*s, 26.6*s, 0.9*s, 232, 238, 250)
    c.rrect(7.6*s, 25.0*s, 24.4*s, 25.8*s, 0.4*s, 200, 210, 232)

    # ---- 蛋糕主体（两层奶油）----
    c.rrect(9.0*s, 18.6*s, 23.0*s, 24.6*s, 1.3*s, 255, 246, 230)
    c.rrect(9.0*s, 18.6*s, 23.0*s, 20.6*s, 1.1*s, 255, 214, 224)   # 上层奶油
    c.rrect(9.0*s, 21.2*s, 23.0*s, 23.0*s, 0.9*s, 255, 224, 236)   # 下层夹心
    # 蛋糕上的糖点装饰
    if n >= 32:
        for gx, gy in ((11.5, 21.1), (14.6, 21.1), (17.6, 21.1), (20.6, 21.1)):
            c.circle(gx*s, gy*s, 0.62*s, 244, 92, 132)

    # ---- 三根蜡烛 ----
    candle_x = (12.6*s, 16.0*s, 19.4*s)
    top = 13.0*s
    for i, x in enumerate(candle_x):
        h = 18.4*s - top
        col = ((255, 118, 152), (255, 236, 246), (120, 206, 255))[i]
        c.rrect(x-0.85*s, top, x+0.85*s, top+h, 0.3*s, *col)
        # 蜡烛条纹
        if n >= 32:
            c.line(x-0.85*s, top+h*0.35, x+0.85*s, top+h*0.35, 0.5*s, 255, 255, 255, 150)
            c.line(x-0.85*s, top+h*0.62, x+0.85*s, top+h*0.62, 0.5*s, 255, 255, 255, 150)
        # 火焰
        fy = top - 1.5*s
        c.circle(x, fy, 1.15*s, 255, 176, 54, 90)
        c.circle(x, fy, 0.72*s, 255, 222, 92)
        c.circle(x, fy-0.15*s, 0.36*s, 255, 252, 214)

    # ---- 时钟指针（右下角小徽章，压在蛋糕旁）----
    gx, gy, gr = 23.2*s, 21.6*s, 5.4*s
    c.circle(gx, gy, gr, 252, 253, 255)             # 白色外圈
    c.circle(gx, gy, gr*0.82, 40, 52, 112)          # 深色表盘
    c.circle(gx, gy, gr*0.68, 66, 82, 150)          # 内盘
    if n >= 24:
        for ang in (0, 90, 180, 270):
            a = math.radians(ang)
            c.line(gx+math.cos(a)*gr*0.52, gy+math.sin(a)*gr*0.52,
                   gx+math.cos(a)*gr*0.66, gy+math.sin(a)*gr*0.66,
                   max(0.5*s, 0.85), 208, 222, 248)
        c.line(gx, gy, gx-math.cos(math.radians(30))*gr*0.42,
               gy-math.sin(math.radians(30))*gr*0.42, 0.9*s, 255, 255, 255)
        c.line(gx, gy, gx+math.cos(math.radians(50))*gr*0.52,
               gy+math.sin(math.radians(50))*gr*0.52, 0.7*s, 255, 255, 255)
        c.circle(gx, gy, max(0.7*s, 0.9), 255, 206, 92)
    else:
        c.line(gx, gy, gx-1.6*s, gy-1.3*s, 0.9*s, 255, 255, 255)
        c.line(gx, gy, gx+1.5*s, gy-0.9*s, 0.8*s, 255, 255, 255)

    return c


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
    os.makedirs(out_dir, exist_ok=True)
    imgs = []
    for sz in SIZES:
        imgs.append((sz, draw_ageclock(sz).to_png()))
    ico = os.path.join(out_dir, 'ageclock.ico')
    open(ico, 'wb').write(ico_build(imgs))
    print(f'{ico}: {os.path.getsize(ico):,} bytes  尺寸: {SIZES}')
    png = os.path.join(out_dir, 'ageclock_preview.png')
    open(png, 'wb').write(imgs[-1][1])
    print(f'{png}')


if __name__ == '__main__':
    main()
