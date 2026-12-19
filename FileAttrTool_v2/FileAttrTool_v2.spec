# -*- mode: python ; coding: utf-8 -*-

a = Analysis(
    ['file_attr_tool_pyqt.py'],
    pathex=[],
    binaries=[],
    # 关键：把图标文件作为数据打包进去，运行时 setWindowIcon 才能读到
    datas=[('fileattr_v2.ico', '.')],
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
    name='FileAttrTool_v2_new',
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
    # 23 语言版本资源：CompanyName/Author=Xuanhhx，Comments/PrivateBuild=仓库链接
    version='version.txt',
    codesign_identity=None,
    entitlements_file=None,
    # 关键：exe 文件图标（资源管理器显示）
    icon='fileattr_v2.ico',
)
