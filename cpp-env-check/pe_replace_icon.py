#!/usr/bin/env python
"""PE 图标替换器（保留原有资源）
把 EXE 里已存在的 RT_ICON / RT_GROUP_ICON 替换为新的多尺寸图标，
其余资源（manifest、版本信息等）原样保留。
做法：解析现有 .rsrc 目录 -> 收集所有条目 -> 替换图标相关条目 -> 重建 .rsrc 段。
"""
import struct
import sys
import os
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pe_inject_icon import read_ico, png_to_icon_dib, align

RT_ICON = 3
RT_GROUP_ICON = 14


def parse_rsrc_tree(d, raw, va):
    """解析现有资源树，返回 [(type_id, name_id, lang_id, data_bytes)]"""
    entries = []

    def walk(off, path):
        n_named, n_id = struct.unpack_from('<HH', d, off + 12)
        total = n_named + n_id
        for i in range(total):
            eo = off + 16 + i * 8
            name_id, doff = struct.unpack_from('<II', d, eo)
            is_dir = bool(doff & 0x80000000)
            doff &= 0x7FFFFFFF
            if is_dir:
                walk(raw + doff, path + (name_id,))
            else:
                # 数据条目
                de = raw + doff
                data_rva, size = struct.unpack_from('<II', d, de)
                do = rva2off(data_rva, raw, va)
                if do is not None:
                    entries.append((path, d[do:do + size]))

    walk(raw, ())
    return entries


def rva2off(rva, raw, va):
    # 资源段内的 RVA -> 文件偏移（本工具只处理单一 .rsrc 段）
    return raw + (rva - va)


def build_rsrc(items, base_rva):
    """items: [(type_id, name_id, lang_id, data)] -> .rsrc 段字节"""
    dir_buf = bytearray()
    data_entries = []

    # 组织成 type -> name -> lang -> data_index
    tree = {}
    for (t, n, l), data in items:
        tree.setdefault(t, {}).setdefault(n, {})[l] = data

    all_data = []
    data_index = {}     # (t,n,l) -> index in all_data

    def make_dir(entries):
        """entries: [(id, is_dir, payload)]"""
        base = len(dir_buf)
        n_named = sum(1 for iid, isd, _ in entries if iid & 0x80000000)
        n_id = len(entries) - n_named
        dir_buf.extend(struct.pack('<IIHHHH', 0, 0, 0, 0, n_named, n_id))
        entry_base = len(dir_buf)
        dir_buf.extend(b'\0' * (8 * len(entries)))
        for i, (iid, isd, payload) in enumerate(entries):
            eo = entry_base + i * 8
            struct.pack_into('<I', dir_buf, eo, iid)
            if isd:
                sub = make_dir(payload)
                struct.pack_into('<I', dir_buf, eo + 4, 0x80000000 | sub)
            else:
                de = len(dir_buf)
                dir_buf.extend(struct.pack('<IIII', 0, 0, 0, 0))
                struct.pack_into('<I', dir_buf, eo + 4, de)
                data_entries.append((de, payload))
        return base

    # 构造层级
    type_level = []
    for t in sorted(tree.keys()):
        name_level = []
        for n in sorted(tree[t].keys()):
            lang_level = []
            for l in sorted(tree[t][n].keys()):
                idx = len(all_data)
                all_data.append(tree[t][n][l])
                data_index[(t, n, l)] = idx
                lang_level.append((l, False, idx))
            name_level.append((n, True, lang_level))
        type_level.append((t, True, name_level))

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


def replace_icon(exe_path, ico_path, out_path, group_id=1):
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

    # 解析现有资源
    old_entries = parse_rsrc_tree(d, rs['raw'], rsrc_va)
    print(f'  原有资源条目: {len(old_entries)}')

    # 生成新图标
    imgs = read_ico(ico_path)
    icons = [(sz, png_to_icon_dib(png)) for sz, png in imgs]

    # 构造新条目：删除旧的 RT_ICON / RT_GROUP_ICON，其余资源（含 manifest）保留
    new_items = []
    old_icon_ids = set()
    for path, data in old_entries:
        t = path[0]
        n = path[1] if len(path) > 1 else 0
        l = path[2] if len(path) > 2 else 0
        if t in (RT_ICON, RT_GROUP_ICON):
            old_icon_ids.add((t, n))
            continue                      # 旧图标整体丢弃，由新图标取代
        new_items.append(((t, n, l), data))

    # 新图标：RT_ICON id 1..N（Explorer 取 ID 最小的组图标，故必须用 1）
    new_icon_ids = []
    for i, (sz, dib) in enumerate(icons):
        rid = i + 1
        new_icon_ids.append(rid)
        new_items.append(((RT_ICON, rid, 0), dib))

    grp_entries = b''.join(
        struct.pack('<BBBBHHIH', 0 if sz >= 256 else sz, 0 if sz >= 256 else sz,
                    0, 0, 1, 32, len(dib), new_icon_ids[i])
        for i, (sz, dib) in enumerate(icons))
    grp = struct.pack('<HHH', 0, 1, len(icons)) + grp_entries
    new_items.append(((RT_GROUP_ICON, group_id, 0), grp))

    print(f'  新资源条目: {len(new_items)}（新图标 {len(icons)} 尺寸 + 保留非图标资源 {len(old_entries)-len(old_icon_ids)} 项）')

    new_rsrc = build_rsrc(new_items, rsrc_va)
    new_vsize = align(len(new_rsrc), sec_align)

    # VA 后移：.rsrc 之后的段整体后移
    old_vend = rsrc_va + align(rs['vsz'], sec_align)
    new_vend = rsrc_va + new_vsize
    shift = new_vend - old_vend
    for s in secs:
        s['new_va'] = s['va'] + (shift if s['va'] > rsrc_va else 0)

    # 文件重排：
    #   1) 保持所有原有节的数据与相对顺序
    #   2) 新 .rsrc 放在原 .rsrc 的文件偏移处（空间不够则后移后续节）
    #   3) 原 .rsrc 之后、文件末尾的所有字节（PyInstaller 的 CArchive 包）原样保留
    ordered = sorted([s for s in secs if s['rsz'] > 0], key=lambda s: s['va'])
    rsrc_sec = next(s for s in secs if s['idx'] == rsrc_idx)

    # 文件末尾的附加数据：最后一个节结束 -> 文件末尾
    last_sec = max((s for s in secs if s['rsz'] > 0), key=lambda s: s['raw'] + s['rsz'])
    tail_start = last_sec['raw'] + last_sec['rsz']
    trailer = bytes(d[tail_start:])

    out = bytearray(d[:headers_end])
    new_raws = {}
    for s in ordered:
        if s['idx'] == rsrc_idx:
            continue                      # .rsrc 稍后按新大小放置
        raw = align(len(out), file_align)
        out += b'\0' * (raw - len(out))
        out += bytes(d[s['raw']:s['raw'] + s['rsz']])
        s['new_rsz'] = s['rsz']
        new_raws[s['idx']] = raw

    # 新 .rsrc
    raw = align(len(out), file_align)
    out += b'\0' * (raw - len(out))
    out += new_rsrc
    new_raws[rsrc_idx] = raw
    rsrc_sec['new_rsz'] = len(new_rsrc)

    # 尾部附加数据（PyInstaller 包等）
    if trailer:
        print(f'  保留文件尾部附加数据: {len(trailer):,} 字节')
        out += trailer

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

    # 数据目录
    res_dd = ddoff + 2 * 8
    struct.pack_into('<I', d, res_dd, rsrc_va)
    struct.pack_into('<I', d, res_dd + 4, len(new_rsrc))

    # SizeOfImage
    max_va = max(s['new_va'] + align(s['new_rsz'] if s['idx'] == rsrc_idx else s['vsz'], sec_align)
                 for s in secs)
    struct.pack_into('<I', d, opt + 56, align(max_va, sec_align))
    struct.pack_into('<I', d, opt + 60, headers_end)
    struct.pack_into('<I', d, coff + 64, 0)

    out[:headers_end] = d[:headers_end]
    open(out_path, 'wb').write(bytes(out))
    return True


if __name__ == '__main__':
    exe, ico, out = sys.argv[1], sys.argv[2], sys.argv[3]
    gid = int(sys.argv[4]) if len(sys.argv) > 4 else 1
    ok = replace_icon(exe, ico, out, gid)
    print('替换成功' if ok else '替换失败')
    if ok:
        print(f'  {os.path.getsize(out):,} bytes')
