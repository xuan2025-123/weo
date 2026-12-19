#!/usr/bin/env bash
# 构建 TaskbarIconHider 多语言增强版（静态链接、单文件、零运行时依赖）
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
MINGW="C:/Users/XUAN/DevTools/winlibs-gcc16/mingw64/bin"
BUILD="C:/tmp/tbh_build"
ICO_SRC="$HERE/taskbariconhider.ico"
OUT="$HERE/TaskbarIconHider.exe"

echo "==> 1/6 生成多语言资源（23 语言）"
python "$HERE/gen_sources.py"

echo "==> 2/6 准备 ASCII 构建目录"
rm -rf "$BUILD"
mkdir -p "$BUILD/tbh"

echo "==> 3/6 拆分图标并编译资源"
cp "$ROOT/cpp-env-check/appicon.h" "$BUILD/appicon.h"
cp "$HERE/Locales.h" "$BUILD/Locales.h"
cp "$HERE/TaskbarIconHider.cpp" "$BUILD/app.cpp"
cp "$HERE/taskbar_version.rc" "$BUILD/version.rc"
python "$ROOT/cpp-env-check/ico_split.py" "$ICO_SRC" "$BUILD/tbh" tbh

# 生成图标 + 版本资源的 .rc（无 manifest，避免 MinGW 默认 manifest 冲突）
{
  echo '#include <windows.h>'
  for f in "$BUILD"/tbh/tbh[0-9]*.bin; do
    [ -e "$f" ] || continue
    id="$(basename "$f" .bin)"; id="${id#tbh}"
    echo "$id 3 \"$(cygpath -m "$f")\""
  done
  echo "1 14 \"$(cygpath -m "$BUILD/tbh/tbh_grp.bin")\""
  echo '#pragma code_page(65001)'
  cat "$BUILD/version.rc"
} > "$BUILD/app.rc"

"$MINGW/windres.exe" -O coff -i "$BUILD/app.rc" -o "$BUILD/app.res.o"

echo "==> 4/6 编译静态链接主程序"
"$MINGW/g++.exe" -std=c++17 -O2 -static -mwindows -municode \
  "$BUILD/app.cpp" "$BUILD/app.res.o" -o "$BUILD/TaskbarIconHider.exe" \
  -lcomctl32 -lshell32 -lshlwapi -lole32 -ldwmapi -luxtheme

echo "==> 5/6 复制产物"
cp "$BUILD/TaskbarIconHider.exe" "$OUT"

echo "==> 6/6 校验"
"$MINGW/objdump.exe" -x "$OUT" | grep -i 'Subsystem' | head -1
ls -l "$OUT"
echo "构建完成：$OUT"
