#!/usr/bin/env python
"""从 ResMap.h 生成资源脚本

ResMap.h 是「资源 ID -> 运行时相对路径」的映射表，由本脚本消费。
直接从映射表生成 .rc 资源行，可保证：
  * 资源 ID 与运行时释放的文件路径严格一一对应（不依赖目录排序推断）
  * 缺失文件会被立即发现，而不是静默打出缺资源的 EXE

用法: resmap_build.py <ResMap.h> <资源根目录> <输出.rc片段>
"""
import re
import sys
import os

ENTRY_RE = re.compile(r'\{\s*(\d+)\s*,\s*L"((?:[^"\\]|\\.)*)"\s*\}')


def unescape_cpp(s):
    """把 C++ 宽字符串字面量还原成真实字符"""
    out = []
    i = 0
    while i < len(s):
        c = s[i]
        if c == '\\' and i + 1 < len(s):
            nxt = s[i + 1]
            if nxt == 'u' and i + 5 < len(s):
                try:
                    cp = int(s[i + 2:i + 6], 16)
                    out.append(chr(cp))
                    i += 6
                    continue
                except ValueError:
                    pass
            out.append(nxt)
            i += 2
            continue
        out.append(c)
        i += 1
    return ''.join(out)


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        return 1
    resmap_path, root, out_rc = sys.argv[1], sys.argv[2], sys.argv[3]

    text = open(resmap_path, encoding='utf-8').read()
    entries = ENTRY_RE.findall(text)
    if not entries:
        print(f'错误：{resmap_path} 中未解析到任何条目')
        return 1

    lines = []
    missing = []
    for id_str, raw_path in entries:
        rid = int(id_str)
        rel = unescape_cpp(raw_path)
        src = os.path.join(root, rel.replace('/', os.sep))
        if not os.path.isfile(src):
            missing.append((rid, rel))
            continue
        # 资源路径用正斜杠更稳妥（windres 接受）
        lines.append(f'{rid} 10 "{src.replace(os.sep, "/")}"')

    if missing:
        print(f'错误：{len(missing)} 个资源文件缺失：')
        for rid, rel in missing[:10]:
            print(f'   id={rid}  {rel}')
        return 1

    with open(out_rc, 'w', encoding='utf-8') as f:
        f.write('#include <windows.h>\n')
        f.write('\n'.join(lines))
        f.write('\n')

    print(f'    资源映射: {len(lines)} 项 (ID {entries[0][0]}..{entries[-1][0]})')
    return 0


if __name__ == '__main__':
    sys.exit(main())
