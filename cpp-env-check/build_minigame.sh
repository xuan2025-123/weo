#!/usr/bin/env bash
# 小游戏合集 —— 一键构建脚本（WinLibs GCC 16.2.0 / MinGW-w64）
#
# 源码与产物同目录：C://Users//XUAN//Documents//weo//game//小游戏合集//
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
ICONS="$ROOT/game/小游戏合集"
PY="$(command -v python)"
BUILD="C:/tmp/mg_build"

export PATH="$WINLIB:$PATH"
GXX="$WINLIB/g++.exe"
WINDRES="$WINLIB/windres.exe"

echo "==> 1/4 准备 ASCII 构建目录"
rm -rf "$BUILD"
mkdir -p "$BUILD"

# 准备网页资源暂存区：从 离线版/ 复制到 ASCII 路径
# （原先此目录需手工准备，脚本自身不负责，资源容易静默丢失）
GAMES_SRC="$ROOT/game/离线版"
if [ ! -d "$GAMES_SRC" ]; then
  echo "错误：找不到网页资源目录 $GAMES_SRC" >&2
  exit 1
fi
rm -rf "$RESTAGE"
mkdir -p "$RESTAGE"
cp -r "$GAMES_SRC/." "$RESTAGE/"
echo "    网页资源: $(cd "$RESTAGE" && ls | wc -l) 个顶层条目 / $(find "$RESTAGE" -type f | wc -l) 个文件"
# 资源路径改为 ASCII（restage 本身已是 ASCII）
cp "$OUT/MiniGameHost.cpp" "$BUILD/MiniGameHost.cpp"
cp "$OUT/MiniGameHost.manifest" "$BUILD/MiniGameHost.manifest"
cp "$CPP/appicon.h" "$BUILD/appicon.h"
cp "$KERNEL" "$BUILD/mb132_x64.dll"
# 拆分图标为 RCDATA（多尺寸）
"$PY" "$CPP/ico_split.py" "$ICONS/games.ico" "$BUILD/games" games

echo "==> 2/4 生成并编译资源"
# 网页资源行直接从 ResMap.h 的 ID->路径映射生成，
# 保证资源 ID 与运行时释放的文件路径严格对应（不靠目录排序推断）
"$PY" "$CPP/resmap_build.py" "$CPP/ResMap.h" "$RESTAGE" "$BUILD/web_resources.rc"
{
  echo '#include <windows.h>'
  echo "1 24 \"$BUILD/MiniGameHost.manifest\""
  cat "$BUILD/web_resources.rc"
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
