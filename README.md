# weo — 个人项目工作区

多个独立 Windows 桌面工具与网页小游戏的集合。每个子项目各自维护为**独立 git 仓库**，
本仓库只负责工作区级别的源码、构建脚本与说明文档。

## 目录结构

```
weo/
├── cpp-env-check/          C++ 共享构建环境与工具链（根仓库跟踪）
├── FileAttrTool_cpp/       文件属性设置工具 C++ 版：源码 + 编译产物
│   ├── FileAttrTool_v1.cpp
│   ├── FileAttrTool_v1.manifest
│   └── FileAttrTool_cpp.exe
├── FileAttrTool_v2_cpp/    文件属性工具 v2.0 C++ 版：源码 + 编译产物
│   ├── FileAttrTool_v2.cpp
│   └── FileAttrTool_v2_cpp.exe
├── 右键菜单管理_cpp/        右键菜单管理工具 C++ 版：源码 + 编译产物
│   ├── 右键菜单管理.cpp
│   └── 右键菜单管理_cpp.exe
├── _repos/                 各项目的独立 git 仓库（不重复跟踪）
│   ├── autopacker/           AutoPacker 源码
│   ├── calculator/           计算器
│   ├── fileattrtool/         文件属性设置工具（Python 版）
│   └── system-tools-manager/ 右键菜单管理 / 开机自启动管理器
├── game/                   网页小游戏合集（独立 git 仓库）
│   ├── 离线版/                网页源（29 款游戏 + 资源）
│   └── 小游戏合集/            桌面版外壳源码 + 单文件 EXE
├── 极域/                    极域电子教室管理脚本（独立 git 仓库）
└── *.exe                   无源码工具的交付产物（构建生成，不入库）
```

> **布局约定**：每个「源码 → 编译产物」的产品放在同一目录内，改完源码直接在该目录
> 运行构建脚本，产物即落在源码旁边。`cpp-env-check/` 只保留跨项目共享的部分
> （头文件、图标工具、构建脚本、一次性测试脚本）。

## 交付产物

| 文件 | 说明 | 大小 |
|---|---|---|
| `calculator.exe` | 轻量计算器 | 0.61 MB |
| `FileAttrTool.exe` | 文件属性设置工具（Python 版） | 8.41 MB |
| `FileAttrTool_v2.exe` | 文件属性工具 v2.0（Python + PySide6） | 36.98 MB |
| `FileAttrTool_cpp/FileAttrTool_cpp.exe` | 文件属性设置工具（C++ 重写版） | 1.10 MB |
| `FileAttrTool_v2_cpp/FileAttrTool_v2_cpp.exe` | 文件属性工具 v2.0（C++ 重写版） | 1.11 MB |
| `AutoPacker.exe` | 自动打包工具 | 10.0 MB |
| `右键菜单管理.exe` | 右键菜单管理（Python 版） | 13.6 MB |
| `右键菜单管理_cpp/右键菜单管理_cpp.exe` | 右键菜单管理（C++ 重写版） | 1.6 MB |
| `开机自启动管理器.exe` | 开机自启动项管理器 | 63.2 MB |
| `game/小游戏合集/小游戏合集.exe` | 单文件网页小游戏合集（29 款） | 68.4 MB |

## cpp-env-check — 共享构建环境

MinGW-w64 GCC 16.1.0 工具链 + 跨项目共享的头文件、图标工具与构建脚本。

### 常用构建命令

```bash
# 小游戏合集（单文件，资源与 MiniBlink 内核一并内嵌）
# 源码在 game/小游戏合集/，产物落在同一目录
bash cpp-env-check/build_minigame.sh

# 图标注入与重编译：产物落回各自产品目录
bash cpp-env-check/build_icons.sh

# 右键菜单管理工具（C++ 版）
bash cpp-env-check/build_contextmenu.sh
```

> ⚠️ WinLibs 的链接器无法处理含中文的路径，因此构建脚本会先在 `C:/tmp/mg_build`
> 等 ASCII 目录编译，再复制回目标目录。

### 构建链路

```
源码 ──> windres 编译资源 ──> g++ 静态链接 ──> 产物（落在源码同目录）
```

小程序合集为**单文件发行**：29 款网页资源与 MiniBlink 内核（66 MB）一并以 RCDATA
内嵌进 EXE，运行时自动释放到 `%LOCALAPPDATA%\MiniGameSuite\`。

- 资源 ID ↔ 运行时路径由 `ResMap.h` 单一来源决定，`resmap_build.py` 据此生成资源脚本，
  缺失文件会立即报错，不会静默打出缺资源的 EXE。
- 内核 DLL 释放后会被系统锁定，**第二次运行时直接复用**（校验文件大小），
  否则重写会失败于 `ERROR_SHARING_VIOLATION`。

### 图标注入的两条路径（有个容易踩的坑）

| 工具 | 用途 | DIB 存储格式 |
|---|---|---|
| `ico_split.py` | 构建期把 ICO 编成 `.rc` 供 `windres` 编译 | **top-down**（`biHeight` 为负，ICO 标准） |
| `pe_replace_icon.py` | 事后给无源码 EXE 注入图标 | **bottom-up**（`biHeight` 为正 + 像素倒序） |

两种格式都能被 Windows 正确显示，但**同一次转换里必须保持一致**：
若声明 bottom-up 却写入自上而下的像素，图标会整体上下颠倒
（菜单面板翻转、鼠标箭头跑到左上角）。`ico_split.py` 曾因此出错，
现已修复 —— 改用 top-down，AND 掩码与像素保持同向。

### 图标在窗口上的显示差异

| 程序 | 资源管理器图标 | 窗口标题栏图标 |
|---|---|---|
| C++ 原生版（`FileAttrTool_cpp` 等） | ✓ | ✓ 显式 `LoadIconW` + `WM_SETICON` |
| Python 版（tkinter / PySide6） | ✓ | ✗ tkinter 用系统默认应用图标 |

tkinter 的 toplevel 窗口在 Windows 上由 Tk 自己注册窗口类并使用
`IDI_APPLICATION`，**不读取 EXE 资源里的图标**，因此注入 EXE 图标
只能影响资源管理器的显示。要让 tkinter 窗口显示自定义图标，必须在
Python 代码里显式设置：

```python
root.iconbitmap('app.ico')          # 或
# 用 ctypes 直接发 WM_SETICON
```

C++ 重写版不存在此限制，已完整实现标题栏图标。

### 图标工具链

| 文件 | 作用 |
|---|---|
| `ico_draw.py` | 纯 Python 绘图库（PNG 编码 + ICO 封装，无第三方依赖） |
| `ico_gen.py` | 生成 4 个程序图标到 `icons/`（7 尺寸：16~256） |
| `ico_split.py` | 把多尺寸 ICO 拆成标准 `RT_ICON` / `RT_GROUP_ICON` 资源 |
| `appicon.h` | 运行时从资源还原多尺寸图标（供 C++ 程序 `WM_SETICON` 使用） |
| `pe_replace_icon.py` | 给**无源码**的 EXE 注入图标（替换 PE 资源段） |
| `resmap_build.py` | 由 `ResMap.h` 的 ID→路径映射生成资源脚本（小游戏合集） |
| `pyi_archive.py` / `pyi_patch_icon.py` | 修改 PyInstaller 包内容（CArchive 结构 / 字节码） |

### 关键实现约束

- **图标必须用标准 `RT_ICON`(3) + `RT_GROUP_ICON`(14) 资源**。用自定义类型（如 RT_RCDATA）
  时窗口标题栏有图标，但资源管理器显示为空白通用图标。
- `GRPICONDIRENTRY` 必须 `#pragma pack(1)`，否则结构体对齐会插入 padding 致字段错位。
- MinGW 的 `windows.h` 未定义 `GROUPICONDIR` / `ICONDIR`，需自行定义。
- `RT_RCDATA` 在 ANSI 编译单元里是 `LPSTR`，调 `FindResourceW` 要写 `(LPCWSTR)RT_RCDATA`。
- Explorer 取 ID 最小的组图标，因此自定义图标必须占用 `RT_GROUP_ICON` ID=1。

## 子项目

各项目详情见其独立仓库内的 `README.md`：

- [_repos/autopacker](_repos/autopacker) —— 自动打包工具（PyInstaller）
- [_repos/calculator](_repos/calculator) —— 轻量计算器
- [_repos/fileattrtool](_repos/fileattrtool) —— 文件属性设置工具（Python）
- [_repos/system-tools-manager](_repos/system-tools-manager) —— 右键菜单 / 开机自启动管理
- [game](game) —— 网页小游戏合集（29 款单文件 HTML + 桌面版 EXE）
- [极域](极域) —— 极域电子教室学生端进程与驱动管理脚本

## 磁盘占用说明

当前工作区约 623 MB，其中约 217 MB 是各仓库的 `.git` 历史：

| 仓库 | `.git` | 原因 |
|---|---|---|
| `game` | 79 MB | 历史中存有一份 78 MB 的 `小游戏合集.exe` |
| `_repos/system-tools-manager` | 72 MB | 历史中存有 63 MB + 13 MB 的 EXE |
| `_repos/fileattrtool` | 45 MB | 历史中存有 38 MB + 8.5 MB 的 EXE |

EXE 已通过各仓库的 `.gitignore` 排除，**不会再继续增长**。若要清除历史中的大二进制，
需用 `git filter-repo --strip-blobs-bigger-than 20MB` 重写历史（会改变所有 commit hash，
已推送远端的话需要 force push），请自行评估后执行。

## 大文件位置

| 文件 | 大小 | 说明 |
|---|---|---|
| `game/miniblink132_251212.7z` | 64.7 MB | MiniBlink 内核**原始发行包**（唯一出处，请勿删除） |
| `cpp-env-check/vendor/mb132_x64.dll` | 65.8 MB | 从上面解压得到，供构建脚本使用 |
| `game/小游戏合集/小游戏合集.exe` | 68.4 MB | 单文件交付物（内核 + 29 款游戏已内嵌） |
