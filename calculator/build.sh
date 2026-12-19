#!/usr/bin/env bash
# 一键构建 calculator.exe（Win10 风格多语言计算器）
# 作者: Xuanhhx | https://github.com/xuanhhx/calculator
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
WS="$(cd "$ROOT/.." && pwd)"
MINGW="C:/Users/XUAN/DevTools/winlibs-gcc16/mingw64/bin"
BUILD="C:/tmp/calc_build"

# WinLibs ld 无法处理中文路径 → 全部在 ASCII 临时目录编译
rm -rf "$BUILD"
mkdir -p "$BUILD/icon"

python "$WS/cpp-env-check/ico_split.py" "$ROOT/calculator.ico" "$BUILD/icon" ico
python "$ROOT/gen_sources.py" --ico "$BUILD/icon/ico.rc" "$BUILD"
cp "$ROOT/Calculator.cpp" "$BUILD/"
cp "$ROOT/app.manifest" "$BUILD/"

cd "$BUILD"
"$MINGW/windres.exe" -i calculator.rc -o calculator_res.o
"$MINGW/g++.exe" -std=c++17 -O2 -s \
    -municode -mwindows \
    -static -static-libgcc -static-libstdc++ \
    Calculator.cpp calculator_res.o \
    -lcomctl32 -lshell32 -lwinhttp -o calculator.exe

cp -f "$BUILD/calculator.exe" "$ROOT/calculator.exe"
echo "构建完成: $ROOT/calculator.exe ($(stat -c%s "$ROOT/calculator.exe") 字节)"
