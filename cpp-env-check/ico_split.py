#!/usr/bin/env python
"""图标资源工具：把多尺寸 ICO 转成可被 windres 嵌入的 RCDATA 二进制
输出：
  - grpicon.bin : GRPICONDATA（组图标目录）
  - iconXXX.bin : 各尺寸的 32bpp DIB（BGRA + AND mask）
运行时用 LookupIconIdFromDirectoryEx + CreateIconFromResourceEx 还原图标
"""
import struct
import zlib
import os
import sys

# 组图标（RT_GROUP_ICON）的资源 ID
GROUP_ICON_ID = 1


def read_ico(path):
    d = open(path, 'rb').read()
    _, typ, n = struct.unpack_from('<HHH', d, 0)
    imgs = []
    for i in range(n):
        w, h, cc, r, planes, bpp, size, off = struct.unpack_from('<BBBBHHII', d, 6 + i * 16)
        sz = w if w else 256
        imgs.append((sz, d[off:off + size]))
    return imgs


def png_decode_rgba(png_bytes):
    d = png_bytes
    pos = 8
    w = h = 0
    idat = b''
    while pos < len(d):
        ln = struct.unpack_from('>I', d, pos)[0]
        typ = d[pos + 4:pos + 8]
        data = d[pos + 8:pos + 8 + ln]
        if typ == b'IHDR':
            w, h, bd, ct = struct.unpack_from('>IIBB', data, 0)
            if bd != 8 or ct != 6:
                raise ValueError('need 8bit RGBA')
        elif typ == b'IDAT':
            idat += data
        pos += 12 + ln

    raw = zlib.decompress(idat)
    stride = w * 4
    out = bytearray()
    prev = bytearray(stride)
    i = 0
    for y in range(h):
        f = raw[i]; i += 1
        line = bytearray(raw[i:i + stride]); i += stride
        for x in range(stride):
            a = line[x - 4] if x >= 4 else 0
            b = prev[x]
            c = prev[x - 4] if x >= 4 else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                pa = abs(b - c); pb = abs(a - c); pc = abs(a + b - 2 * c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[x] = (line[x] + pr) & 255
        out += line
        prev = line
    return w, h, bytes(out)


def png_to_dib(png_bytes):
    w, h, rgba = png_decode_rgba(png_bytes)
    stride = w * 4
    rows = []
    for y in range(h - 1, -1, -1):
        row = rgba[y * stride:(y + 1) * stride]
        bgr = bytearray()
        for x in range(w):
            r, g, b, a = row[x * 4:x * 4 + 4]
            bgr += bytes((b, g, r, a))
        rows.append(bytes(bgr))
    pixels = b''.join(rows)

    mask_stride = ((w + 31) // 32) * 4
    mask = b''
    # 与 pixels 保持同样的 top-down 顺序（biHeight 为负时，XOR 与 AND 掩码
    # 都按自上而下排列）。此前 mask 用自下而上、pixels 用自上而下，
    # 两者方向相反会导致整张图标上下颠倒。
    for y in range(h):
        row = rgba[y * stride:(y + 1) * stride]
        bits = bytearray(mask_stride)
        for x in range(w):
            if row[x * 4 + 3] == 0:
                bits[x // 8] |= 0x80 >> (x % 8)
        mask += bytes(bits)

    # biHeight 取负值 = top-down（自上而下存储），与 ICO 文件格式一致。
    # 若用正值(bottom-up)却直接写入 PNG 的自上而下像素，图标会上下颠倒。
    hdr = struct.pack('<IiiHHIIiiII', 40, w, -h * 2, 1, 32, 0,
                      len(pixels) + len(mask), 0, 0, 0, 0)
    return hdr + pixels + mask


def build(ico_path, outdir, prefix='ico', group_id=GROUP_ICON_ID):
    os.makedirs(outdir, exist_ok=True)
    imgs = read_ico(ico_path)
    entries = []
    blobs = []
    for idx, (sz, png) in enumerate(imgs):
        dib = png_to_dib(png)
        rid = 1 + idx  # 组内序号，从 1 开始
        entries.append(struct.pack('<BBBBHHIH',
                                   0 if sz >= 256 else sz,
                                   0 if sz >= 256 else sz,
                                   0, 0, 1, 32, len(dib), rid))
        fn = os.path.join(outdir, f'{prefix}{rid}.bin')
        open(fn, 'wb').write(dib)
        blobs.append((rid, fn, sz))

    grp = struct.pack('<HHH', 0, 1, len(imgs)) + b''.join(entries)
    gfn = os.path.join(outdir, f'{prefix}_grp.bin')
    open(gfn, 'wb').write(grp)

    # 生成 .rc 片段：组图标目录与各图像都作为 RCDATA
    # 标准图标资源格式（资源管理器/Explorer 能识别）：
    #   RT_ICON (3)       每个尺寸一条，name = 资源 ID
    #   RT_GROUP_ICON (14) 一条，name = 组资源 ID，其 nID 指向各 RT_ICON
    rc = ['#include <windows.h>']
    for rid, fn, sz in blobs:
        rc.append(f'{rid} 3 "{fn.replace(os.sep, "/")}"')
    rc.append(f'{GROUP_ICON_ID} 14 "{gfn.replace(os.sep, "/")}"')
    rc_fn = os.path.join(outdir, f'{prefix}.rc')
    open(rc_fn, 'w', encoding='utf-8').write('\n'.join(rc) + '\n')
    return rc_fn, [(rid, sz) for rid, _, sz in blobs]


if __name__ == '__main__':
    ico = sys.argv[1]
    out = sys.argv[2]
    prefix = sys.argv[3] if len(sys.argv) > 3 else 'ico'
    rc, lst = build(ico, out, prefix)
    print(f'{ico} -> {rc}  尺寸: {[s for _, s in lst]}')
