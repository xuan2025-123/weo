#!/usr/bin/env bash
# 小游戏合集 —— 一键构建脚本（WinLibs GCC 16.2.0 / MinGW-w64）
#
# 产物：C://Users//XUAN//Documents//weo//game//小游戏合集//小游戏合集.exe
#
# 单文件发行：内核 DLL（MiniBlink，约 66MB）作为 RCDATA 资源内嵌到 EXE，
# 运行时若程序目录没有 mb132_x64.dll，则自动释放到 %LOCALAPPDATA%\MiniGameSuite\ 使用。
#
# 注意：WinLibs 的 ld 无法处理含中文的路径，因此编译全程在 ASCII 临时目录进行，
#       完成后把产物复制回交付目录。
set -e

ROOT="C:/Users/XUAN/Documents/weo"
CPP="$ROOT/cpp-env-check"
OUT="$ROOT/game/小游戏合集"
WINLIB="C:/Users/XUAN/DevTools/winlibs-gcc16/mingw64/bin"
RESTAGE="C:/Users/XUAN/AppData/Local/Temp/restage"
KERNEL="$CPP/vendor/mb132_x64.dll"
ICONS="C:/tmp/icons"
PY="$(command -v python)"
BUILD="C:/tmp/mg_build"

export PATH="$WINLIB:$PATH"
GXX="$WINLIB/g++.exe"
WINDRES="$WINLIB/windres.exe"

echo "==> 1/4 准备 ASCII 构建目录"
rm -rf "$BUILD"
mkdir -p "$BUILD"
# 资源路径改为 ASCII（restage 本身已是 ASCII）
cp "$CPP/MiniGameHost.cpp" "$BUILD/MiniGameHost.cpp"
cp "$CPP/MiniGameHost.manifest" "$BUILD/MiniGameHost.manifest"
cp "$CPP/appicon.h" "$BUILD/appicon.h"
cp "$KERNEL" "$BUILD/mb132_x64.dll"
# 拆分图标为 RCDATA（多尺寸）
"$PY" "$CPP/ico_split.py" "$ICONS/games.ico" "$BUILD/games" games

echo "==> 2/4 生成并编译资源"
{
  echo '#include <windows.h>'
  echo "1 24 \"$BUILD/MiniGameHost.manifest\""
  id=100
  for f in $(cd "$RESTAGE" && ls | sort); do
    echo "$id 10 \"$RESTAGE/$f\""
    id=$((id + 1))
  done
  # 内核 DLL 以资源 ID 9001 内嵌（与 MiniGameHost.cpp 的 RES_KERNEL_DLL 对应）
  echo "9001 10 \"$BUILD/mb132_x64.dll\""
  # 应用图标（多尺寸，每尺寸一份 RCDATA + 组目录，运行时由 appicon.h 还原）
  cat "$BUILD/games/games.rc"
} > "$BUILD/app_all.rc"

"$WINDRES" -O coff -i "$BUILD/app_all.rc" -o "$BUILD/app_all.res.o"

echo "==> 3/4 编译主程序"
"$GXX" -std=c++17 -O2 -municode -mwindows -static \
    -o "$BUILD/MiniGameHost.exe" \
    "$BUILD/MiniGameHost.cpp" "$BUILD/app_all.res.o" \
    -I"$CPP" \
    -lcomdlg32 -lshell32 -lole32 -luser32 -lgdi32

echo "==> 4/4 输出结果"
cp -f "$BUILD/MiniGameHost.exe" "$OUT/小游戏合集.exe"
ls -la "$OUT/小游戏合集.exe"
echo "构建完成：$OUT/小游戏合集.exe"
