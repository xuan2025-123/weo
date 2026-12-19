# -*- coding: utf-8 -*-
"""由 locales.json 生成 C# 的 Locales.cs(内嵌 23 语言表)与 AssemblyInfo.cs。"""
import json, os

ROOT = os.path.dirname(os.path.abspath(__file__))
D = json.load(open(os.path.join(ROOT, 'locales.json'), encoding='utf-8'))

KEYS = [k for k in D[0].keys() if k not in ('tag', 'lcid', 'name', 'rtl', 'font')]

def cs_str(s):
    out = '"'
    for ch in s:
        o = ord(ch)
        if ch == '\\': out += '\\\\'
        elif ch == '"': out += '\\"'
        elif ch == '\n': out += '\\n'
        elif ch == '\r': out += '\\r'
        elif ch == '\t': out += '\\t'
        elif o < 0x20 or o > 0x7e: out += '\\u%04x' % o
        else: out += ch
    return out + '"'

lines = []
lines.append('// 由 gen_sources.py 自动生成，请勿手工编辑')
lines.append('using System;')
lines.append('using System.Globalization;')
lines.append('using System.IO;')
lines.append('using Microsoft.Win32;')
lines.append('')
lines.append('namespace StartupManager')
lines.append('{')
lines.append('    public static class Loc')
lines.append('    {')
lines.append('        public const int Count = %d;' % len(D))
lines.append('        public static readonly string[] Tags = { %s };' %
             ', '.join(cs_str(x['tag']) for x in D))
lines.append('        public static readonly string[] Names = { %s };' %
             ', '.join(cs_str(x['name']) for x in D))
lines.append('        public static readonly bool[] Rtl = { %s };' %
             ', '.join(('true' if x['rtl'] else 'false') for x in D))
lines.append('        public static readonly string[] Fonts = { %s };' %
             ', '.join(cs_str(x.get('font', '') or 'Segoe UI') for x in D))
lines.append('        public static readonly string[] Keys = { %s };' %
             ', '.join(cs_str(k) for k in KEYS))
lines.append('')
lines.append('        // 每种语言一行, 字段顺序与 Keys 一致')
lines.append('        private static readonly string[][] Data = new string[][]')
lines.append('        {')
for x in D:
    vals = [cs_str(x[k]) for k in KEYS]
    lines.append('            new string[] { %s },  // %s' % (', '.join(vals), x['tag']))
lines.append('        };')
lines.append('')
lines.append('        public static int Current = 0;')
lines.append('')
lines.append('        public static string T(string key)')
lines.append('        {')
lines.append('            int idx = Array.IndexOf(Keys, key);')
lines.append('            if (idx < 0) return key;')
lines.append('            return Data[Current][idx];')
lines.append('        }')
lines.append('')
lines.append('        public static string Tag { get { return Tags[Current]; } }')
lines.append('        public static bool IsRtl { get { return Rtl[Current]; } }')
lines.append('        public static string Font { get { return Fonts[Current]; } }')
lines.append('')
lines.append('        // 语言标签归一化与回退')
lines.append('        private static readonly System.Collections.Generic.Dictionary<string, int> Index =')
lines.append('            BuildIndex();')
lines.append('')
lines.append('        private static System.Collections.Generic.Dictionary<string, int> BuildIndex()')
lines.append('        {')
lines.append('            var d = new System.Collections.Generic.Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);')
lines.append('            for (int i = 0; i < Tags.Length; i++) d[Tags[i]] = i;')
lines.append('            return d;')
lines.append('        }')
lines.append('')
lines.append('        public static int Resolve(string tag)')
lines.append('        {')
lines.append('            if (string.IsNullOrEmpty(tag)) return -1;')
lines.append('            tag = tag.Trim().Replace("_", "-");')
lines.append('            int i;')
lines.append('            if (Index.TryGetValue(tag, out i)) return i;')
lines.append('            // 回退表')
lines.append('            string low = tag.ToLowerInvariant();')
lines.append('            string fb = null;')
lines.append('            if (low.StartsWith("zh-hant") || low.StartsWith("zh-tw") || low.StartsWith("zh-hk")) fb = "zh-TW";')
lines.append('            else if (low.StartsWith("zh")) fb = "zh-CN";')
lines.append('            else if (low.StartsWith("es-mx") || low.StartsWith("es-419") || low.StartsWith("es-us")) fb = "es-419";')
lines.append('            else if (low.StartsWith("es")) fb = "es-ES";')
lines.append('            else if (low.StartsWith("pt-br")) fb = "pt-BR";')
lines.append('            else if (low.StartsWith("pt")) fb = "pt-PT";')
lines.append('            else if (low.StartsWith("fr-ca")) fb = "fr-CA";')
lines.append('            else if (low.StartsWith("fr")) fb = "fr-FR";')
lines.append('            else if (low.StartsWith("de-ch")) fb = "de-CH";')
lines.append('            else if (low.StartsWith("de")) fb = "de-DE";')
lines.append('            else if (low.StartsWith("en-gb")) fb = "en-GB";')
lines.append('            else if (low.StartsWith("en")) fb = "en-US";')
lines.append('            else if (low.StartsWith("ja")) fb = "ja-JP";')
lines.append('            else if (low.StartsWith("ru")) fb = "ru-RU";')
lines.append('            else if (low.StartsWith("ar")) fb = "ar-SA";')
lines.append('            else if (low.StartsWith("id")) fb = "id-ID";')
lines.append('            else if (low.StartsWith("ms")) fb = "ms-MY";')
lines.append('            else if (low.StartsWith("ko")) fb = "ko-KR";')
lines.append('            else if (low.StartsWith("it")) fb = "it-IT";')
lines.append('            else if (low.StartsWith("nl-be") || low.StartsWith("nl-bx")) fb = "nl-BE";')
lines.append('            else if (low.StartsWith("nl")) fb = "nl-NL";')
lines.append('            else if (low.StartsWith("vi")) fb = "vi-VN";')
lines.append('            else if (low.StartsWith("pl")) fb = "pl-PL";')
lines.append('            if (fb != null && Index.TryGetValue(fb, out i)) return i;')
lines.append('            return -1;')
lines.append('        }')
lines.append('')
lines.append('        public static void ApplyFont(System.Windows.Forms.Control c)')
lines.append('        {')
lines.append('            try { c.Font = new System.Drawing.Font(Font, 9F); } catch { }')
lines.append('        }')
lines.append('    }')
lines.append('}')
open(os.path.join(ROOT, 'Locales.cs'), 'w', encoding='utf-8-sig').write('\n'.join(lines))
print('wrote Locales.cs', len('\n'.join(lines)), 'chars,', len(KEYS), 'keys')
