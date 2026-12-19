#!/usr/bin/env bash
# FileAttrTool 多语言版一键构建脚本
# 用法: bash build_fileattr.sh
set -euo pipefail
cd "$(dirname "$0")"

echo "[1/3] 生成语言资源 (23 BCP 47)..."
python gen_locales.py

echo "[2/3] PyInstaller 打包..."
python -m PyInstaller --noconfirm FileAttrTool.spec

echo "[3/3] 复制到交付路径..."
cp -f dist/FileAttrTool_new.exe ./FileAttrTool_new.exe
ls -l ./FileAttrTool_new.exe
