#!/usr/bin/env python
"""修改 PyInstaller 包内 main 字节码：为 ctypes 版 FileAttrTool 换用内嵌图标

原理：
  1) 在模块级把 `if __name__ == '__main__':` 判断块等长替换为
     「构造图标加载器 -> 存为全局 APP_LOAD_ICON -> 调用 main()」
     （PyInstaller 下 __name__ 恒为 '__main__'，去掉该判断不影响行为）
  2) 在 FileAttrApp.create 中把
     `wc.hIcon = user32.LoadIconW(None, IDI_APPLICATION)`
     等长替换为 `wc.hIcon = APP_LOAD_ICON(32512)`

两处均为「字节数完全一致」的替换，不影响任何跳转、异常表与行号表。

关键约束（踩过的坑）：
  * Python 3.11+ 的 CALL n 栈布局是 [callable, self_or_NULL, args...]，
    调用前必须 PUSH_NULL。
  * CACHE 只能跟在特定指令后（LOAD_GLOBAL/LOAD_ATTR/CALL/COMPARE_OP/
    BINARY_OP/POP_JUMP_IF_FALSE 等），跟错位置会触发 "Executing a cache"
    致命错误。填充只能用「LOAD_CONST None; POP_TOP」这类无 CACHE 的指令。
  * co_code 长度一旦变化而 co_linetable 不同步，解释器会段错误。
  * ctypes 默认按 c_int 传参/返回，64 位下会截断 HANDLE 指针，
    GetModuleHandleW / LoadIconW 必须显式设置 argtypes 与 restype。
  * MAKE_FUNCTION 需要在外层 co_consts 中能找到 code 的 co_qualname 字符串。
"""
import marshal
import sys
import zlib
import dis
import opcode as op

sys.path.insert(0, r'C:\Users\XUAN\Documents\weo\cpp-env-check')
from pyi_archive import read_carchive

IDI_APPLICATION = 32512

MAKER_SRC = r"""
def _mk_app_icon_loader():
    import ctypes as _ct

    _k = _ct.windll.kernel32
    _u = _ct.windll.user32
    _k.GetModuleHandleW.argtypes = [_ct.c_void_p]
    _k.GetModuleHandleW.restype = _ct.c_void_p
    _u.LoadIconW.argtypes = [_ct.c_void_p, _ct.c_void_p]
    _u.LoadIconW.restype = _ct.c_void_p

    _hinst = _k.GetModuleHandleW(None)
    _orig = _u.LoadIconW
    _cache = {}
    try:
        import os as _os
        _p = r'C:////tmp////ft1_diag.txt'
        with open(_p, 'a') as _f:
            _f.write('maker entered, hinst=%r\n' % (_hinst,))
            _ic = _orig(_hinst, _ct.c_void_p(1))
            _f.write('icon1=%r\n' % (_ic,))
            _f.write('argtypes=%r\n' % (_orig.argtypes,))
    except Exception as _e:
        try:
            with open(r'C:////tmp////ft1_diag.txt', 'a') as _f:
                _f.write('ERR %r\n' % (_e,))
        except Exception:
            pass

    def _load_icon(h, n):
        try:
            if n == 32512:
                if 'h' not in _cache:
                    _cache['h'] = _orig(_hinst, _ct.c_void_p(1))
                if _cache['h']:
                    return _cache['h']
        except Exception:
            pass
        try:
            return _orig(h, n)
        except Exception:
            return 0

    return _load_icon
"""


def find_code(co, name):
    if co.co_name == name:
        return co
    for c in co.co_consts:
        if hasattr(c, 'co_name'):
            r = find_code(c, name)
            if r:
                return r
    return None


def patch_module_level(code, fn_idx, app_idx, main_idx):
    """等长替换模块级末尾的 if __name__ 判断块"""
    cc = bytearray(code.co_code)
    instrs = list(dis.get_instructions(code))

    start = None
    for ins in instrs:
        if ins.opname == 'LOAD_NAME' and ins.argrepr == '__name__':
            start = ins.offset
            break
    assert start is not None, '未找到 __name__ 比较'

    end = None
    for ins in instrs:
        if ins.opname == 'POP_TOP' and ins.offset > start:
            end = ins.offset + 2
            break
    assert end is not None, '未找到 POP_TOP'
    while end < len(cc) and cc[end] == op.opmap['RETURN_CONST']:
        end += 2
    span = end - start

    blk = bytearray()
    blk += bytes((op.opmap['LOAD_CONST'], fn_idx & 0xFF))
    blk += bytes((op.opmap['MAKE_FUNCTION'], 0))
    blk += bytes((op.opmap['PUSH_NULL'], 0))
    blk += bytes((op.opmap['CALL'], 0))
    blk += b'\x00' * 6
    blk += bytes((op.opmap['STORE_NAME'], app_idx & 0xFF))
    blk += bytes((op.opmap['LOAD_NAME'], main_idx & 0xFF))
    blk += bytes((op.opmap['PUSH_NULL'], 0))
    blk += bytes((op.opmap['CALL'], 0))
    blk += b'\x00' * 6
    blk += bytes((op.opmap['RETURN_VALUE'], 0))

    assert len(blk) == span, f'模块级新块长度 {len(blk)} != 原 {span}'
    cc[start:end] = blk
    print(f'  模块级等长替换 [{start},{end}) {span} 字节')
    return code.replace(co_code=bytes(cc))


def patch_create(code, app_idx):
    """等长替换 FileAttrApp.create 的图标加载"""
    cc = bytearray(code.co_code)
    consts = list(code.co_consts)
    instrs = list(dis.get_instructions(code))

    def cconst_idx(c):
        for i, k in enumerate(consts):
            if k == c and not hasattr(k, 'co_name'):
                return i
        consts.append(c)
        return len(consts) - 1

    li = None
    for i, ins in enumerate(instrs):
        if ins.opname == 'LOAD_ATTR' and ins.argrepr.startswith('LoadIconW'):
            li = i
            break
    assert li is not None, '未找到 LoadIconW'

    start = instrs[li - 1].offset
    call_i = li + 3
    assert instrs[call_i].opname == 'CALL', 'CALL 位置不符'
    end = instrs[call_i].offset + 2 + 6
    span = end - start

    new = bytearray()
    new += bytes((op.opmap['LOAD_GLOBAL'], app_idx & 0xFF))
    new += b'\x00' * 8
    new += bytes((op.opmap['LOAD_CONST'], cconst_idx(IDI_APPLICATION) & 0xFF))
    new += bytes((op.opmap['PUSH_NULL'], 0))
    new += bytes((op.opmap['CALL'], 1))
    new += b'\x00' * 6
    none_idx = cconst_idx(None)
    while len(new) + 4 <= span:
        new += bytes((op.opmap['LOAD_CONST'], none_idx & 0xFF))
        new += bytes((op.opmap['POP_TOP'], 0))
    assert len(new) == span, f'create 新序列长度 {len(new)} != 原 {span}'

    cc[start:end] = new
    print(f'  create 等长替换 [{start},{end}) {span} 字节')
    return code.replace(co_code=bytes(cc), co_consts=tuple(consts))


def patch_main(main_code):
    maker = compile(MAKER_SRC, '<mk>', 'exec')
    fn_code = find_code(maker, '_mk_app_icon_loader')
    assert fn_code is not None, '未找到 maker 函数'

    names = list(main_code.co_names)

    def name_idx(n):
        if n in names:
            return names.index(n)
        names.append(n)
        return len(names) - 1

    app_idx = name_idx('APP_LOAD_ICON')
    main_idx = name_idx('main')

    def walk(co, in_target=False):
        if in_target and co.co_name == 'create':
            return patch_create(co, app_idx)
        is_target = in_target or co.co_name == 'FileAttrApp'
        new_consts = []
        for c in co.co_consts:
            if hasattr(c, 'co_name'):
                new_consts.append(walk(c, is_target))
            else:
                new_consts.append(c)
        return co.replace(co_consts=tuple(new_consts))

    patched = walk(main_code)
    print(f'  walk 后: co_code={len(patched.co_code)} co_consts={len(patched.co_consts)}')

    fn_idx = len(patched.co_consts)
    final_consts = tuple(list(patched.co_consts) + [fn_code, fn_code.co_qualname])
    patched = patch_module_level(patched, fn_idx, app_idx, main_idx)
    patched = patched.replace(co_consts=final_consts, co_names=tuple(names))
    return patched


def main():
    exe_in = sys.argv[1]
    exe_out = sys.argv[2]

    ar = read_carchive(exe_in)
    d = ar['data']
    overlay = ar['overlay']

    item = next(it for it in ar['items'] if it['name'] == 'main')
    raw = d[overlay + item['off']: overlay + item['off'] + item['clen']]
    if item['cflag']:
        raw = zlib.decompress(raw)
    code = marshal.loads(raw)

    new_code = patch_main(code)
    new_bytes = marshal.dumps(new_code)
    print(f'main 字节码: {len(raw):,} -> {len(new_bytes):,} 字节')

    from pyi_archive import replace_entry
    pkg, toc = replace_entry(exe_in, exe_out, 'main', new_bytes)
    print(f'已写回: 包 {pkg:,} 字节, TOC {toc}')
    print(f'输出: {exe_out}')


if __name__ == '__main__':
    main()
