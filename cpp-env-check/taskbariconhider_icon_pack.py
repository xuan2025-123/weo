#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""为 TaskbarIconHider.exe 添加图标并修复窗口/托盘图标加载。

步骤：
  1) 用 pe_replace_icon 注入标准 RT_ICON + RT_GROUP_ICON（保留 manifest）
  2) 在 .text 段尾部空位放入小助手：GetModuleHandleW(NULL) -> hInstance
  3) 把窗口类注册处的 LoadIconW(NULL, IDI_APPLICATION)
     改为 LoadIconW(hInstance, MAKEINTRESOURCE(1))
  4) 把托盘处的 LoadImageW(NULL, IDI_APPLICATION, ...)
     改为 LoadImageW(hInstance, MAKEINTRESOURCE(1), ...)
"""
import os
import sys
import struct

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pe_replace_icon import replace_icon

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORIGINAL = os.path.join(ROOT, '_backup', 'TaskbarIconHider_原版_36352.exe')
ICO = os.path.join(ROOT, 'cpp-env-check', 'icons', 'taskbariconhider.ico')
STAGED = os.path.join(ROOT, 'TaskbarIconHider.staged.exe')
TARGET = os.path.join(ROOT, 'TaskbarIconHider.exe')

IMAGE_BASE = 0x140000000
TEXT_VA = 0x140001000
TEXT_CAVE_RVA = 0x5D70           # .text 原始 raw 尾部有 144 字节空位
TEXT_NEW_VSIZE = 0x4E00           # 从 0x4D70 扩到 0x4E00，映射这段空位
HELPER_VA = IMAGE_BASE + TEXT_CAVE_RVA
IAT_GETMODULEHANDLEW = 0x140113598

SITE_TRAY = 0x140001B43
ORIG_TRAY = bytes.fromhex('31c948b8010000002700000048895c243841b801000000ba007f0000')
SITE_CLASS = 0x140001C4B
ORIG_CLASS = bytes.fromhex('ba007f000031c94889842488000000')


def u16(d, o):
    return struct.unpack_from('<H', d, o)[0]


def u32(d, o):
    return struct.unpack_from('<I', d, o)[0]


def section_table(d):
    pe = u32(d, 0x3C)
    coff = pe + 4
    nsec = u16(d, coff + 2)
    optsz = u16(d, coff + 16)
    return coff + 20 + optsz, nsec


def rva_to_off(d, rva):
    sec_off, nsec = section_table(d)
    for i in range(nsec):
        o = sec_off + i * 40
        va = u32(d, o + 12)
        vsz = u32(d, o + 8)
        rsz = u32(d, o + 16)
        raw = u32(d, o + 20)
        if va <= rva < va + max(vsz, rsz):
            return raw + (rva - va)
    raise ValueError(f'RVA {rva:#x} 不在任何节内')


def patch_va(d, va, old, new):
    off = rva_to_off(d, va - IMAGE_BASE)
    actual = bytes(d[off:off + len(old)])
    if actual != old:
        raise RuntimeError(f'{va:#x} 字节不匹配：期望 {old.hex()}，实际 {actual.hex()}')
    d[off:off + len(new)] = new
    print(f'  补丁 {va:#x}: {len(old)} -> {len(new)} 字节')


def build_helper():
    # xor ecx,ecx; call GetModuleHandleW; mov edx,1; mov rcx,rax; ret
    disp = IAT_GETMODULEHANDLEW - (HELPER_VA + 8)
    return (bytes.fromhex('31c9')
            + b'\xff\x15' + struct.pack('<i', disp)
            + bytes.fromhex('ba010000004889c1c3'))


def main():
    if not os.path.exists(ORIGINAL):
        raise SystemExit(f'缺少原版备份: {ORIGINAL}')

    print('[1/2] 注入图标资源...')
    if not replace_icon(ORIGINAL, ICO, STAGED, 1):
        raise SystemExit('图标注入失败')

    print('[2/2] 修复窗口与托盘图标加载...')
    d = bytearray(open(STAGED, 'rb').read())

    helper = build_helper()
    cave_off = rva_to_off(d, TEXT_CAVE_RVA)
    if any(d[cave_off:cave_off + len(helper)]):
        raise RuntimeError(f'代码空位 {HELPER_VA:#x} 非空，拒绝覆盖')
    d[cave_off:cave_off + len(helper)] = helper

    sec_off, nsec = section_table(d)
    text_sec = None
    for i in range(nsec):
        o = sec_off + i * 40
        if bytes(d[o:o + 8]).rstrip(b'\0') == b'.text':
            text_sec = o
            break
    if text_sec is None:
        raise RuntimeError('未找到 .text 节')
    struct.pack_into('<I', d, text_sec + 8, TEXT_NEW_VSIZE)

    rel_tray = struct.pack('<i', HELPER_VA - (SITE_TRAY + 5))
    new_tray = (b'\xe8' + rel_tray
                + ORIG_TRAY[2:12]                     # 保留原 movabs rax 指令
                + bytes.fromhex('48895c243841b801000000')
                + b'\x90\x90')
    patch_va(d, SITE_TRAY, ORIG_TRAY, new_tray)

    # 新的 8 字节 mov [rsp+88h],rax 在前，call 位于 SITE_CLASS + 8，
    # 其下一条指令地址为 SITE_CLASS + 13（rel32 相对该地址计算）
    rel_class = struct.pack('<i', HELPER_VA - (SITE_CLASS + 13))
    new_class = (ORIG_CLASS[7:15]                     # 先保存 LoadCursorW 返回值到 hCursor
                 + b'\xe8' + rel_class
                 + b'\x90\x90')
    patch_va(d, SITE_CLASS, ORIG_CLASS, new_class)

    open(STAGED, 'wb').write(bytes(d))
    os.replace(STAGED, TARGET)
    print(f'完成: {TARGET} ({os.path.getsize(TARGET):,} 字节)')


if __name__ == '__main__':
    main()
