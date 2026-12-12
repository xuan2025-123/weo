#!/usr/bin/env bash
# Python 版 AutoPacker：单文件图标启动壳构建脚本
#
# 产物：weo/AutoPacker/AutoPacker.exe
#   [启动壳 + 新图标资源] + 原 PyInstaller 程序字节 + 尾部索引
# 原始 Python EXE 备份：weo/cpp-env-check/vendor/AutoPacker_python_icon.exe
set -e

ROOT="C:/Users/XUAN/Documents/weo"
CPP="$ROOT/cpp-env-check"
PROD="$ROOT/AutoPacker"
WINLIB="C:/Users/XUAN/DevTools/winlibs-gcc16/mingw64/bin"
PY="$(command -v python)"
BUILD="C:/tmp/ap_py_build"
ORIG="$CPP/vendor/AutoPacker_python_icon.exe"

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
cp "$CPP/autopacker_launcher.cpp" "$BUILD/app.cpp"

echo "==> 2/5 拆分图标并编译资源"
"$PY" "$CPP/ico_split.py" "$PROD/autopacker.ico" "$BUILD/ap" ap
{
  echo '#include <windows.h>'
  cat "$BUILD/ap/ap.rc"
} > "$BUILD/app.rc"
"$WINDRES" -O coff -i "$BUILD/app.rc" -o "$BUILD/app.res.o"

echo "==> 3/5 编译启动壳"
"$GXX" -std=c++17 -O2 -municode -mwindows -static \
    -o "$BUILD/Launcher.exe" \
    "$BUILD/app.cpp" "$BUILD/app.res.o" \
    -I"$BUILD" -I"$CPP" \
    -lcomctl32 -lshell32 -lshlwapi -lole32 -luuid -luser32 -lgdi32

echo "==> 4/5 追加原程序并交付"
"$PY" "$CPP/ctxmenu_launcher_pack.py" "$BUILD/Launcher.exe" "$ORIG" "$BUILD/AutoPacker.exe"
cp -f "$BUILD/AutoPacker.exe" "$PROD/AutoPacker.exe"
echo "构建完成：$PROD/AutoPacker.exe"
ls -la "$PROD/AutoPacker.exe"
