#!/usr/bin/env bash
# 右键菜单管理工具（C++ 版）构建脚本
#
# 产物：weo/右键菜单管理_cpp/右键菜单管理_cpp.exe
#
# 注意：WinLibs 的链接器无法处理含中文的输出路径，
#       因此先在 ASCII 临时目录编译，再复制回交付目录。
set -e

ROOT="C:/Users/XUAN/Documents/weo"
PROD="$ROOT/右键菜单管理_cpp"
CPP="$ROOT/cpp-env-check"
WINLIB="C:/Users/XUAN/DevTools/winlibs-gcc16/mingw64/bin"
PY="$(command -v python)"
BUILD="C:/tmp/cm_build"

export PATH="$WINLIB:$PATH"
GXX="$WINLIB/g++.exe"
WINDRES="$WINLIB/windres.exe"

echo "==> 1/4 准备 ASCII 构建目录"
rm -rf "$BUILD"
mkdir -p "$BUILD"
cp "$PROD/右键菜单管理.cpp" "$BUILD/app.cpp"
cp "$CPP/appicon.h" "$BUILD/appicon.h"

echo "==> 2/4 从提供的 PNG 生成多尺寸 ICO"
"$PY" "$CPP/ico_contextmenu.py" "$PROD/contextmenu.ico" "$CPP/icons/contextmenu_source.png"

echo "==> 3/4 拆分图标并编译资源"
"$PY" "$CPP/ico_split.py" "$PROD/contextmenu.ico" "$BUILD/cm" cm
{
  echo '#include <windows.h>'
  cat "$BUILD/cm/cm.rc"
} > "$BUILD/app.rc"
"$WINDRES" -O coff -i "$BUILD/app.rc" -o "$BUILD/app.res.o"

echo "==> 4/4 编译主程序"
"$GXX" -std=c++17 -O2 -municode -mwindows -static \
    -o "$BUILD/ContextMenuMgr.exe" \
    "$BUILD/app.cpp" "$BUILD/app.res.o" \
    -I"$BUILD" -I"$CPP" \
    -lcomctl32 -lshell32 -lshlwapi -lole32 -lversion -luuid

cp -f "$BUILD/ContextMenuMgr.exe" "$PROD/右键菜单管理_cpp.exe"
echo "构建完成：$PROD/右键菜单管理_cpp.exe"
ls -la "$PROD/右键菜单管理_cpp.exe"
