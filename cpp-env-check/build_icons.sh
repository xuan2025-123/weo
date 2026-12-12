#!/usr/bin/env bash
# 为各工具注入自绘多尺寸图标并重新构建
#
# 原理：windres 编译 .ico 只取第一张尺寸，会丢失其余尺寸。
#       因此把 ICO 拆成 RCDATA（每尺寸一份 32bpp DIB + 一份 GRPICONDATA），
#       运行时由 appicon.h 用 LookupIconIdFromDirectoryEx + CreateIconFromResourceEx 还原。
set -e

CPP="C:/Users/XUAN/Documents/weo/cpp-env-check"
ROOT="C:/Users/XUAN/Documents/weo"
# 产品目录：源码与编译产物同处一���
P1="$ROOT/FileAttrTool_cpp"
P2="$ROOT/FileAttrTool_v2_cpp"
WINLIB="C:/Users/XUAN/DevTools/winlibs-gcc16/mingw64/bin"
# 图标源文件随产品同目录存放
ICO_V1="C:/Users/XUAN/Documents/weo/FileAttrTool_cpp"
ICO_V2="C:/Users/XUAN/Documents/weo/FileAttrTool_v2_cpp"
ICO_CALC="C:/Users/XUAN/Documents/weo/calculator"
ICO_GAMES="C:/Users/XUAN/Documents/weo/game/小游戏合集"
BUILD="C:/tmp/ico_build"
PY="C:/Users/XUAN/AppData/Local/binaries/python/versions/3.13.12/python.exe"
[ -x "$PY" ] || PY="$(command -v python)"

export PATH="$WINLIB:$PATH"
GXX="$WINLIB/g++.exe"
WINDRES="$WINLIB/windres.exe"

rm -rf "$BUILD"; mkdir -p "$BUILD"

# 拆分图标 -> RCDATA + .rc 片段
echo "==> 拆分图标为 RCDATA"
"$PY" "$CPP/ico_split.py" "$ICO_V1/fileattr_v1.ico" "$BUILD/v1" v1
"$PY" "$CPP/ico_split.py" "$ICO_V2/fileattr_v2.ico" "$BUILD/v2" v2
"$PY" "$CPP/ico_split.py" "$ICO_CALC/calculator.ico" "$BUILD/calc" calc
"$PY" "$CPP/ico_split.py" "$ICO_GAMES/games.ico" "$BUILD/games" games

# ---- FileAttrTool v1 -> FileAttrTool_cpp.exe ----
echo "==> 构建 FileAttrTool_cpp.exe"
cp "$P1/FileAttrTool_v1.cpp" "$BUILD/v1.cpp"
cp "$CPP/appicon.h" "$BUILD/appicon.h"
cat "$BUILD/v1/v1.rc" > "$BUILD/v1_full.rc"
"$WINDRES" -O coff -i "$BUILD/v1_full.rc" -o "$BUILD/v1.res.o"
"$GXX" -std=c++17 -O2 -mwindows -static -o "$BUILD/FileAttrTool_cpp.exe" \
    "$BUILD/v1.cpp" "$BUILD/v1.res.o" -I"$BUILD" -I"$CPP" \
    -lcomdlg32 -lshell32 -lole32 -luser32 -lgdi32 -lcomctl32

# ---- FileAttrTool v2 -> FileAttrTool_v2_cpp.exe ----
echo "==> 构建 FileAttrTool_v2_cpp.exe"
cp "$P2/FileAttrTool_v2.cpp" "$BUILD/v2.cpp"
cat "$BUILD/v2/v2.rc" > "$BUILD/v2_full.rc"
"$WINDRES" -O coff -i "$BUILD/v2_full.rc" -o "$BUILD/v2.res.o"
"$GXX" -std=c++17 -O2 -mwindows -static -o "$BUILD/FileAttrTool_v2_cpp.exe" \
    "$BUILD/v2.cpp" "$BUILD/v2.res.o" -I"$BUILD" -I"$CPP" \
    -lcomdlg32 -lshell32 -lole32 -luser32 -lgdi32 -lcomctl32 -lshlwapi

# ---- calculator（无源码）：PE 资源注入 ----
echo "==> 注入 calculator.exe 图标"
"$PY" "$CPP/pe_inject_icon.py" \
    "C:/Users/XUAN/Documents/weo/calculator/calculator.exe" \
    "$ICO_CALC/calculator.ico" \
    "C:/tmp/ico_build/calculator.exe" 1
cp -f "C:/tmp/ico_build/calculator.exe" "C:/Users/XUAN/Documents/weo/calculator/calculator.exe"

# ---- 产物落回各自产品目录（与源码同目录）----
cp -f "$BUILD/FileAttrTool_cpp.exe"    "$P1/FileAttrTool_cpp.exe"
cp -f "$BUILD/FileAttrTool_v2_cpp.exe" "$P2/FileAttrTool_v2_cpp.exe"

echo "==> 完成"
ls -la "$P1"/*.exe "$P2"/*.exe
