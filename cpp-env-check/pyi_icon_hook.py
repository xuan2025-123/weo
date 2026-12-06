#!/usr/bin/env python
"""为 PyInstaller 打包的 ctypes 版 FileAttrTool 注入图标 runtime hook

原理：PyInstaller 的 runtime hook 在 main 之前执行。
      在这里把 ctypes.windll.user32.LoadIconW 换成一个包装函数：
      当程序请求系统默认图标(IDI_APPLICATION)时，改为从 EXE 资源加载自定义图标。
      这样无需修改原始字节码，也无需反编译。
"""
import sys
import os

HOOK_SRC = r'''
# ---- 自定义应用图标（runtime hook）----
import ctypes as _ct

def _install_app_icon():
    try:
        import os as _os
        _os.makedirs(r'C://tmp', exist_ok=True)
        with open(r'C://tmp//hook_marker.txt', 'a', encoding='utf-8') as _f:
            _f.write('hook ran\n')
    except Exception:
        pass
    try:
        _k = _ct.windll.kernel32
        _u = _ct.windll.user32
        # 独立加载一份 user32，便于单独设置 argtypes（不影响其它调用）
        _u2 = _ct.WinDLL('user32', handle=_k.GetModuleHandleW('user32'))
        _u2.LoadIconW.argtypes = [_ct.c_void_p, _ct.c_void_p]
        _u2.LoadIconW.restype = _ct.c_void_p
        _load = _u2.LoadIconW

        # 当前 EXE 模块句柄（用于加载内嵌图标资源）
        _hinst = _k.GetModuleHandleW(None)
        _cache = {}

        def _LoadIconW(hInst, lpIconName):
            # IDI_APPLICATION = 32512：程序请求系统默认图标时改用内嵌的自定义图标
            try:
                if lpIconName == 32512 and _hinst:
                    if 'h' not in _cache:
                        _cache['h'] = _load(_hinst, _ct.c_void_p(1))
                    if _cache['h']:
                        return _cache['h']
            except Exception:
                pass
            try:
                return _load(hInst, lpIconName)
            except Exception:
                return 0

        # windll 的属性可写：设置后 main 中的 user32.LoadIconW 会取到新函数
        _u.LoadIconW = _LoadIconW
    except Exception:
        pass

_install_app_icon()
'''


def main():
    import sys
    import os
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from pyi_archive import replace_entry, build_hook_code

    src = sys.argv[1]
    dst = sys.argv[2]
    entry = sys.argv[3] if len(sys.argv) > 3 else 'pyi_rth_inspect'

    code_bytes = build_hook_code(HOOK_SRC)
    pkg_len, toc_len = replace_entry(src, dst, entry, code_bytes)
    print(f'已替换 {entry}: 包 {pkg_len:,} 字节, TOC {toc_len} 字节')
    print(f'输出: {dst}')


if __name__ == '__main__':
    main()
