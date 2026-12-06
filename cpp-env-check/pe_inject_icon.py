#!/usr/bin/env python
"""PE 资源注入器（重写版）
把多尺寸 ICO 作为标准 RT_ICON + RT_GROUP_ICON 注入 EXE。

做法：不改动原有节的数据与相对顺序，只做两件事：
  1) 把「位于 .rsrc 之后的节」整体后移（VA 与文件偏移同步后移）
  2) 新资源段放在文件末尾，.rsrc 指向它并扩大 VirtualSize
所有节保持原有相对顺序，重定位表 (.reloc) 完整保留。
"""
import struct
import sys
import os
import zlib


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
                raise ValueError('need 8bit RGBA png')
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


def png_to_icon_dib(png_bytes):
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
    for y in range(h - 1, -1, -1):
        row = rgba[y * stride:(y + 1) * stride]
        bits = bytearray(mask_stride)
        for x in range(w):
            if row[x * 4 + 3] == 0:
                bits[x // 8] |= 0x80 >> (x % 8)
        mask += bytes(bits)

    hdr = struct.pack('<IiiHHIIiiII', 40, w, h * 2, 1, 32, 0,
                      len(pixels) + len(mask), 0, 0, 0, 0)
    return hdr + pixels + mask


def align(v, a):
    return (v + a - 1) // a * a


def build_rsrc(icons, group_id, base_rva):
    """icons: [(size, dib)] -> .rsrc 段字节
    资源目录结构：
      type(3=RT_ICON / 14=RT_GROUP_ICON) -> name -> lang -> data
    数据项 OffsetToData 为绝对 RVA。"""
    dir_buf = bytearray()
    data_entries = []

    def make_dir(items):
        base = len(dir_buf)
        n_named = sum(1 for iid, _, _ in items if iid & 0x80000000)
        n_id = len(items) - n_named
        dir_buf.extend(struct.pack('<IIHHHH', 0, 0, 0, 0, n_named, n_id))
        entry_base = len(dir_buf)
        dir_buf.extend(b'\0' * (8 * len(items)))
        for i, (iid, kind, payload) in enumerate(items):
            eo = entry_base + i * 8
            struct.pack_into('<I', dir_buf, eo, iid)   # 条目 ID
            if kind == 'dir':
                sub = make_dir(payload)
                struct.pack_into('<I', dir_buf, eo + 4, 0x80000000 | sub)
            else:
                de = len(dir_buf)
                dir_buf.extend(struct.pack('<IIII', 0, 0, 0, 0))
                struct.pack_into('<I', dir_buf, eo + 4, de)
                data_entries.append((de, payload))
        return base

    all_data = [dib for _, dib in icons]
    grp_entries = b''.join(
        struct.pack('<BBBBHHIH', 0 if sz >= 256 else sz, 0 if sz >= 256 else sz,
                    0, 0, 1, 32, len(dib), i + 1)
        for i, (sz, dib) in enumerate(icons))
    all_data.append(struct.pack('<HHH', 0, 1, len(icons)) + grp_entries)

    type_level = [
        (3, 'dir', [(i + 1, 'dir', [(0, 'data', i)]) for i in range(len(icons))]),
        (14, 'dir', [(group_id, 'dir', [(0, 'data', len(icons))])]),
    ]
    make_dir(type_level)

    while len(dir_buf) % 8:
        dir_buf += b'\0'
    data_start = len(dir_buf)

    res_data = bytearray()
    offsets = []
    for data in all_data:
        offsets.append(data_start + len(res_data))
        res_data += data
        while len(res_data) % 4:
            res_data += b'\0'

    for (de, idx), off in zip(data_entries, offsets):
        struct.pack_into('<II', dir_buf, de, base_rva + off, len(all_data[idx]))

    return bytes(dir_buf) + bytes(res_data)


def inject(exe_path, ico_path, out_path, group_id=1):
    d = bytearray(open(exe_path, 'rb').read())

    pe = struct.unpack_from('<I', d, 0x3C)[0]
    coff = pe + 4
    nsec = struct.unpack_from('<H', d, coff + 2)[0]
    optsz = struct.unpack_from('<H', d, coff + 16)[0]
    opt = coff + 20
    magic = struct.unpack_from('<H', d, opt)[0]
    is64 = (magic == 0x20b)
    ddoff = opt + (112 if is64 else 96)
    sec_off = opt + optsz
    file_align = struct.unpack_from('<I', d, opt + 36)[0]
    sec_align = struct.unpack_from('<I', d, opt + 32)[0]
    headers_end = align(sec_off + nsec * 40, file_align)

    # 读取所有节
    secs = []
    rsrc_idx = None
    for i in range(nsec):
        o = sec_off + i * 40
        nm = d[o:o + 8]
        vsz, va, rsz, raw = struct.unpack_from('<IIII', d, o + 8)
        chars = struct.unpack_from('<I', d, o + 36)[0]
        secs.append(dict(idx=i, off=o, name=nm, vsz=vsz, va=va, rsz=rsz, raw=raw, chars=chars))
        if nm.rstrip(b'\0') == b'.rsrc':
            rsrc_idx = i
    if rsrc_idx is None:
        print('  ! 无 .rsrc 段')
        return False

    rs = secs[rsrc_idx]
    rsrc_va = rs['va']

    # 生成新资源
    imgs = read_ico(ico_path)
    icons = [(sz, png_to_icon_dib(png)) for sz, png in imgs]
    new_rsrc = build_rsrc(icons, group_id, rsrc_va)
    new_vsize = align(len(new_rsrc), sec_align)

    # ---- 方案 ----
    # .rsrc 保持原 VA，扩大 VirtualSize/SizeOfRawData；
    # 其后各段的 VA 相应后移（.reloc 内容是代码 RVA 列表，与段布局无关，安全）。
    # 文件按 VA 顺序重排，各段 PointerToRawData 同步更新。

    ordered = sorted([s for s in secs if s['rsz'] > 0], key=lambda s: s['va'])

    # 计算 VA 后移量
    rsrc_sec = next(s for s in secs if s['idx'] == rsrc_idx)
    new_rsrc_vend = rsrc_va + align(len(new_rsrc), sec_align)
    old_rsrc_vend = rsrc_va + align(rsrc_sec['vsz'], sec_align)
    shift = new_rsrc_vend - old_rsrc_vend

    for s in secs:
        s['new_va'] = s['va'] + (shift if s['va'] > rsrc_va else 0)

    # 文件重排（按新 VA 顺序）
    out = bytearray(d[:headers_end])
    new_raws = {}
    for s in sorted(ordered, key=lambda x: x['new_va']):
        raw = align(len(out), file_align)
        out += b'\0' * (raw - len(out))
        if s['idx'] == rsrc_idx:
            out += new_rsrc
            s['new_rsz'] = len(new_rsrc)
        else:
            out += bytes(d[s['raw']:s['raw'] + s['rsz']])
            s['new_rsz'] = s['rsz']
        new_raws[s['idx']] = raw

    # 更新节表
    for s in secs:
        o = s['off']
        if s['idx'] == rsrc_idx:
            struct.pack_into('<I', d, o + 8, len(new_rsrc))
            struct.pack_into('<I', d, o + 12, s['new_va'])
            struct.pack_into('<I', d, o + 16, len(new_rsrc))
            struct.pack_into('<I', d, o + 20, new_raws[s['idx']])
        elif s['idx'] in new_raws:
            struct.pack_into('<I', d, o + 12, s['new_va'])
            struct.pack_into('<I', d, o + 16, s['new_rsz'])
            struct.pack_into('<I', d, o + 20, new_raws[s['idx']])

    # 更新数据目录
    res_dd = ddoff + 2 * 8
    struct.pack_into('<I', d, res_dd, rsrc_va)
    struct.pack_into('<I', d, res_dd + 4, len(new_rsrc))

    # SizeOfImage
    max_va = max([s.get('new_va', s['va']) + align(s['rsz'] if s['idx'] == rsrc_idx else s['vsz'], sec_align) for s in secs])
    struct.pack_into('<I', d, opt + 56, align(max_va, sec_align))
    struct.pack_into('<I', d, opt + 60, headers_end)
    struct.pack_into('<I', d, coff + 64, 0)

    out[:headers_end] = d[:headers_end]
    # 同步节表修改（out 的 headers 部分已从 d 复制）
    open(out_path, 'wb').write(bytes(out))
    return True


if __name__ == '__main__':
    exe, ico, out = sys.argv[1], sys.argv[2], sys.argv[3]
    gid = int(sys.argv[4]) if len(sys.argv) > 4 else 1
    ok = inject(exe, ico, out, gid)
    print('注入成功' if ok else '注入失败')
    if ok:
        print(f'  {os.path.getsize(out):,} bytes')
