#!/usr/bin/env bash
# FileAttrTool v2（PyQt5 多语言版）一键构建脚本
# 用法: bash build_fileattr_v2.sh
set -euo pipefail
cd "$(dirname "$0")"

PY="${PY:-C:/Users/XUAN/.workbuddy/binaries/python/versions/3.13.12/python.exe}"
if [ ! -f "$PY" ]; then
    PY="$(command -v python)"
fi

echo "[1/3] 生成 23 语言资源与版本信息..."
"$PY" gen_locales.py

echo "[2/3] PyInstaller 打包..."
"$PY" -m PyInstaller --noconfirm FileAttrTool_v2.spec

echo "[3/3] 复制到交付路径..."
cp -f dist/FileAttrTool_v2_new.exe ./FileAttrTool_v2_new.exe
ls -l ./FileAttrTool_v2_new.exe
