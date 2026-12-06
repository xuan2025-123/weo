#!/usr/bin/env python
"""纯 Python 图标生成器：绘制 PNG 并组装成多尺寸 ICO（无第三方依赖）
自实现 zlib 压缩（用标准库 zlib）+ PNG 编码 + ICO 封装"""
import struct
import zlib


def png_encode(w, h, pixels):
    """pixels: bytearray, RGBA, 长度 w*h*4"""
    raw = bytearray()
    for y in range(h):
        raw.append(0)  # filter type 0
        raw.extend(pixels[y * w * 4:(y + 1) * w * 4])

    def chunk(t, data):
        c = struct.pack('>I', len(data)) + t + data
        return c + struct.pack('>I', zlib.crc32(t + data) & 0xffffffff)

    return (b'\x89PNG\r\n\x1a\n'
            + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(bytes(raw), 9))
            + chunk(b'IEND', b''))


class Canvas:
    def __init__(self, size):
        self.n = size
        self.buf = bytearray(size * size * 4)  # 全透明

    def px(self, x, y, r, g, b, a=255):
        x = int(x)
        y = int(y)
        if 0 <= x < self.n and 0 <= y < self.n:
            i = (y * self.n + x) * 4
            if a == 255:
                self.buf[i:i + 4] = bytes((r, g, b, 255))
            else:
                # alpha 混合
                sa = a / 255.0
                da = self.buf[i + 3] / 255.0
                na = sa + da * (1 - sa)
                if na > 0:
                    nr = (r * sa + self.buf[i] * da * (1 - sa)) / na
                    ng = (g * sa + self.buf[i + 1] * da * (1 - sa)) / na
                    nb = (b * sa + self.buf[i + 2] * da * (1 - sa)) / na
                    self.buf[i:i + 4] = bytes((int(nr), int(ng), int(nb), int(na * 255)))

    def rrect(self, x0, y0, x1, y1, rad, r, g, b, a=255):
        """圆角矩形"""
        for y in range(int(y0), int(y1)):
            for x in range(int(x0), int(x1)):
                # 角落判定
                dx = dy = 0
                if x < x0 + rad and y < y0 + rad:
                    dx, dy = x0 + rad - x, y0 + rad - y
                elif x >= x1 - rad and y < y0 + rad:
                    dx, dy = x - (x1 - rad - 1), y0 + rad - y
                elif x < x0 + rad and y >= y1 - rad:
                    dx, dy = x0 + rad - x, y - (y1 - rad - 1)
                elif x >= x1 - rad and y >= y1 - rad:
                    dx, dy = x - (x1 - rad - 1), y - (y1 - rad - 1)
                if dx or dy:
                    if dx * dx + dy * dy > rad * rad:
                        continue
                self.px(x, y, r, g, b, a)

    def circle(self, cx, cy, rad, r, g, b, a=255):
        for y in range(int(cy - rad) - 1, int(cy + rad) + 2):
            for x in range(int(cx - rad) - 1, int(cx + rad) + 2):
                d2 = (x - cx) ** 2 + (y - cy) ** 2
                if d2 <= rad * rad:
                    # 边缘抗锯齿
                    d = d2 ** 0.5
                    edge = rad - d
                    aa = 255 if edge >= 1 else (255 if edge > 0 else 0)
                    if edge < 0:
                        continue
                    if edge < 1:
                        aa = int(255 * edge)
                    self.px(x, y, r, g, b, min(a, aa) if aa else 0)

    def line(self, x0, y0, x1, y1, width, r, g, b, a=255):
        steps = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
        for i in range(steps + 1):
            t = i / steps
            x = x0 + (x1 - x0) * t
            y = y0 + (y1 - y0) * t
            hw = width / 2.0
            for yy in range(int(y - hw - 1), int(y + hw + 2)):
                for xx in range(int(x - hw - 1), int(x + hw + 2)):
                    d2 = (xx - x) ** 2 + (yy - y) ** 2
                    if d2 <= hw * hw:
                        self.px(xx, yy, r, g, b, a)

    def gradient_v(self, y0, y1, c0, c1):
        for y in range(int(y0), int(y1)):
            t = (y - y0) / max(1.0, (y1 - y0 - 1))
            r = int(c0[0] + (c1[0] - c0[0]) * t)
            g = int(c0[1] + (c1[1] - c0[1]) * t)
            b = int(c0[2] + (c1[2] - c0[2]) * t)
            for x in range(self.n):
                i = (y * self.n + x) * 4
                if self.buf[i + 3] > 0:
                    # 与已有像素混合
                    a = self.buf[i + 3] / 255.0
                    self.buf[i] = int(r * a + self.buf[i] * (1 - a))
                    self.buf[i + 1] = int(g * a + self.buf[i + 1] * (1 - a))
                    self.buf[i + 2] = int(b * a + self.buf[i + 2] * (1 - a))

    def to_png(self):
        return png_encode(self.n, self.n, self.buf)


def ico_build(images):
    """images: list of (size, png_bytes) -> ICO 文件字节"""
    n = len(images)
    header = struct.pack('<HHH', 0, 1, n)
    entries = b''
    offset = 6 + 16 * n
    datas = b''
    for size, data in images:
        w = 0 if size >= 256 else size
        h = 0 if size >= 256 else size
        entries += struct.pack('<BBBBHHII', w, h, 0, 0, 1, 32, len(data), offset)
        datas += data
        offset += len(data)
    return header + entries + datas
