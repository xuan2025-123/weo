#!/usr/bin/env python
"""右键菜单管理工具的图标：由提供的 ctxmenu_preview.png 生成多尺寸 ICO。

源图：icons/contextmenu_source.png（256x256 RGBA）
输出：icons/contextmenu.ico（16/24/32/48/64/128/256）

使用面积采样 + 预乘 alpha 缩小，避免半透明边缘出现暗边。
纯标准库实现，不依赖 Pillow。
"""
import math
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ico_draw import ico_build, png_encode

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_SRC = os.path.join(HERE, 'icons', 'contextmenu_source.png')
DEFAULT_OUT = os.path.join(HERE, 'icons', 'contextmenu.ico')
SIZES = (16, 24, 32, 48, 64, 128, 256)


def decode_png(path):
    """解码 8bit 非隔行 PNG，返回 (w, h, RGBA bytes)。"""
    d = open(path, 'rb').read()
    if d[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('不是 PNG 文件: ' + path)
    pos = 8
    w = h = None
    color_type = None
    bit_depth = None
    interlace = None
    palette = b''
    trns = b''
    idat = bytearray()
    while pos + 12 <= len(d):
        ln = struct.unpack_from('>I', d, pos)[0]
        typ = d[pos + 4:pos + 8]
        data = d[pos + 8:pos + 8 + ln]
        if typ == b'IHDR':
            w, h, bit_depth, color_type, _, _, interlace = struct.unpack_from('>IIBBBBB', data, 0)
        elif typ == b'PLTE':
            palette = data
        elif typ == b'tRNS':
            trns = data
        elif typ == b'IDAT':
            idat += data
        elif typ == b'IEND':
            break
        pos += 12 + ln
    if bit_depth != 8 or interlace != 0:
        raise ValueError('仅支持 8bit 非隔行 PNG')
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(color_type)
    if channels is None:
        raise ValueError('不支持的 PNG 颜色类型: %s' % color_type)

    raw = zlib.decompress(bytes(idat))
    stride = w * channels
    out = bytearray()
    prev = bytearray(stride)
    i = 0
    for _ in range(h):
        f = raw[i]
        i += 1
        line = bytearray(raw[i:i + stride])
        i += stride
        if f == 1:
            for x in range(channels, stride):
                line[x] = (line[x] + line[x - channels]) & 255
        elif f == 2:
            for x in range(stride):
                line[x] = (line[x] + prev[x]) & 255
        elif f == 3:
            for x in range(stride):
                a = line[x - channels] if x >= channels else 0
                line[x] = (line[x] + ((a + prev[x]) >> 1)) & 255
        elif f == 4:
            for x in range(stride):
                a = line[x - channels] if x >= channels else 0
                b = prev[x]
                c = prev[x - channels] if x >= channels else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[x] = (line[x] + pr) & 255
        elif f != 0:
            raise ValueError('未知 PNG filter: %d' % f)
        out += line
        prev = line

    rgba = bytearray(w * h * 4)
    for j in range(w * h):
        si = j * channels
        di = j * 4
        if color_type == 6:
            rgba[di:di + 4] = out[si:si + 4]
        elif color_type == 2:
            rgba[di:di + 3] = out[si:si + 3]
            rgba[di + 3] = 255
        elif color_type == 3:
            idx = out[si]
            rgba[di:di + 3] = palette[idx * 3:idx * 3 + 3]
            rgba[di + 3] = trns[idx] if idx < len(trns) else 255
        elif color_type == 0:
            v = out[si]
            rgba[di:di + 3] = bytes((v, v, v))
            rgba[di + 3] = 255
        else:  # grayscale + alpha
            v = out[si]
            rgba[di:di + 3] = bytes((v, v, v))
            rgba[di + 3] = out[si + 1]
    return w, h, bytes(rgba)


def resample(src_w, src_h, src, dst_n):
    """面积采样缩放到 dst_n x dst_n，返回 RGBA bytes。"""
    out = bytearray(dst_n * dst_n * 4)
    for y in range(dst_n):
        sy0 = y * src_h / dst_n
        sy1 = (y + 1) * src_h / dst_n
        ya, yb = max(0, int(math.floor(sy0))), min(src_h, int(math.ceil(sy1)))
        for x in range(dst_n):
            sx0 = x * src_w / dst_n
            sx1 = (x + 1) * src_w / dst_n
            xa, xb = max(0, int(math.floor(sx0))), min(src_w, int(math.ceil(sx1)))
            ar = ag = ab = aa = aw = 0.0
            for sy in range(ya, yb):
                wy = min(sy + 1.0, sy1) - max(sy * 1.0, sy0)
                if wy <= 0:
                    continue
                row = sy * src_w
                for sx in range(xa, xb):
                    wx = min(sx + 1.0, sx1) - max(sx * 1.0, sx0)
                    if wx <= 0:
                        continue
                    p = (row + sx) * 4
                    a = src[p + 3] / 255.0
                    wt = wx * wy
                    ar += src[p] * a * wt
                    ag += src[p + 1] * a * wt
                    ab += src[p + 2] * a * wt
                    aa += a * wt
                    aw += wt
            di = (y * dst_n + x) * 4
            if aa > 0:
                out[di] = min(255, int(round(ar / aa)))
                out[di + 1] = min(255, int(round(ag / aa)))
                out[di + 2] = min(255, int(round(ab / aa)))
                out[di + 3] = min(255, int(round(aa / aw * 255)))
    return bytes(out)


def build_sheet(src_w, src_h, src, path, sizes=(16, 24, 32, 48, 64)):
    """生成尺寸对比图，便于目视检查小尺寸下的可辨识度。"""
    W = sum(sizes) + 24 * (len(sizes) + 1)
    H = 80
    canvas = bytearray([245, 245, 248, 255] * W * H)
    x = 24
    for n in sizes:
        img = resample(src_w, src_h, src, n)
        for y in range(n):
            for xx in range(n):
                si = (y * n + xx) * 4
                a = img[si + 3]
                if a:
                    di = (y * W + x + xx) * 4
                    for ch in range(3):
                        canvas[di + ch] = (img[si + ch] * a + canvas[di + ch] * (255 - a)) // 255
                    canvas[di + 3] = 255
        x += n + 24
    raw = bytearray()
    for y in range(H):
        raw.append(0)
        raw.extend(canvas[y * W * 4:(y + 1) * W * 4])

    def chunk(t, data):
        return struct.pack('>I', len(data)) + t + data + struct.pack('>I', zlib.crc32(t + data) & 0xffffffff)

    png = (b'\x89PNG\r\n\x1a\n'
           + chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 6, 0, 0, 0))
           + chunk(b'IDAT', zlib.compress(bytes(raw), 9))
           + chunk(b'IEND', b''))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(png)


def build_ico(src_path=DEFAULT_SRC, out_path=DEFAULT_OUT, sizes=SIZES):
    sw, sh, src = decode_png(src_path)
    images = []
    for n in sizes:
        rgba = src if n == sw == sh else resample(sw, sh, src, n)
        images.append((n, png_encode(n, n, rgba)))
    data = ico_build(images)
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, 'wb') as f:
        f.write(data)
    return len(data)


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_OUT
    src = sys.argv[2] if len(sys.argv) > 2 else DEFAULT_SRC
    n = build_ico(src, out)
    print('%s <- %s: %d 字节' % (out, src, n))
    sw, sh, s = decode_png(src)
    sheet = r'C:\tmp\icons\ctx_sizes2.png'
    build_sheet(sw, sh, s, sheet)
    print('对比图: ' + sheet)
