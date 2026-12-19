# -*- mode: python ; coding: utf-8 -*-
# PyInstaller spec for FileAttrTool (ctypes Win32 version, v1)
# 图标两条通道都要配置：
#   icon=...  -> exe 文件图标（资源管理器/任务栏）
#   datas=... -> 运行时可读的 ico（供 setWindowIcon/LoadImageW 使用）

a = Analysis(
    ['file_attr_tool.py'],
    pathex=[],
    binaries=[],
    datas=[('fileattr_v1.ico', '.')],
    hiddenimports=[],
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=[],
    noarchive=False,
)
pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    a.binaries,
    a.datas,
    [],
    name='FileAttrTool_new',
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=True,
    upx_exclude=[],
    runtime_tmpdir=None,
    console=False,
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch=None,
    version='version.txt',
    codesign_identity=None,
    entitlements_file=None,
    icon='fileattr_v1.ico',
)
