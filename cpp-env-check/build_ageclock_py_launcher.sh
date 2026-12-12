#!/usr/bin/env bash
# Python 版生辰钟：单文件启动壳构建脚本
# 让 Tk 窗口标题栏显示自定义图标（PE 图标替换对 Tk 无效）
set -e

ROOT="C:/Users/XUAN/Documents/weo"
CPP="$ROOT/cpp-env-check"
WINLIB="C:/Users/XUAN/DevTools/winlibs-gcc16/mingw64/bin"
PY="$(command -v python)"
BUILD="C:/tmp/ageclock_launcher_build"

export PATH="$WINLIB:$PATH"
GXX="$WINLIB/g++.exe"
WINDRES="$WINLIB/windres.exe"

echo "==> 1/5 准备构建目录"
rm -rf "$BUILD"
mkdir -p "$BUILD"

echo "==> 2/5 用备份的 Python 原版替换 PE 图标"
"$PY" "$CPP/pe_replace_icon.py" \
    "$ROOT/_backup/生辰钟_python_原版_10561911.exe" \
    "$ROOT/闹钟与生辰钟/ageclock.ico" \
    "$BUILD/payload_icon.exe" 1

echo "==> 3/5 编译启动壳图标资源（组图标 ID=1）"
"$PY" "$CPP/ico_split.py" "$ROOT/闹钟与生辰钟/ageclock.ico" "$BUILD/ico" acl
"$WINDRES" -O coff -i "$BUILD/ico/acl.rc" -o "$BUILD/res.o"

echo "==> 4/5 编译启动壳（GUI + 静态）"
"$GXX" -std=c++17 -O2 -municode -mwindows -static \
    -finput-charset=UTF-8 -fexec-charset=UTF-8 \
    -o "$BUILD/launcher.exe" \
    "$CPP/ageclock_launcher.cpp" "$BUILD/res.o" \
    -I"$BUILD" \
    -lcomctl32 -lshell32 -lshlwapi -lole32 -luuid

echo "==> 5/5 打包：启动壳 + 已替换图标的 Python 原版 + 尾部索引"
"$PY" "$CPP/ageclock_launcher_pack.py" \
    "$BUILD/launcher.exe" "$BUILD/payload_icon.exe" "$BUILD/生辰钟_带图标.exe"

cp -f "$BUILD/生辰钟_带图标.exe" "$ROOT/生辰钟.exe"
cp -f "$BUILD/生辰钟_带图标.exe" "$ROOT/闹钟与生辰钟/生辰钟.exe"
echo "构建完成："
ls -la "$ROOT/生辰钟.exe" "$ROOT/闹钟与生辰钟/生辰钟.exe"
