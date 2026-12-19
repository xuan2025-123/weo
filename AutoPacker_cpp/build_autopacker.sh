#!/usr/bin/env bash
# AutoPacker C++ 版构建脚本
#
# 产物：weo/AutoPacker_cpp/AutoPacker_cpp.exe
# 注意：WinLibs 链接器无法处理中文输出路径，先在 ASCII 目录编译再复制回。
set -e

ROOT="C:/Users/XUAN/Documents/weo"
PROD="$ROOT/AutoPacker_cpp"
CPP="$ROOT/cpp-env-check"
WINLIB="C:/Users/XUAN/DevTools/winlibs-gcc16/mingw64/bin"
PY="$(command -v python)"
BUILD="C:/tmp/ap_build"

export PATH="$WINLIB:$PATH"
GXX="$WINLIB/g++.exe"
WINDRES="$WINLIB/windres.exe"

echo "==> 1/5 生成多语言资源（23 语言）"
"$PY" "$PROD/gen_sources.py"

echo "==> 2/5 准备 ASCII 构建目录"
rm -rf "$BUILD"
mkdir -p "$BUILD"
cp "$PROD/AutoPacker_cpp.cpp" "$BUILD/app.cpp"
cp "$CPP/appicon.h" "$BUILD/appicon.h"
cp "$PROD/Locales.h" "$BUILD/Locales.h"
cp "$PROD/AutoPacker.manifest" "$BUILD/app.manifest"
cp "$PROD/autopacker_version.rc" "$BUILD/version.rc"

echo "==> 3/5 拆分图标并编译资源"
"$PY" "$CPP/ico_split.py" "$PROD/autopacker.ico" "$BUILD/ap" ap
{
  echo '#include <windows.h>'
  cat "$BUILD/ap/ap.rc"
  echo '1 24 "app.manifest"'
  cat "$BUILD/version.rc"
} > "$BUILD/app.rc"
"$WINDRES" -O coff -i "$BUILD/app.rc" -o "$BUILD/app.res.o"

# 注：MinGW 自带一份默认 manifest，链接时会提示
#   ".rsrc merge failure: multiple non-default manifests"
# 这是无害警告：应用 manifest 排在前面，实际生效的是带 Common-Controls v6 的那份，
# 控件因此呈现现代主题外观。若想完全消除警告，可去掉上面的 manifest 行，
# 但界面会退回经典方块样式。
echo "==> 4/5 编译静态链接主程序"
"$GXX" -std=c++17 -O2 -municode -mwindows -static \
    -o "$BUILD/AutoPacker_cpp.exe" \
    "$BUILD/app.cpp" "$BUILD/app.res.o" \
    -I"$BUILD" -I"$CPP" \
    -lcomctl32 -lshell32 -lshlwapi -lole32 -luuid -luser32 -lgdi32

echo "==> 5/5 复制产物"
cp -f "$BUILD/AutoPacker_cpp.exe" "$PROD/AutoPacker_cpp.exe"
echo "构建完成：$PROD/AutoPacker_cpp.exe"
ls -la "$PROD/AutoPacker_cpp.exe"
