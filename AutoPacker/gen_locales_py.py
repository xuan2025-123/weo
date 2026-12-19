# -*- coding: utf-8 -*-
"""从本目录 locales.json 生成 Python 版本地化资源模块 locales.py。
数据源自保持独立，不与 C++ 版耦合（C++ 版当前为 22 语言，Python 版为 23 语言含 ar-SA）。
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'locales.json')
DST = os.path.join(HERE, 'locales.py')

data = json.load(open(SRC, encoding='utf-8'))
assert len(data) == 23, len(data)

# Python 版新增字段（C++ 版未使用）：定时输入非法提示、关于菜单
EXTRA = {
    'zh-CN': ('定时设置无效：请输入数字', '关于'),
    'zh-TW': ('定時設定無效：請輸入數字', '關於'),
    'en-US': ('Invalid schedule: please enter numbers', 'About'),
    'en-GB': ('Invalid schedule: please enter numbers', 'About'),
    'es-ES': ('Programación no válida: introduzca números', 'Acerca de'),
    'es-419': ('Programación no válida: ingrese números', 'Acerca de'),
    'pt-PT': ('Agendamento inválido: introduza números', 'Acerca de'),
    'pt-BR': ('Agendamento inválido: insira números', 'Sobre'),
    'fr-FR': ('Planification invalide : veuillez saisir des nombres', 'À propos'),
    'fr-CA': ('Planification invalide : veuillez saisir des nombres', 'À propos'),
    'de-DE': ('Zeitplan ungültig: bitte Zahlen eingeben', 'Über'),
    'de-CH': ('Zeitplan ungültig: bitte Zahlen eingeben', 'Über'),
    'ja-JP': ('時刻設定が無効です。数字を入力してください', '情報'),
    'ru-RU': ('Недопустимое расписание: введите числа', 'О программе'),
    'ar-SA': ('جدول غير صالح: يرجى إدخال أرقام', 'حول'),
    'id-ID': ('Jadwal tidak valid: masukkan angka', 'Tentang'),
    'ms-MY': ('Jadual tidak sah: sila masukkan nombor', 'Perihal'),
    'ko-KR': ('예약 설정이 잘못되었습니다. 숫자를 입력하세요', '정보'),
    'it-IT': ('Pianificazione non valida: inserire numeri', 'Informazioni'),
    'nl-NL': ('Ongeldige planning: voer getallen in', 'Over'),
    'nl-BE': ('Ongeldige planning: voer getallen in', 'Over'),
    'vi-VN': ('Lịch không hợp lệ: vui lòng nhập số', 'Giới thiệu'),
    'pl-PL': ('Nieprawidłowy harmonogram: wprowadź liczby', 'Informacje'),
}
for e in data:
    e['err_time_invalid'], e['menu_about'] = EXTRA[e['tag']]

out = []
out.append('# -*- coding: utf-8 -*-')
out.append('"""AutoPacker 本地化资源表：23 种 BCP 47 语言，自动生成，请勿手工修改。"""')
out.append('')
out.append('FIELDS = ' + repr(list(data[0].keys())))
out.append('')
out.append('LOCALES = [')
for e in data:
    out.append('    {')
    for k, v in e.items():
        out.append('        %r: %r,' % (k, v))
    out.append('    },')
out.append(']')
out.append('')
out.append('BY_TAG = {e["tag"]: e for e in LOCALES}')
out.append('TAGS = [e["tag"] for e in LOCALES]')
out.append('')
# 系统 LCID -> BCP47 映射
out.append('LCID_MAP = {')
for e in data:
    out.append('    0x%s: %r,' % (e['lcid'], e['tag']))
out.append('    0x080A: "es-419",  # es-MX 回退到拉美西班牙语')
out.append('}')
out.append('')
# BCP47 语言回退链
out.append('FALLBACK = {')
out.append('    "zh-Hans": "zh-CN", "zh-Hant": "zh-TW", "zh": "zh-CN",')
out.append('    "en": "en-US", "es": "es-ES", "es-MX": "es-419", "es-419": "es-419",')
out.append('    "pt": "pt-PT", "fr": "fr-FR", "de": "de-DE", "ar": "ar-SA",')
out.append('    "id": "id-ID", "ms": "ms-MY", "ko": "ko-KR", "it": "it-IT",')
out.append('    "nl": "nl-NL", "vi": "vi-VN", "pl": "pl-PL", "ja": "ja-JP", "ru": "ru-RU",')
out.append('}')
out.append('')

with open(DST, 'w', encoding='utf-8') as f:
    f.write('\n'.join(out))
print('生成 %s：%d 语言 × %d 字段' % (DST, len(data), len(data[0])))
