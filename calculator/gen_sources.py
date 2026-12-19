#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""由 locales.json 生成 calculator/Locales.h 与 calculator/calculator.rc。
所有宽字符串以 \\uXXXX 转义输出，避免依赖编译器/资源的源码字符集。
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
AUTHOR = 'Xuanhhx'
REPO = 'https://github.com/xuanhhx/calculator'
VERSION = '1, 0, 0, 0'
VERSION_STR = '1.0.0.0'

FIELDS = [
    'tag', 'name', 'title', 'm_lang', 'm_auto', 'm_help', 'm_about',
    'm_github', 'm_copy', 'm_exit', 'm_ontop', 'mode_std',
    'e_syntax', 'e_paren', 'e_divzero', 'e_overflow',
    'a_title', 'a_desc', 'a_author', 'a_repo', 'a_ok',
    't_clear', 't_back', 't_neg', 't_dec',
    'hist_title', 'hist_clear', 'hist_empty', 'mem_title',
    'calc_group', 'conv_group', 'mode_sci', 'mode_prog', 'mode_date',
    'conv_currency', 'conv_volume', 'conv_length', 'conv_weight', 'conv_temp',
    'conv_energy', 'conv_area', 'conv_speed', 'conv_time', 'conv_power',
    'conv_data', 'conv_pressure', 'conv_angle',
    'lbl_from', 'lbl_to', 'lbl_days', 'lbl_hint', 'lbl_calc',
    'fx_live', 'fx_loading', 'fx_cached', 'fx_offline', 'fx_refresh', 'fx_date',
    'dec', 'grp',
]


def wlit(s: str) -> str:
    out = ['L"']
    for ch in s:
        o = ord(ch)
        if ch == '\\':
            out.append('\\\\')
        elif ch == '"':
            out.append('\\"')
        elif 0x20 <= o <= 0x7E:
            out.append(ch)
        elif o <= 0xFFFF:
            out.append('\\u%04X' % o)
        else:
            # surrogate pair
            o -= 0x10000
            hi = 0xD800 + (o >> 10)
            lo = 0xDC00 + (o & 0x3FF)
            out.append('\\u%04X\\u%04X' % (hi, lo))
    out.append('"')
    return ''.join(out)


def rc_str(s: str) -> str:
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def gen_header(data, out_dir):
    lines = [
        '#pragma once',
        '// Auto-generated from locales.json by gen_sources.py - do not edit',
        '#include <windows.h>',
        '',
        'struct LocaleInfo {',
    ]
    lines += ['    LPCWSTR %s;' % f for f in FIELDS]
    lines += [
        '    WORD    lcid;',
        '    BOOL    rtl;',
        '};',
        '',
        'static const LocaleInfo g_locales[] = {',
    ]
    for d in data:
        vals = ', '.join(wlit(d[f]) for f in FIELDS)
        lines.append('    { %s, 0x%s, %s },' % (vals, d['lcid'], 'TRUE' if d['rtl'] else 'FALSE'))
    lines.append('};')
    lines.append('static const int g_localeCount = sizeof(g_locales) / sizeof(g_locales[0]);')
    lines.append('')
    lines.append('static const wchar_t APP_AUTHOR[] = %s;' % wlit(AUTHOR))
    lines.append('static const wchar_t APP_REPO[]   = %s;' % wlit(REPO))
    lines.append('')
    p = os.path.join(out_dir, 'Locales.h')
    open(p, 'w', encoding='ascii').write('\n'.join(lines) + '\n')
    return p


def gen_rc(data, ico_rc_path, out_dir):
    # 去重 LCID（es-419 与 es-ES 共用 0C0A）
    seen = set()
    blocks = []
    trans = []
    for d in data:
        lcid = d['lcid']
        if lcid in seen:
            continue
        seen.add(lcid)
        trans.append('0x%s, 1200' % lcid)
        bl = ['    BLOCK "%s-1200"' % lcid, '    BEGIN']
        def kv(k, v):
            bl.append('        VALUE %s, %s' % (rc_str(k), rc_str(v)))
        kv('CompanyName', AUTHOR)
        kv('FileDescription', d['title'])
        kv('FileVersion', VERSION_STR)
        kv('InternalName', 'Calculator')
        kv('LegalCopyright', 'Copyright (C) %s' % AUTHOR)
        kv('OriginalFilename', 'calculator.exe')
        kv('ProductName', d['title'])
        kv('ProductVersion', VERSION_STR)
        kv('Author', AUTHOR)
        kv('Comments', REPO)
        kv('PrivateBuild', REPO)
        bl.append('    END')
        blocks.append('\n'.join(bl))

    rc = [
        '#pragma code_page(65001)',
        '#include <winver.h>',
        '',
        'VS_VERSION_INFO VERSIONINFO',
        ' FILEVERSION %s' % VERSION,
        ' PRODUCTVERSION %s' % VERSION,
        ' FILEFLAGSMASK 0x3fL',
        ' FILEFLAGS 0x0L',
        ' FILEOS 0x40004L',
        ' FILETYPE 0x1L',
        ' FILESUBTYPE 0x0L',
        'BEGIN',
        '    BLOCK "StringFileInfo"',
        '    BEGIN',
        '\n'.join(blocks),
        '    END',
        '    BLOCK "VarFileInfo"',
        '    BEGIN',
        '        VALUE "Translation", ' + ', '.join(trans),
        '    END',
        'END',
        '',
        '',
    ]
    # 合并图标资源片段
    if ico_rc_path and os.path.exists(ico_rc_path):
        rc.append(open(ico_rc_path, encoding='utf-8').read())
    p = os.path.join(out_dir, 'calculator.rc')
    # UTF-8 + code_page(65001)，windres 正确转换为 Unicode 资源
    open(p, 'wb').write(('\r\n'.join(rc) + '\r\n').encode('utf-8'))
    return p, len(seen)


if __name__ == '__main__':
    out_dir = HERE
    ico_rc = None
    if len(sys.argv) >= 3 and sys.argv[1] == '--ico':
        ico_rc = sys.argv[2]
        out_dir = sys.argv[3] if len(sys.argv) >= 4 else HERE
    data = json.load(open(os.path.join(HERE, 'locales.json'), encoding='utf-8'))
    h = gen_header(data, out_dir)
    r, n = gen_rc(data, ico_rc, out_dir)
    print('生成:', h)
    print('生成:', r, '(%d 组版本语言块)' % n)
