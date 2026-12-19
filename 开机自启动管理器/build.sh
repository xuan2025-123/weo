#!/usr/bin/env bash
# 一键构建 开机自启动管理器 多语言版 (C# / .NET 8 / WinForms 自包含单文件)
# 用法: bash build.sh
set -e

HERE="$(cd "$(dirname "$0")" && pwd)"
DOTNET="${DOTNET:-C:/tmp/dotnet8/dotnet.exe}"

if [ ! -f "$DOTNET" ]; then
  echo "未找到 .NET 8 SDK: $DOTNET" >&2
  echo "请设置 DOTNET 环境变量指向 dotnet.exe" >&2
  exit 1
fi

# 1) 由 locales.json 生成 Locales.cs
python "$HERE/gen_sources.py"

# 2) 生成多语言图标(若缺失)
if [ ! -f "$HERE/app.ico" ]; then
  echo "缺少 app.ico" >&2
  exit 1
fi

# 3) 发布为自包含单文件
OUT="C:/tmp/stm_publish"
rm -rf "$OUT" 2>/dev/null || true
DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1 \
  "$DOTNET" publish "$HERE/StartupManager.csproj" -c Release -o "$OUT"

# 4) bundle 瘦身（按引用闭包删除未用 WPF/本机渲染程序集，约省 12.8MB）
python "$HERE/slim_bundle.py" "$OUT/开机自启动管理器.exe" "$OUT/开机自启动管理器_slim.exe"
mv "$OUT/开机自启动管理器_slim.exe" "$OUT/开机自启动管理器.exe"

# 5) 关闭正在运行的实例后替换产物
python -c "import subprocess,time; subprocess.run(['taskkill','/F','/IM','开机自启动管理器.exe'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(0.8)"
cp "$OUT/开机自启动管理器.exe" "$HERE/开机自启动管理器.exe"

echo "构建完成（已瘦身）: $HERE/开机自启动管理器.exe"
stat -c '%s bytes' "$HERE/开机自启动管理器.exe"
