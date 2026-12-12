#!/usr/bin/env bash
# Python 版右键菜单管理器：图标启动壳构建脚本
#
# 产物：weo/右键菜单管理/右键菜单管理.exe（单文件，内嵌原 PyInstaller 程序 + 新图标）
# 原始 Python EXE 备份：weo/cpp-env-check/vendor/右键菜单管理_original.exe
set -e

ROOT="C:/Users/XUAN/Documents/weo"
CPP="$ROOT/cpp-env-check"
PROD="$ROOT/右键菜单管理"
WINLIB="C:/Users/XUAN/DevTools/winlibs-gcc16/mingw64/bin"
PY="$(command -v python)"
BUILD="C:/tmp/cm_py_build"
ORIG="$CPP/vendor/右键菜单管理_original.exe"

export PATH="$WINLIB:$PATH"
GXX="$WINLIB/g++.exe"
WINDRES="$WINLIB/windres.exe"

if [ ! -f "$ORIG" ]; then
  echo "缺少原程序备份：$ORIG" >&2
  exit 1
fi

echo "==> 1/5 准备 ASCII 构建目录"
rm -rf "$BUILD"
mkdir -p "$BUILD"
cp "$CPP/ctxmenu_launcher.cpp" "$BUILD/app.cpp"

echo "==> 2/5 生成多尺寸 ICO"
"$PY" "$CPP/ico_contextmenu.py" "$PROD/contextmenu.ico" "$CPP/icons/contextmenu_source.png"

echo "==> 3/5 拆分图标并编译资源"
"$PY" "$CPP/ico_split.py" "$PROD/contextmenu.ico" "$BUILD/cm" cm
{
  echo '#include <windows.h>'
  cat "$BUILD/cm/cm.rc"
} > "$BUILD/app.rc"
"$WINDRES" -O coff -i "$BUILD/app.rc" -o "$BUILD/app.res.o"

echo "==> 4/5 编译启动壳"
"$GXX" -std=c++17 -O2 -municode -mwindows -static \
    -o "$BUILD/Launcher.exe" \
    "$BUILD/app.cpp" "$BUILD/app.res.o" \
    -I"$BUILD" -I"$CPP" \
    -lcomctl32 -lshell32 -lshlwapi -lole32 -luuid

echo "==> 5/5 追加原程序并交付"
"$PY" "$CPP/ctxmenu_launcher_pack.py" "$BUILD/Launcher.exe" "$ORIG" "$BUILD/ContextMenuMgr.exe"
cp -f "$BUILD/ContextMenuMgr.exe" "$PROD/右键菜单管理.exe"
echo "构建完成：$PROD/右键菜单管理.exe"
ls -la "$PROD/右键菜单管理.exe"
