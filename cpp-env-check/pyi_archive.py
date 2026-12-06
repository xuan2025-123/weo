#!/usr/bin/env python
"""PyInstaller CArchive 修改器
把包内的某个 's' 类型条目（源码 code object）替换为新的 code object，
并同步更新 TOC 与包内偏移。其他条目原样保留。
"""
import marshal
import struct
import zlib


def read_carchive(path):
    d = open(path, 'rb').read()
    i = d.find(b'MEI\x0c\x0b\x0a\x0b\x0e')
    if i < 0:
        raise ValueError('不是 PyInstaller 单文件程序')
    magic, pkg_len, toc_off, toc_len, pyver = struct.unpack_from('!8sIIII', d, i)
    overlay = i + 88 - pkg_len
    toc_abs = overlay + toc_off

    items = []
    off = toc_abs
    while off < toc_abs + toc_len:
        elen = struct.unpack_from('!I', d, off)[0]
        if elen == 0 or elen > 65535:
            break
        eoff, clen, ulen = struct.unpack_from('!III', d, off + 4)
        cflag = d[off + 16]
        typ = d[off + 17:off + 18]
        name = d[off + 18:off + elen].rstrip(b'\0').decode('utf-8', 'ignore')
        items.append(dict(name=name, off=eoff, clen=clen, ulen=ulen,
                          cflag=cflag, typ=typ, ent_off=off, ent_len=elen))
        off += elen

    return dict(data=d, cookie=i, overlay=overlay, items=items,
                toc_off=toc_off, toc_len=toc_len, pkg_len=pkg_len, pyver=pyver)


def replace_entry(exe_in, exe_out, entry_name, new_code_bytes):
    """替换包内指定条目（'s' 类型，marshal 的 code object）"""
    ar = read_carchive(exe_in)
    d = bytearray(ar['data'])
    overlay = ar['overlay']

    target = next((it for it in ar['items'] if it['name'] == entry_name), None)
    if target is None:
        raise ValueError(f'包内没有条目 {entry_name}')

    # 目标条目之后的所有条目都要移动（因为长度变了）
    after = [it for it in ar['items'] if it['off'] >= target['off']]
    before = [it for it in ar['items'] if it['off'] < target['off']]

    # 组装新的包数据
    new_data = bytearray()
    new_items = []
    for it in sorted(ar['items'], key=lambda x: x['off']):
        if it['name'] == entry_name:
            raw = new_code_bytes
            it = dict(it)
            it['clen'] = len(raw)
            it['ulen'] = len(raw)
            it['cflag'] = 0
        else:
            raw = bytes(d[overlay + it['off']: overlay + it['off'] + it['clen']])
        it['off'] = len(new_data)
        new_data += raw
        new_items.append(it)

    # 重建 TOC
    toc = bytearray()
    for it in sorted(new_items, key=lambda x: x['off']):
        name_b = it['name'].encode('utf-8')
        # PyInstaller 6.x 的 TOC 条目是固定槽位：18 字节头 + 名字 + 1 字节 NUL，
        # 再向上对齐到 16 字节的倍数
        ent_len = 18 + len(name_b) + 1
        ent_len = ((ent_len + 15) // 16) * 16
        toc += struct.pack('!IIIIBc', ent_len, it['off'], it['clen'], it['ulen'],
                           it['cflag'], it['typ'][:1])
        toc += name_b + b'\0' * (ent_len - 18 - len(name_b))

    # 包布局：prefix(bootloader) + 包数据 + TOC + cookie(88 字节)
    # cookie 在文件末尾，其位置由 pkg_len 决定：
    #   overlay_new = cookie_pos + 88 - pkg_len
    # 必须满足 overlay_new == len(prefix)，因此：
    #   cookie_pos = len(prefix) + pkg_len - 88
    # 而 pkg_len = len(包数据) + len(TOC)
    prefix = bytes(d[:overlay])
    new_pkg = bytes(new_data) + bytes(toc)
    # pkg_len 的定义包含末尾的 88 字节 cookie
    #   验证：原版 pkg_len == toc_off + toc_len + 88
    pkg_len = len(new_pkg) + 88
    cookie_pos = len(prefix) + pkg_len - 88
    # cookie 里 pkg_len / toc_off / toc_len 需要更新
    cookie = struct.pack('!8sIIII', b'MEI\x0c\x0b\x0a\x0b\x0e',
                         pkg_len, len(new_data), len(toc), ar['pyver'])
    cookie += b'python' + b'\0' * 58

    out = bytearray(prefix)
    out += new_pkg
    # 补齐到 cookie_pos
    if len(out) < cookie_pos:
        out += b'\0' * (cookie_pos - len(out))
    out += cookie
    # cookie 之后若有原文件剩余数据（一般没有），也保留
    tail_after = d[ar['cookie'] + 88:]
    out += tail_after

    open(exe_out, 'wb').write(bytes(out))
    return len(new_data), len(toc)


def build_hook_code(src):
    """把源码编译成 marshal 的 code object"""
    code = compile(src, '<hook>', 'exec')
    return marshal.dumps(code)
