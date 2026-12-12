#!/usr/bin/env python
"""闹钟 AlarmClock 图标生成器（纯 Python，无第三方依赖）

设计概念（与工作区 ageclock 图标保持同一视觉语言）：
  · 蓝紫渐变圆角底板
  · 经典双铃闹钟：顶部两只金黄铜铃 + 铃锤、圆形表盘 + 刻度 + 时分秒针
  · 表盘中心暖色高光，整体传达「闹钟 / 到时提醒」
"""
import sys
import os
import math

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ico_draw import Canvas, ico_build

SIZES = [16, 24, 32, 48, 64, 128, 256]


def draw_alarm(n):
    c = Canvas(n)
    s = n / 32.0

    # ---- 底板：蓝紫渐变圆角方块 ----
    c.rrect(1.4 * s, 1.4 * s, 30.6 * s, 30.6 * s, 6.2 * s, 76, 92, 214)
    c.gradient_v(1.4 * s, 30.6 * s, (108, 124, 236), (56, 40, 150))
    c.rrect(2.8 * s, 2.4 * s, 29.2 * s, 4.0 * s, 1.3 * s, 190, 200, 255, 80)

    # ---- 顶部两只铜铃 ----
    # 左铃、右铃：金黄半球 + 高光（上移，避免被表盘遮挡）
    for bx in (8.6, 23.4):
        c.circle(bx * s, 8.0 * s, 4.4 * s, 214, 150, 40)          # 铃身暗边
        c.circle(bx * s, 7.6 * s, 3.8 * s, 255, 206, 92)          # 铃身
        c.circle((bx - 1.0) * s, 6.4 * s, 1.4 * s, 255, 236, 168)  # 高光

    # 铃锤（中间小锤连柄）
    c.line(16 * s, 10.6 * s, 16 * s, 6.8 * s, 1.3 * s, 226, 232, 248)
    c.circle(16 * s, 6.4 * s, 1.7 * s, 236, 82, 82)
    c.circle(15.5 * s, 5.9 * s, 0.6 * s, 255, 190, 190)

    # ---- 闹钟两只脚 ----
    c.line(10.4 * s, 24.0 * s, 8.4 * s, 27.4 * s, 2.1 * s, 232, 182, 70)
    c.line(21.6 * s, 24.0 * s, 23.6 * s, 27.4 * s, 2.1 * s, 232, 182, 70)

    # ---- 表盘（略缩小下移，让铜铃完整露出）----
    cx, cy, R = 16 * s, 19.0 * s, 9.6 * s
    c.circle(cx, cy, R, 40, 48, 104)                 # 外框暗边
    c.circle(cx, cy, R * 0.93, 248, 250, 255)        # 白色表盘
    c.circle(cx, cy, R * 0.80, 232, 240, 252)        # 内盘微渐变

    # 刻度：整点深色，其余淡色
    if n >= 48:
        for ang in range(0, 360, 30):
            a = math.radians(ang - 90)
            major = (ang % 90 == 0)
            r1 = R * (0.70 if major else 0.76)
            r2 = R * 0.86
            c.line(cx + math.cos(a) * r1, cy + math.sin(a) * r1,
                   cx + math.cos(a) * r2, cy + math.sin(a) * r2,
                   max(0.7 * s, 1.0), 60, 72, 130 if major else 150)
    elif n >= 24:
        for ang in range(0, 360, 90):
            a = math.radians(ang - 90)
            c.line(cx + math.cos(a) * R * 0.70, cy + math.sin(a) * R * 0.70,
                   cx + math.cos(a) * R * 0.86, cy + math.sin(a) * R * 0.86,
                   max(0.8 * s, 1.0), 60, 72, 130)

    # 指针：时针指向 10 点方向，分针指向 2 点方向（经典「10:10」）
    ha = math.radians(-60)   # 时针
    ma = math.radians(30)    # 分针
    c.line(cx, cy, cx + math.cos(ha) * R * 0.50, cy + math.sin(ha) * R * 0.50,
           max(1.5 * s, 1.6), 44, 52, 108)
    c.line(cx, cy, cx + math.cos(ma) * R * 0.66, cy + math.sin(ma) * R * 0.66,
           max(1.1 * s, 1.2), 44, 52, 108)
    if n >= 32:
        sa = math.radians(170)
        c.line(cx, cy, cx + math.cos(sa) * R * 0.72, cy + math.sin(sa) * R * 0.72,
               max(0.6 * s, 0.9), 236, 82, 82)
    c.circle(cx, cy, max(1.3 * s, 1.6), 236, 82, 82)
    c.circle(cx, cy, max(0.6 * s, 0.8), 255, 220, 220)

    return c


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
    os.makedirs(out_dir, exist_ok=True)
    imgs = []
    for sz in SIZES:
        imgs.append((sz, draw_alarm(sz).to_png()))
    ico = os.path.join(out_dir, 'alarm.ico')
    open(ico, 'wb').write(ico_build(imgs))
    print(f'{ico}: {os.path.getsize(ico):,} bytes  尺寸: {SIZES}')
    png = os.path.join(out_dir, 'alarm_preview.png')
    open(png, 'wb').write(imgs[-1][1])
    print(f'{png}')


if __name__ == '__main__':
    main()
