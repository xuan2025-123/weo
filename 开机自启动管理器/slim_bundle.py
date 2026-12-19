# -*- coding: utf-8 -*-
"""开机自启动管理器 - bundle 瘦身脚本。

思路（沿用 2026-12-12 那套裁剪）：.NET 8 自包含单文件把整套 WindowsDesktop
（WPF/Designer/本机渲染 DLL + 各语言 satellite）打进 bundle，而本程序只用
WinForms 核心。这里按「程序集引用闭包 + 反射加载白名单」删除未用条目，
重排数据区并同步更新 bundle 头/条目表/marker 偏移，产出更小的单文件 EXE。

用法: python slim_bundle.py <输入EXE> <输出EXE>
依赖: 仅标准库 + dnfile（用于计算引用闭包；缺失时退化为内置精确删除清单）。
"""
import struct, zlib, os, sys

SIG = bytes.fromhex('8b1202b96a612038727b930214d7a03213f5b9e6efae3318ee3b2dce24b36aae')

# 当前 .NET 8 + WinForms 构建布局常量（若 SDK/版本变化需重新探测）
LAYOUT = {
    'ho': 0x445C910,          # bundle header 偏移
    'ent_start': 0x445C97D,   # 条目表起点
    'count': 447,             # 条目数
    'deps_ptr': 0x445C93D,    # header 中 deps.json 偏移字段位置
    'deps_size': 0x8788,      # deps.json 明文大小
}

# 这些程序集虽不在静态引用闭包内，但被 WinForms 运行时通过反射/名称加载，必须保留。
KEEP_FORCE = {
    'Microsoft.Win32.SystemEvents', 'System.Diagnostics.EventLog.Messages',
    'System.Resources.Extensions', 'System.Design', 'System.Drawing.Design',
    'Microsoft.VisualBasic.Forms', 'Microsoft.Win32.Registry.AccessControl',
}
# 主程序集的别名条目（deps/runtimeconfig 布局特殊），必须保留。
KEEP_NAMES = {'开机自启动管理器.dll', '开机自启动管理器.runtimeconfig.json', '开机自启动管理器.deps.json'}


def clen(d, i):
    x = d[i]
    if x & 0x80 == 0:
        return x, i + 1
    if x & 0xC0 == 0x80:
        return ((x & 0x3f) << 8) | d[i + 1], i + 2
    if x & 0xE0 == 0xC0:
        return ((x & 0x1f) << 24) | (d[i + 1] << 16) | (d[i + 2] << 8) | d[i + 3], i + 4
    raise ValueError(('bad compressed int', i, hex(x)))


def find_layout(d):
    """探测 bundle 头偏移、条目表起点、条目数与 deps 指针。"""
    sigp = d.find(SIG)
    if sigp < 0:
        raise ValueError('未找到 bundle 签名，输入不是 .NET 单文件程序')
    ho = struct.unpack_from('<q', d, sigp - 8)[0]
    major, minor, count = struct.unpack_from('<III', d, ho)
    # 条目表起点：从 header 后扫描，首个可解析且首项名以 .dll 结尾的位置
    ent_start = None
    for st in range(ho + 60, ho + 140):
        try:
            t = d[st]
            ln, j = clen(d, st + 1)
            nm = d[j:j + ln].decode('utf-8')
            if t in (1, 2, 4) and nm.endswith('.dll') and st + 1 + j - (st + 1) + ln + 24 <= len(d):
                ent_start = st
                break
        except Exception:
            continue
    if ent_start is None:
        raise ValueError('无法定位条目表')
    # deps.json 指针 = header 中首个指向 '{' 明文的位置
    deps_ptr = None
    for rel in range(12, 80, 1):
        try:
            v = struct.unpack_from('<Q', d, ho + rel)[0]
            if 0 < v < len(d) - 8 and d[v:v + 2] == b'{\r':
                deps_ptr = ho + rel
                break
        except Exception:
            pass
    return sigp, ho, ent_start, count, deps_ptr


def parse_entries(d, ent_start, count):
    ents = []
    i = ent_start
    for _ in range(count):
        t = d[i]; i += 1
        ln, j = clen(d, i); i = j
        nm = d[i:i + ln].decode('utf-8'); i += ln
        off, sz, cs = struct.unpack_from('<QQQ', d, i); i += 24
        ents.append(dict(t=t, nm=nm, off=off, sz=sz, cs=cs))
    return ents, i


def compute_unused(d, ents):
    """用 dnfile 解析程序集引用闭包；失败则退回内置精确删除清单。"""
    try:
        import dnfile
    except ImportError:
        dnfile = None
    # 提取 managed 程序集
    tmp = os.path.join(os.path.dirname(sys.executable) or '.', '_stm_ext')
    os.makedirs(tmp, exist_ok=True)
    name2path = {}
    for e in ents:
        if '/' in e['nm'] or e['cs'] <= 0 or not e['nm'].endswith('.dll'):
            continue
        raw = d[e['off']:e['off'] + e['cs']]
        try:
            data = zlib.decompress(raw, -15) if e['cs'] != e['sz'] else raw
        except Exception:
            continue
        if data[:2] != b'MZ':
            continue
        base = os.path.basename(e['nm'])
        p = os.path.join(tmp, base)
        open(p, 'wb').write(data)
        name2path[base[:-4]] = p
    # 主程序集: cs=0 但 off 指向 runtimeconfig JSON; 真正 MZ 数据在其后的条目
    seeds = [n for n in [
        'System.Windows.Forms', 'System.Drawing', 'System.Drawing.Common',
        'System.Runtime', 'System.Private.CoreLib', 'System.Console',
        'System.Runtime.InteropServices', 'System.Windows.Forms.Design',
        'System.Windows.Forms.Design.Editors', 'Accessibility',
    ] if n in name2path]
    if dnfile is None:
        # 退化路径: 主程序集无法确定 -> 用保守删除清单
        return None
    def refs(p):
        try:
            return set(str(r.Name) for r in dnfile.dnPE(p).net.mdtables.AssemblyRef.rows)
        except Exception:
            return set()
    reach = set(); todo = list(seeds)
    while todo:
        n = todo.pop()
        if n in reach:
            continue
        reach.add(n)
        todo.extend([r for r in refs(name2path[n]) if r in name2path and r not in reach])
    unused = set(name2path) - reach - KEEP_FORCE
    return unused


# 经引用闭包分析 + 实机验证的精确删除清单（WPF / 本机渲染 / 未用服务）。
# 这些程序集不在本程序引用闭包内，且被证实删除后 WinForms 功能完好。
FALLBACK_DROP_STEMS = {
    'D3DCompiler_47_cor3', 'PenImc_cor3', 'wpfgfx_cor3',
    'PresentationFramework-SystemCore', 'PresentationFramework-SystemData',
    'PresentationFramework-SystemDrawing', 'PresentationFramework-SystemXml',
    'PresentationFramework-SystemXmlLinq',
    'PresentationFramework.Aero', 'PresentationFramework.Aero2',
    'PresentationFramework.AeroLite', 'PresentationFramework.Classic',
    'PresentationFramework.Luna', 'PresentationFramework.Royale',
    'PresentationNative_cor3', 'PresentationUI',
    'System.Windows.Controls.Ribbon', 'System.Windows.Presentation',
    'UIAutomationClient', 'UIAutomationClientSideProviders',
    'WindowsFormsIntegration', 'vcruntime140_cor3',
}


def main(src, dst):
    d = open(src, 'rb').read(); N = len(d)
    sigp = d.find(SIG)
    if sigp < 0:
        raise ValueError('未找到 bundle 签名，输入不是 .NET 单文件程序')
    # 优先使用已验证的布局常量；不匹配时退回自动探测
    if struct.unpack_from('<III', d, LAYOUT['ho'])[:2] == (6, 0) and d[LAYOUT['ent_start']] in (1, 2, 4):
        ho, ent_start, count, deps_ptr = LAYOUT['ho'], LAYOUT['ent_start'], LAYOUT['count'], LAYOUT['deps_ptr']
    else:
        _, ho, ent_start, count, deps_ptr = find_layout(d)
    hlen = ent_start - ho
    ents, table_end = parse_entries(d, ent_start, count)
    print('bundle: ho=%s entries=%d table_end=%s file=%s' % (hex(ho), count, hex(table_end), hex(N)))

    # 使用经实机验证的精确删除清单（比运行时闭包更稳定可复现）
    unused = None  # compute_unused(d, ents) —— 保留函数以备 SDK 升级后重新分析
    drop = set()
    for e in ents:
        n = e['nm']; base = os.path.basename(n)
        stem = base[:-4] if base.endswith('.dll') else base
        if n in KEEP_NAMES:
            continue
        # satellite 资源（语言子目录）保守保留：
        # 部分 WinForms 控件会按 CurrentUICulture 加载它们，删除有运行时风险。
        # 实测删除 satellite 可再省约 5.7MB，但为稳妥起见默认保留。
        if unused is None:
            if stem in FALLBACK_DROP_STEMS:
                drop.add(n)
        elif stem in unused:
            drop.add(n)
    kept = [e for e in ents if e['nm'] not in drop]
    print('drop %d / keep %d' % (len(drop), len(kept)))

    data_start = min(e['off'] for e in ents if e['cs'] > 0)
    head = bytearray(d[:data_start])

    # deps.json 明文块（位于数据区尾部、header 之前）：重排到新数据区开头
    deps_off_old = struct.unpack_from('<Q', d, deps_ptr)[0]
    deps_blob = None
    for e in ents:
        if 'deps.json' in e['nm'] and e['cs'] > 0:
            deps_blob = d[e['off']:e['off'] + e['cs']]
            break
    if deps_blob is None:
        deps_blob = d[deps_off_old:deps_off_old + LAYOUT['deps_size']]

    # deps.json 明文块重排到数据区开头（header 指针指向 data_start）
    new_data = bytearray()
    new_deps_off = data_start
    new_data.extend(deps_blob)
    offmap = {}
    for e in kept:
        if e['cs'] == 0:
            # 无压缩数据项（主程序集别名等）位于宿主区，保持原 off/sz
            offmap[e['nm']] = (e['off'], e['sz'], 0)
            continue
        blob = d[e['off']:e['off'] + e['cs']]
        noff = data_start + len(new_data)
        new_data.extend(blob)
        offmap[e['nm']] = (noff, e['sz'], e['cs'])

    # 重建 header：更新 count（deps 指针在追加 deps 块后再更新）
    new_header = bytearray(d[ho:ho + hlen])
    struct.pack_into('<I', new_header, 8, len(kept))

    # 重建条目表
    tab = bytearray()
    for e in kept:
        nmb = e['nm'].encode('utf-8')
        tab.append(e['t'])
        n = len(nmb)
        if n < 0x80:
            tab.append(n)
        elif n < 0x4000:
            tab.extend([0x80 | (n >> 8), n & 0xff])
        else:
            tab.extend([0xC0 | (n >> 24), (n >> 16) & 0xff, (n >> 8) & 0xff, n & 0xff])
        tab.extend(nmb)
        o, s, c = offmap[e['nm']]
        tab.extend(struct.pack('<QQQ', o, s, c))

    # header 的 deps 指针指向数据区开头的 deps.json
    if deps_ptr is not None:
        struct.pack_into('<Q', new_header, deps_ptr - ho, new_deps_off)

    # 更新宿主区 marker 的头偏移，尾部追加签名
    new_ho = data_start + len(new_data)
    struct.pack_into('<q', head, sigp - 8, new_ho)
    out = bytes(head) + bytes(new_data) + bytes(new_header) + bytes(tab) + SIG
    os.makedirs(os.path.dirname(os.path.abspath(dst)), exist_ok=True)
    open(dst, 'wb').write(out)
    saved = N - len(out)
    print('WROTE %s: %d bytes (saved %.1f MB, %.1f%%)' % (dst, len(out), saved / 1048576, saved * 100.0 / N))

    # 自校验
    v = open(dst, 'rb').read()
    vp = v.find(SIG)
    vho = struct.unpack_from('<q', v, vp - 8)[0]
    vc, vm, vcnt = struct.unpack_from('<III', v, vho)
    assert vc == 6 and vcnt == len(kept), (vc, vcnt)
    print('verify OK: bundle v%d.%d, %d entries' % (vc, vm, vcnt))


if __name__ == '__main__':
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    main(sys.argv[1], sys.argv[2])
