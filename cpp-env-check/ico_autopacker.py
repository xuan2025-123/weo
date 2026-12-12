#!/usr/bin/env python
"""AutoPacker 图标生成器（纯 Python，无第三方依赖）

设计概念：
  · 蓝色圆角底板 — 与工作区其他工具图标保持统一视觉语言
  · 中央白色 ZIP 文档 + 拉链 — 表达「打包 / 压缩」
  · 右下角时钟徽章 — 表达「定时 / 倒计时自动触发」
"""
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ico_draw import Canvas, ico_build

SIZES = [16, 24, 32, 48, 64, 128, 256]


def draw_autopacker(n):
    c = Canvas(n)
    s = n / 32.0

    # ---- 底板：蓝青渐变圆角方块 ----
    c.rrect(1.6 * s, 1.6 * s, 30.4 * s, 30.4 * s, 5.4 * s, 42, 116, 208)
    c.gradient_v(1.6 * s, 30.4 * s, (58, 138, 226), (24, 66, 146))
    # 顶部高光
    c.rrect(3 * s, 2.6 * s, 29 * s, 4.2 * s, 1.2 * s, 120, 186, 246, 90)

    # ---- ZIP 文档（白色纸张 + 折角）----
    c.rrect(6.6 * s, 4.6 * s, 24.6 * s, 27.4 * s, 1.3 * s, 238, 242, 248)
    c.rrect(7.4 * s, 5.4 * s, 23.8 * s, 26.6 * s, 0.9 * s, 253, 254, 255)
    # 右上角折角：把角切回蓝色底板色，再画折痕
    fold = 3.2 * s
    for i in range(int(fold) + 1):
        for j in range(int(fold) - i):
            x = 23.8 * s - i
            y = 5.4 * s + j
            c.px(x, y, 40, 106, 190)
    if n >= 24:
        # 折痕线
        for k in range(int(fold * 1.4)):
            c.px(23.8 * s - k * 0.7, 5.4 * s + fold + k * 0.7, 198, 214, 234)

    # ---- 拉链：中缝 + 齿 + 拉头 ----
    if n >= 32:
        c.line(15.6 * s, 7.4 * s, 15.6 * s, 25.2 * s, 0.75 * s, 76, 104, 150)
        for k in range(9):
            y = 9.0 * s + k * 1.75 * s
            c.rrect(15.0 * s, y, 16.2 * s, y + 0.62 * s, 0.2 * s, 118, 148, 196)
        # 拉头
        c.rrect(14.8 * s, 7.0 * s, 16.4 * s, 9.0 * s, 0.5 * s, 232, 170, 58)
        c.circle(15.6 * s, 7.1 * s, 0.75 * s, 250, 196, 86)
    else:
        # 小尺寸只保留一条明显的拉链线，避免糊成一团
        c.line(15.6 * s, 8 * s, 15.6 * s, 24 * s, 1.1 * s, 84, 112, 158)

    # 文档上的两条示意文字线（拉链两侧）
    if n >= 32:
        c.rrect(8.4 * s, 12.4 * s, 13.8 * s, 13.5 * s, 0.4 * s, 176, 196, 220)
        c.rrect(17.4 * s, 12.4 * s, 21.8 * s, 13.5 * s, 0.4 * s, 176, 196, 220)
        c.rrect(8.4 * s, 15.2 * s, 12.6 * s, 16.3 * s, 0.4 * s, 200, 214, 230)
        c.rrect(17.4 * s, 15.2 * s, 20.6 * s, 16.3 * s, 0.4 * s, 200, 214, 230)

    # ---- 时钟徽章（右下角，压在文档上）----
    gx, gy, gr = 22.6 * s, 22.6 * s, 6.6 * s
    c.circle(gx, gy, gr, 252, 253, 255)          # 白色外圈
    c.circle(gx, gy, gr * 0.84, 34, 52, 92)       # 深色表盘
    c.circle(gx, gy, gr * 0.70, 52, 74, 122)      # 内盘
    if n >= 24:
        # 刻度
        for ang in (0, 90, 180, 270):
            import math
            a = math.radians(ang)
            x1 = gx + math.cos(a) * gr * 0.58
            y1 = gy + math.sin(a) * gr * 0.58
            x2 = gx + math.cos(a) * gr * 0.70
            y2 = gy + math.sin(a) * gr * 0.70
            c.line(x1, y1, x2, y2, max(0.6 * s, 0.9), 196, 214, 240)
        # 指针：10:10
        import math
        c.line(gx, gy, gx - math.cos(math.radians(30)) * gr * 0.48,
               gy - math.sin(math.radians(30)) * gr * 0.48, 0.95 * s, 255, 255, 255)
        c.line(gx, gy, gx + math.cos(math.radians(50)) * gr * 0.58,
               gy + math.sin(math.radians(50)) * gr * 0.58, 0.7 * s, 255, 255, 255)
        c.circle(gx, gy, max(0.8 * s, 1.0), 250, 196, 86)
    else:
        # 16px 只画十字指针
        c.line(gx, gy, gx - 2.0 * s, gy - 1.6 * s, 0.9 * s, 255, 255, 255)
        c.line(gx, gy, gx + 2.0 * s, gy - 1.2 * s, 0.8 * s, 255, 255, 255)

    # ---- 琥珀色「自动执行」小箭头 ----
    if n >= 32:
        c.line(5.6 * s, 22.4 * s, 9.4 * s, 22.4 * s, 0.9 * s, 255, 206, 96)
        c.line(8.2 * s, 20.8 * s, 9.8 * s, 22.4 * s, 0.9 * s, 255, 206, 96)
        c.line(8.2 * s, 24.0 * s, 9.8 * s, 22.4 * s, 0.9 * s, 255, 206, 96)

    return c


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
    os.makedirs(out_dir, exist_ok=True)
    imgs = []
    for sz in SIZES:
        imgs.append((sz, draw_autopacker(sz).to_png()))
    path = os.path.join(out_dir, 'autopacker.ico')
    open(path, 'wb').write(ico_build(imgs))
    print(f'{path}: {os.path.getsize(path):,} bytes  尺寸: {SIZES}')
    # 额外导出 256 PNG 便于肉眼预览
    png = os.path.join(out_dir, 'autopacker_preview.png')
    open(png, 'wb').write(imgs[-1][1])
    print(f'{png}')


if __name__ == '__main__':
    main()
