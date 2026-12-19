#!/usr/bin/env bash
# 构建 AutoPacker Python 单文件版（23 语言 + RTL）
# 用法: bash build_autopacker_py.sh
set -euo pipefail

SRC_DIR="C:/Users/XUAN/Documents/weo/AutoPacker"
BUILD_DIR="C:/tmp/ap_pybuild"
ICON="$SRC_DIR/autopacker.ico"
# 必须用带完整 tkinter+Tcl 数据的 Python 3.13（与原版 pyver 313 一致）。
# WorkBuddy 隔离的 3.13 无 tkinter；pythoncore 3.15 用 zipfs 内嵌 Tcl，
# PyInstaller 6.22.3 无法收集，打包后 GUI 卡死。loomy 的 3.13.13 是完整发行版。
PY="/c/Users/XUAN/.loomy/runtimes/python/readonly/python-3.13.13-20260510-win32-x64-aeba284d6724adefad2ce2ef9150447d0c6e0c0bc54de91a6e7d14d21466114b/python.exe"

echo "=== 1. 生成语言资源 ==="
python3 "$SRC_DIR/gen_locales_py.py"

echo "=== 2. 清理构建目录 ==="
rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"

echo "=== 3. PyInstaller 打包（ASCII 路径） ==="
"$PY" -m PyInstaller \
  --onefile \
  --noconsole \
  --name AutoPacker \
  --icon "$ICON" \
  --distpath "$BUILD_DIR/dist" \
  --workpath "$BUILD_DIR/work" \
  --specpath "$BUILD_DIR" \
  --hidden-import tkinter \
  --hidden-import tkinter.ttk \
  --hidden-import tkinter.filedialog \
  --hidden-import tkinter.messagebox \
  --add-data "$ICON;." \
  --clean \
  "$SRC_DIR/main.py"

echo "=== 4. 复制产物到产品目录 ==="
cp -f "$BUILD_DIR/dist/AutoPacker.exe" "$SRC_DIR/AutoPacker.exe"

echo "=== 5. 校验 ==="
ls -la "$SRC_DIR/AutoPacker.exe"
python3 -c "
d=open(r'$SRC_DIR/AutoPacker.exe','rb').read()
print('size:',len(d))
for n in [b'Xuanhhx', b'https://github.com/xuanhhx/autopacker']:
    print(n.decode(), 'count', d.count(n))
"
echo "构建完成"
