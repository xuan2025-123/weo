# -*- mode: python ; coding: utf-8 -*-

# ============ 瘦身裁剪 ============
# 程序只使用 QtWidgets / QtGui / QtCore（QFileDialog、QMessageBox、QDesktopServices），
# 完全不用 QML / Quick / Network / WebSockets / OpenGL / DBus / Svg。
# 原包把整套 Qt 运行时（含 7.4MB 软件 OpenGL、QML/Quick、全部翻译文件）都塞了进来，
# 这里按“实际引用闭包”裁剪，只保留运行必需的 DLL 与 3 个插件。
_DROP_BASENAMES = {
    'opengl32sw.dll', 'd3dcompiler_47.dll', 'libglesv2.dll', 'libegl.dll',
    'qt5quick.dll', 'qt5qml.dll', 'qt5qmlmodels.dll',
    'qt5network.dll', 'libcrypto-3-x64.dll', 'libssl-3-x64.dll',
    'qt5dbus.dll', 'qt5svg.dll', 'qt5websockets.dll',
}
_KEEP_PLUGINS = {
    'qwindows.dll',            # Windows 平台插件（必需）
    'qwindowsvistastyle.dll',  # 默认 Vista 样式
    'qico.dll',                # 窗口图标 .ico 加载
}


def _slim_binaries(toc):
    kept = []
    for item in toc:
        name = item[0].replace('/', '\\').lower()
        base = name.rsplit('\\', 1)[-1]
        if base in _DROP_BASENAMES:
            continue
        if '\\plugins\\' in name and base not in _KEEP_PLUGINS:
            continue
        # Qt 自带翻译：程序自带 23 语言 i18n，且 Qt 翻译按系统 locale 加载
        # 会与用户选择的语言冲突，全部剔除。
        if name.endswith('.qm') or '\\translations\\' in name:
            continue
        kept.append(item)
    return kept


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
    excludes=['PyQt5.QtQuick', 'PyQt5.QtQml', 'PyQt5.QtNetwork',
              'PyQt5.QtSvg', 'PyQt5.QtDBus', 'PyQt5.QtWebSockets'],
    noarchive=False,
)
a.binaries = _slim_binaries(a.binaries)
# Qt 翻译文件被 hook 归到 datas（类型码 DATA），必须一并裁剪
a.datas = _slim_binaries(a.datas)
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
