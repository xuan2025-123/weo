#!/usr/bin/env bash
# 闹钟 AlarmClock（C++ 版）构建脚本
#
# 产物：weo/闹钟_cpp/闹钟.exe
# 说明：WinLibs 链接器不能处理中文输出路径，先在 ASCII 目录编译再复制。
set -e

ROOT="C:/Users/XUAN/Documents/weo"
PROD="$ROOT/闹钟_cpp"
CPP="$ROOT/cpp-env-check"
WINLIB="C:/Users/XUAN/DevTools/winlibs-gcc16/mingw64/bin"
PY="$(command -v python)"
BUILD="C:/tmp/alarm_build"

export PATH="$WINLIB:$PATH"
GXX="$WINLIB/g++.exe"
WINDRES="$WINLIB/windres.exe"

echo "==> 1/5 准备 ASCII 构建目录"
rm -rf "$BUILD"
mkdir -p "$BUILD"
cp "$PROD/闹钟.cpp" "$BUILD/app.cpp"

echo "==> 2/5 生成多尺寸 ICO"
"$PY" "$CPP/ico_alarm.py" "$PROD"

echo "==> 3/5 拆分图标并编译资源（标准 RT_ICON + RT_GROUP_ICON）"
"$PY" "$CPP/ico_split.py" "$PROD/alarm.ico" "$BUILD/ico" alm
"$WINDRES" -O coff -i "$BUILD/ico/alm.rc" -o "$BUILD/app.res.o"

echo "==> 4/5 编译主程序（静态链接 + GUI 子系统）"
"$GXX" -std=c++17 -O2 -municode -mwindows -static \
    -finput-charset=UTF-8 -fexec-charset=UTF-8 \
    -o "$BUILD/AlarmClock.exe" \
    "$BUILD/app.cpp" "$BUILD/app.res.o" \
    -I"$BUILD" -I"$CPP" \
    -lcomctl32 -lwinmm -lole32 -luuid -lshlwapi

echo "==> 5/5 复制到交付目录"
cp -f "$BUILD/AlarmClock.exe" "$PROD/闹钟.exe"
echo "构建完成：$PROD/闹钟.exe"
ls -la "$PROD/闹钟.exe"
objdump -x "$PROD/闹钟.exe" | grep -i "Subsystem" | head -1
