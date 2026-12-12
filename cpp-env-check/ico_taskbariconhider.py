#!/usr/bin/env python
"""TaskbarIconHider 图标生成器（纯 Python，无第三方依赖）

设计概念：
  · 蓝紫渐变圆角底板 — 与工作区其他工具图标保持统一视觉语言
  · 中央窗口 + 底部任务栏小方块 — 表达“任务栏图标”
  · 斜向红色禁止线 — 表达“隐藏”
"""
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ico_draw import Canvas, ico_build

SIZES = [16, 24, 32, 48, 64, 128, 256]


def draw_taskbariconhider(n):
    c = Canvas(n)
    s = n / 32.0

    # ---- 底板：蓝紫渐变圆角方块 ----
    c.rrect(1.2*s, 1.2*s, 30.8*s, 30.8*s, 6.5*s, 76, 96, 214)
    c.gradient_v(1.2*s, 30.8*s, (108, 136, 246), (46, 32, 124))
    c.rrect(2.6*s, 2.4*s, 29.4*s, 4.0*s, 1.2*s, 198, 214, 255, 85)

    # ---- 窗口主体 ----
    c.rrect(5.0*s, 5.4*s, 27.0*s, 23.6*s, 2.3*s, 238, 244, 255)
    c.rrect(6.1*s, 6.5*s, 25.9*s, 20.2*s, 1.2*s, 30, 40, 98)

    # 窗口内的标题栏与内容行
    c.rrect(6.1*s, 6.5*s, 25.9*s, 9.0*s, 0.8*s, 126, 150, 226)
    c.rrect(7.4*s, 7.1*s, 15.0*s, 8.3*s, 0.5*s, 230, 238, 255)
    if n >= 24:
        c.circle(23.7*s, 7.8*s, 0.65*s, 255, 120, 138)
    c.rrect(7.4*s, 10.6*s, 19.0*s, 11.8*s, 0.5*s, 132, 154, 220)
    c.rrect(7.4*s, 13.5*s, 23.0*s, 14.7*s, 0.5*s, 104, 126, 196)
    c.rrect(7.4*s, 16.4*s, 16.5*s, 17.6*s, 0.5*s, 88, 108, 176)

    # ---- 任务栏 ----
    c.rrect(5.0*s, 20.2*s, 27.0*s, 25.6*s, 1.2*s, 230, 237, 252)
    c.rrect(5.6*s, 20.8*s, 26.4*s, 25.0*s, 0.8*s, 62, 76, 142)
    for x in (7.5, 11.4, 15.3, 19.2, 23.1):
        c.rrect((x-1.15)*s, 21.8*s, (x+1.15)*s, 24.0*s, 0.45*s, 226, 236, 255)

    # ---- 隐藏斜线：深色描边 + 亮红主体 ----
    c.line(7.0*s, 26.6*s, 25.4*s, 6.4*s, 3.0*s, 26, 18, 64, 230)
    c.line(7.0*s, 26.6*s, 25.4*s, 6.4*s, 1.9*s, 255, 104, 124)

    return c


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
    os.makedirs(out_dir, exist_ok=True)
    imgs = []
    for sz in SIZES:
        imgs.append((sz, draw_taskbariconhider(sz).to_png()))
    ico = os.path.join(out_dir, 'taskbariconhider.ico')
    open(ico, 'wb').write(ico_build(imgs))
    print(f'{ico}: {os.path.getsize(ico):,} bytes  尺寸: {SIZES}')
    png = os.path.join(out_dir, 'taskbariconhider_preview.png')
    open(png, 'wb').write(imgs[-1][1])
    print(png)


if __name__ == '__main__':
    main()
