#!/usr/bin/env python
"""把原始 PyInstaller EXE 追加到启动壳后面，并写入 16 字节尾部索引。"""
import struct
import sys

MAGIC = 0x43544D4C41554E43

launcher, original, out = sys.argv[1:4]
base = open(launcher, 'rb').read()
payload = open(original, 'rb').read()
tail = struct.pack('<QQ', MAGIC, len(payload))
with open(out, 'wb') as f:
    f.write(base)
    f.write(payload)
    f.write(tail)
print(f'启动壳 {len(base):,} + 原程序 {len(payload):,} -> {out} ({len(base)+len(payload)+len(tail):,} 字节)')
