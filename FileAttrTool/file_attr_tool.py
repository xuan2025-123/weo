#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
文件属性设置工具 (File Attribute Tool)
======================================
独立的 Windows 程序，用于设置文件/文件夹的隐藏和系统属性。
仅使用 Python 标准库 (ctypes)，无任何外部依赖。

功能：
  1. 将文件/文件夹设为隐藏属性
  2. 将文件/文件夹设为隐藏+受保护系统文件属性
  3. 恢复文件/文件夹为正常属性
  4. 支持拖拽文件/文件夹到窗口
  5. 支持浏览选择文件和文件夹
  6. 支持批量操作
  7. 操作状态反馈日志
  8. 支持递归处理子文件夹
  9. 23 种 BCP 47 语言/地区变体，含 ar-SA 从右向左布局
  10. 菜单栏「语言 / 关于」，关于对话框显示作者与仓库链接

作者: Xuanhhx
仓库: https://github.com/xuanhhx/fileattrtool

说明：本源码由 PyInstaller exe 的 main 脚本反汇编还原，
      并在 create() 中补上了窗口图标设置（原版缺失，用的是系统默认图标）。
"""
import ctypes
from ctypes import wintypes
import os
import sys
import time

from locales import LOCALES, TAGS, FALLBACK, AUTHOR, REPO_URL

# ---- 窗口样式 -------------------------------------------------------------
WS_OVERLAPPEDWINDOW = 0x00CF0000
WS_VISIBLE = 0x10000000
WS_CHILD = 0x40000000
WS_BORDER = 0x00800000
WS_VSCROLL = 0x00200000
WS_HSCROLL = 0x00100000
WS_TABSTOP = 0x00010000
WS_CLIPSIBLINGS = 0x04000000
WS_EX_CLIENTEDGE = 0x00000200
WS_EX_LAYOUTRTL = 0x00400000
WS_EX_RTLREADING = 0x00002000
GWL_EXSTYLE = -20
SWP_NOSIZE = 0x0001
SWP_NOMOVE = 0x0002
SWP_NOZORDER = 0x0004
SWP_FRAMECHANGED = 0x0020

CS_HREDRAW = 2
CS_VREDRAW = 1
SW_SHOW = 5
SW_SHOWNORMAL = 1
COLOR_BTNACH = 15
COLOR_BTNFACE = 15

WM_CREATE = 1
WM_DESTROY = 2
WM_SIZE = 5
WM_COMMAND = 273
WM_DROPFILES = 563
WM_CLOSE = 16
WM_SETFONT = 48
WM_GETTEXT = 13
WM_GETTEXTLENGTH = 14
WM_SETTEXT = 12

BN_CLICKED = 0
BM_GETCHECK = 240
BST_CHECKED = 1

LB_ADDSTRING = 384
LB_GETCOUNT = 395
LB_GETSELCOUNT = 400
LB_GETSELITEMS = 401
LB_RESETCONTENT = 388

EM_SETSEL = 177
EM_REPLACESEL = 194
EM_LINESCROLL = 182
EM_GETLINECOUNT = 186
EM_SCROLLCARET = 183

ES_MULTILINE = 4
ES_AUTOVSCROLL = 64
ES_READONLY = 2048
ES_WANTRETURN = 4096

LBS_NOTIFY = 1
LBS_MULTIPLESEL = 8
LBS_HASSTRINGS = 64
LBS_EXTENDEDSEL = 2048
LBS_NOINTEGRALHEIGHT = 256
LBS_DISABLENOSCROLL = 4096

BS_PUSHBUTTON = 0
BS_AUTOCHECKBOX = 3
BS_LEFT = 0

SS_LEFT = 0
SS_CENTERIMAGE = 512

MF_STRING = 0
MF_POPUP = 0x0010
MF_SEPARATOR = 0x0800
MF_CHECKED = 0x0008
MF_UNCHECKED = 0x0000

OFN_ALLOWMULTISELECT = 512
OFN_EXPLORER = 524288
OFN_FILEMUSTEXIST = 4096
OFN_PATHMUSTEXIST = 2048
OFN_NOCHANGEDIR = 8
OFN_HIDEREADONLY = 4

BIF_RETURNONLYFSDIRS = 1
BIF_NEWDIALOGSTYLE = 64

FILE_ATTRIBUTE_HIDDEN = 2
FILE_ATTRIBUTE_SYSTEM = 4
FILE_ATTRIBUTE_NORMAL = 128
FILE_ATTRIBUTE_DIRECTORY = 16
FILE_ATTRIBUTE_REPARSE_POINT = 1024
INVALID_FILE_ATTRIBUTES = 0xFFFFFFFF

MAX_PATH = 260
IDI_APPLICATION = 32512
IDC_ARROW = 32512

MB_OK = 0
MB_ICONERROR = 16
MB_ICONINFORMATION = 64
MB_ICONWARNING = 48
MB_YESNO = 4
MB_DEFBUTTON2 = 256
IDYES = 6

FW_NORMAL = 400
FW_BOLD = 700
DEFAULT_CHARSET = 1
OUT_DEFAULT_PRECIS = 0
CLIP_DEFAULT_PRECIS = 0
DEFAULT_QUALITY = 0
DEFAULT_PITCH = 0

IDC_BTN_ADD_FILE = 2001
IDC_BTN_ADD_FOLDER = 2002
IDC_BTN_REMOVE = 2003
IDC_BTN_CLEAR = 2004
IDC_FILE_LIST = 2005
IDC_CHK_RECURSIVE = 2006
IDC_BTN_HIDDEN = 2007
IDC_BTN_HIDDEN_SYS = 2008
IDC_BTN_NORMAL = 2009
IDC_BTN_REFRESH = 2010
IDC_LOG = 2011
IDC_STATUS = 2012

ID_ABOUT = 2998
ID_LANG_AUTO = 2999
ID_LANG_BASE = 3000

IDC_ABOUT_LINK = 4001
IDC_ABOUT_OK = 4002

WINDOW_CLASS = 'FileAttrToolClass'
ABOUT_CLASS = 'FileAttrAboutClass'
WINDOW_WIDTH = 720
WINDOW_HEIGHT = 580

MARGIN = 10
BTN_HEIGHT = 30
ROW_SPACING = 6
STATUS_HEIGHT = 24

INVALID_HANDLE_VALUE = ctypes.c_void_p(-1).value

WNDPROC = ctypes.WINFUNCTYPE(
    ctypes.c_long, wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM)


class WNDCLASSEXW(ctypes.Structure):
    _fields_ = [
        ('cbSize', wintypes.UINT),
        ('style', wintypes.UINT),
        ('lpfnWndProc', WNDPROC),
        ('cbClsExtra', ctypes.c_int),
        ('cbWndExtra', ctypes.c_int),
        ('hInstance', wintypes.HINSTANCE),
        ('hIcon', wintypes.HICON),
        ('hCursor', wintypes.HANDLE),
        ('hbrBackground', wintypes.HBRUSH),
        ('lpszMenuName', wintypes.LPCWSTR),
        ('lpszClassName', wintypes.LPCWSTR),
        ('hIconSm', wintypes.HICON),
    ]


class OPENFILENAMEW(ctypes.Structure):
    _fields_ = [
        ('lStructSize', wintypes.DWORD),
        ('hwndOwner', wintypes.HWND),
        ('hInstance', wintypes.HINSTANCE),
        ('lpstrFilter', wintypes.LPCWSTR),
        ('lpstrCustomFilter', wintypes.LPWSTR),
        ('nMaxCustFilter', wintypes.DWORD),
        ('nFilterIndex', wintypes.DWORD),
        ('lpstrFile', wintypes.LPWSTR),
        ('nMaxFile', wintypes.DWORD),
        ('lpstrFileTitle', wintypes.LPWSTR),
        ('nMaxFileTitle', wintypes.DWORD),
        ('lpstrInitialDir', wintypes.LPCWSTR),
        ('lpstrTitle', wintypes.LPCWSTR),
        ('Flags', wintypes.DWORD),
        ('nFileOffset', wintypes.WORD),
        ('nFileExtension', wintypes.WORD),
        ('lpstrDefExt', wintypes.LPCWSTR),
        ('lCustData', wintypes.LPARAM),
        ('lpfnHook', ctypes.c_void_p),
        ('lpTemplateName', wintypes.LPCWSTR),
        ('pvReserved', ctypes.c_void_p),
        ('dwReserved', wintypes.DWORD),
        ('FlagsEx', wintypes.DWORD),
    ]


class BROWSEINFOW(ctypes.Structure):
    _fields_ = [
        ('hwndOwner', wintypes.HWND),
        ('pidlRoot', ctypes.c_void_p),
        ('pszDisplayName', wintypes.LPWSTR),
        ('lpszTitle', wintypes.LPCWSTR),
        ('ulFlags', wintypes.UINT),
        ('lpfn', ctypes.c_void_p),
        ('lParam', wintypes.LPARAM),
        ('iImage', ctypes.c_int),
    ]


class WIN32_FIND_DATAW(ctypes.Structure):
    _fields_ = [
        ('dwFileAttributes', wintypes.DWORD),
        ('ftCreationTime', wintypes.FILETIME),
        ('ftLastAccessTime', wintypes.FILETIME),
        ('ftLastWriteTime', wintypes.FILETIME),
        ('nFileSizeHigh', wintypes.DWORD),
        ('nFileSizeLow', wintypes.DWORD),
        ('dwReserved0', wintypes.DWORD),
        ('dwReserved1', wintypes.DWORD),
        ('cFileName', wintypes.WCHAR * MAX_PATH),
        ('cAlternateFileName', wintypes.WCHAR * 14),
    ]


class MSG(ctypes.Structure):
    _fields_ = [
        ('hwnd', wintypes.HWND),
        ('message', wintypes.UINT),
        ('wParam', wintypes.WPARAM),
        ('lParam', wintypes.LPARAM),
        ('time', wintypes.DWORD),
        ('pt', wintypes.POINT),
    ]


class SIZE(ctypes.Structure):
    _fields_ = [('cx', ctypes.c_long), ('cy', ctypes.c_long)]


user32 = ctypes.windll.user32
kernel32 = ctypes.windll.kernel32
shell32 = ctypes.windll.shell32
comdlg32 = ctypes.windll.comdlg32
ole32 = ctypes.windll.ole32
gdi32 = ctypes.windll.gdi32

user32.RegisterClassExW.argtypes = [ctypes.POINTER(WNDCLASSEXW)]
user32.RegisterClassExW.restype = wintypes.ATOM
user32.CreateWindowExW.argtypes = [
    wintypes.DWORD, wintypes.LPCWSTR, wintypes.LPCWSTR, wintypes.DWORD,
    ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
    wintypes.HWND, wintypes.HMENU, wintypes.HINSTANCE, ctypes.c_void_p,
]
user32.CreateWindowExW.restype = wintypes.HWND
user32.ShowWindow.argtypes = [wintypes.HWND, ctypes.c_int]
user32.ShowWindow.restype = wintypes.BOOL
user32.UpdateWindow.argtypes = [wintypes.HWND]
user32.UpdateWindow.restype = wintypes.BOOL
user32.GetMessageW.argtypes = [ctypes.POINTER(MSG), wintypes.HWND, wintypes.UINT, wintypes.UINT]
user32.GetMessageW.restype = ctypes.c_long
user32.TranslateMessage.argtypes = [ctypes.POINTER(MSG)]
user32.TranslateMessage.restype = wintypes.BOOL
user32.DispatchMessageW.argtypes = [ctypes.POINTER(MSG)]
user32.DispatchMessageW.restype = ctypes.c_long
user32.DefWindowProcW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.DefWindowProcW.restype = ctypes.c_long
user32.PostQuitMessage.argtypes = [ctypes.c_int]
user32.PostQuitMessage.restype = None
user32.SendMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
user32.SendMessageW.restype = ctypes.c_long
user32.DestroyWindow.argtypes = [wintypes.HWND]
user32.DestroyWindow.restype = wintypes.BOOL
user32.MoveWindow.argtypes = [
    wintypes.HWND, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, wintypes.BOOL]
user32.MoveWindow.restype = wintypes.BOOL
user32.MessageBoxW.argtypes = [wintypes.HWND, wintypes.LPCWSTR, wintypes.LPCWSTR, wintypes.UINT]
user32.MessageBoxW.restype = ctypes.c_int
user32.LoadIconW.argtypes = [wintypes.HINSTANCE, ctypes.c_void_p]
user32.LoadIconW.restype = wintypes.HICON
user32.LoadCursorW.argtypes = [wintypes.HINSTANCE, ctypes.c_void_p]
user32.LoadCursorW.restype = wintypes.HANDLE
user32.SetProcessDPIAware.argtypes = []
user32.SetProcessDPIAware.restype = wintypes.BOOL
user32.EnableWindow.argtypes = [wintypes.HWND, wintypes.BOOL]
user32.EnableWindow.restype = wintypes.BOOL
user32.SetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPCWSTR]
user32.SetWindowTextW.restype = wintypes.BOOL
user32.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
user32.GetWindowLongW.restype = ctypes.c_long
user32.SetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int, ctypes.c_long]
user32.SetWindowLongW.restype = ctypes.c_long
user32.SetWindowPos.argtypes = [wintypes.HWND, wintypes.HWND, ctypes.c_int, ctypes.c_int,
                                ctypes.c_int, ctypes.c_int, wintypes.UINT]
user32.SetWindowPos.restype = wintypes.BOOL
user32.CreateMenu.argtypes = []
user32.CreateMenu.restype = wintypes.HMENU
user32.CreatePopupMenu.argtypes = []
user32.CreatePopupMenu.restype = wintypes.HMENU
user32.AppendMenuW.argtypes = [wintypes.HMENU, wintypes.UINT, ctypes.c_void_p, wintypes.LPCWSTR]
user32.AppendMenuW.restype = wintypes.BOOL
user32.SetMenu.argtypes = [wintypes.HWND, wintypes.HMENU]
user32.SetMenu.restype = wintypes.BOOL
user32.GetMenu.argtypes = [wintypes.HWND]
user32.GetMenu.restype = wintypes.HMENU
user32.DestroyMenu.argtypes = [wintypes.HMENU]
user32.DestroyMenu.restype = wintypes.BOOL
user32.DrawMenuBar.argtypes = [wintypes.HWND]
user32.DrawMenuBar.restype = wintypes.BOOL
user32.GetDC.argtypes = [wintypes.HWND]
user32.GetDC.restype = wintypes.HDC
user32.ReleaseDC.argtypes = [wintypes.HWND, wintypes.HDC]
user32.ReleaseDC.restype = wintypes.BOOL
user32.GetSystemMetrics.argtypes = [ctypes.c_int]
user32.GetSystemMetrics.restype = ctypes.c_int

kernel32.GetModuleHandleW.argtypes = [wintypes.LPCWSTR]
kernel32.GetModuleHandleW.restype = wintypes.HMODULE
kernel32.SetFileAttributesW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD]
kernel32.SetFileAttributesW.restype = wintypes.BOOL
kernel32.GetFileAttributesW.argtypes = [wintypes.LPCWSTR]
kernel32.GetFileAttributesW.restype = wintypes.DWORD
kernel32.FindFirstFileW.argtypes = [wintypes.LPCWSTR, ctypes.POINTER(WIN32_FIND_DATAW)]
kernel32.FindFirstFileW.restype = wintypes.HANDLE
kernel32.FindNextFileW.argtypes = [wintypes.HANDLE, ctypes.POINTER(WIN32_FIND_DATAW)]
kernel32.FindNextFileW.restype = wintypes.BOOL
kernel32.FindClose.argtypes = [wintypes.HANDLE]
kernel32.FindClose.restype = wintypes.BOOL
kernel32.GetLastError.argtypes = []
kernel32.GetLastError.restype = wintypes.DWORD
kernel32.GetUserDefaultLocaleName.argtypes = [wintypes.LPWSTR, ctypes.c_int]
kernel32.GetUserDefaultLocaleName.restype = ctypes.c_int

shell32.DragAcceptFiles.argtypes = [wintypes.HWND, wintypes.BOOL]
shell32.DragAcceptFiles.restype = None
shell32.DragQueryFileW.argtypes = [wintypes.HANDLE, wintypes.UINT, wintypes.LPWSTR, wintypes.UINT]
shell32.DragQueryFileW.restype = wintypes.UINT
shell32.DragFinish.argtypes = [wintypes.HANDLE]
shell32.DragFinish.restype = None
shell32.SHBrowseForFolderW.argtypes = [ctypes.POINTER(BROWSEINFOW)]
shell32.SHBrowseForFolderW.restype = ctypes.c_void_p
shell32.SHGetPathFromIDListW.argtypes = [ctypes.c_void_p, wintypes.LPWSTR]
shell32.SHGetPathFromIDListW.restype = wintypes.BOOL
shell32.ShellExecuteW.argtypes = [wintypes.HWND, wintypes.LPCWSTR, wintypes.LPCWSTR,
                                  wintypes.LPCWSTR, wintypes.LPCWSTR, ctypes.c_int]
shell32.ShellExecuteW.restype = ctypes.c_void_p

comdlg32.GetOpenFileNameW.argtypes = [ctypes.POINTER(OPENFILENAMEW)]
comdlg32.GetOpenFileNameW.restype = wintypes.BOOL

ole32.CoInitialize.argtypes = [ctypes.c_void_p]
ole32.CoInitialize.restype = ctypes.c_long
ole32.CoUninitialize.argtypes = []
ole32.CoUninitialize.restype = None
ole32.CoTaskMemFree.argtypes = [ctypes.c_void_p]
ole32.CoTaskMemFree.restype = None

gdi32.CreateFontW.argtypes = [
    ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
    wintypes.DWORD, wintypes.DWORD, wintypes.DWORD, wintypes.DWORD,
    wintypes.DWORD, wintypes.DWORD, wintypes.DWORD, wintypes.DWORD, wintypes.LPCWSTR]
gdi32.CreateFontW.restype = wintypes.HFONT
gdi32.DeleteObject.argtypes = [wintypes.HGDIOBJ]
gdi32.DeleteObject.restype = wintypes.BOOL
gdi32.GetTextExtentPoint32W.argtypes = [wintypes.HDC, wintypes.LPCWSTR, ctypes.c_int,
                                        ctypes.POINTER(SIZE)]
gdi32.GetTextExtentPoint32W.restype = wintypes.BOOL

# ---- 图标加载 -------------------------------------------------------------
# 让程序在 PyInstaller 单文件解压后的临时目录里找到 ico。
def resource_path(rel):
    base = getattr(sys, '_MEIPASS', os.path.dirname(os.path.abspath(__file__)))
    return os.path.join(base, rel)


IMAGE_ICON = 1
LR_LOADFROMFILE = 0x10
user32.LoadImageW.argtypes = [wintypes.HINSTANCE, wintypes.LPCWSTR, wintypes.UINT,
                              ctypes.c_int, ctypes.c_int, wintypes.UINT]
user32.LoadImageW.restype = wintypes.HICON

_ICON_HANDLES = []


def load_app_icons():
    """从随程序打包的 ico 加载大/小图标 HICON，返回 (hicon_big, hicon_small)。"""
    path = resource_path('fileattr_v1.ico')
    big = user32.LoadImageW(None, path, IMAGE_ICON, 32, 32, LR_LOADFROMFILE)
    small = user32.LoadImageW(None, path, IMAGE_ICON, 16, 16, LR_LOADFROMFILE)
    for h in (big, small):
        if h:
            _ICON_HANDLES.append(h)
    return big, small


# ---- 多语言 ---------------------------------------------------------------
class Lang(object):
    """运行时语言状态。所有界面文本通过 TR()/TF() 取用。"""

    def __init__(self, tag='zh-CN'):
        self.tag = tag
        self.data = LOCALES.get(tag, LOCALES['zh-CN'])

    def set(self, tag):
        if tag in LOCALES:
            self.tag = tag
            self.data = LOCALES[tag]
            return True
        return False

    def t(self, key):
        v = self.data.get(key)
        if v is None:
            v = LOCALES['en-US'].get(key, key)
        return v

    def fmt(self, key, *args):
        try:
            return self.t(key) % args
        except Exception:
            return self.t(key)


LANG = Lang()


def TR(key):
    return LANG.t(key)


def TF(key, *args):
    return LANG.fmt(key, *args)


def normalize_tag(tag):
    """把系统 BCP 47 标签归一到 23 个受支持标签之一。"""
    if not tag:
        return None
    low = tag.strip().lower().replace('_', '-')
    if low in LOCALES:
        return low
    if low in FALLBACK:
        return FALLBACK[low]
    # 逐级回退：zh-Hans-CN -> zh-Hans -> zh
    parts = low.split('-')
    for i in range(len(parts) - 1, 0, -1):
        prefix = '-'.join(parts[:i])
        if prefix in FALLBACK:
            return FALLBACK[prefix]
    return None


def detect_system_lang():
    buf = ctypes.create_unicode_buffer(85)
    try:
        if kernel32.GetUserDefaultLocaleName(buf, 85) > 0:
            return normalize_tag(buf.value)
    except Exception:
        pass
    return None


def config_path():
    base = os.environ.get('LOCALAPPDATA') or os.path.expanduser('~')
    folder = os.path.join(base, 'Xuanhhx', 'FileAttrTool')
    try:
        os.makedirs(folder, exist_ok=True)
    except Exception:
        pass
    return os.path.join(folder, 'lang.txt')


def load_saved_lang():
    # 1) 配置文件（优先级最高，运行时切换语言会写这里）
    try:
        with open(config_path(), 'r', encoding='utf-8-sig') as f:
            tag = normalize_tag(f.read().strip())
            if tag:
                return tag
    except Exception:
        pass
    # 2) 注册表
    try:
        import winreg
        key = winreg.OpenKey(winreg.HKEY_CURRENT_USER,
                             r'Software\Xuanhhx\FileAttrTool')
        val, _ = winreg.QueryValueEx(key, 'Language')
        winreg.CloseKey(key)
        tag = normalize_tag(val)
        if tag:
            return tag
    except Exception:
        pass
    return None


def save_lang(tag):
    try:
        with open(config_path(), 'w', encoding='utf-8') as f:
            f.write(tag)
    except Exception:
        pass
    try:
        import winreg
        key = winreg.CreateKey(winreg.HKEY_CURRENT_USER,
                               r'Software\Xuanhhx\FileAttrTool')
        winreg.SetValueEx(key, 'Language', 0, winreg.REG_SZ, tag)
        winreg.CloseKey(key)
    except Exception:
        pass


def init_lang():
    """命令行 --lang= 优先，其次配置文件/注册表，最后跟随系统。"""
    for arg in sys.argv[1:]:
        if arg.startswith('--lang='):
            tag = normalize_tag(arg[7:])
            if tag:
                LANG.set(tag)
                return
    saved = load_saved_lang()
    if saved:
        LANG.set(saved)
        return
    system = detect_system_lang()
    if system:
        LANG.set(system)


# ---- 通用辅助函数 ---------------------------------------------------------
def send_msg_string(hwnd, msg, wparam, text):
    """向控件发送需要字符串指针的消息，返回 SendMessageW 的结果"""
    buf = ctypes.create_unicode_buffer(text)
    return user32.SendMessageW(hwnd, msg, wparam, ctypes.addressof(buf))


def get_window_text(hwnd):
    """获取窗口文本"""
    length = user32.SendMessageW(hwnd, WM_GETTEXTLENGTH, 0, 0)
    if length <= 0:
        return ''
    buf = ctypes.create_unicode_buffer(length + 1)
    user32.SendMessageW(hwnd, WM_GETTEXT, length + 1, ctypes.addressof(buf))
    return buf.value


class FileAttrApp:
    """主应用程序类"""

    def __init__(self):
        self.hwnd = None
        self.hinstance = kernel32.GetModuleHandleW(None)
        self.controls = {}
        self.file_list = []
        self.hfont = None
        self.wndproc_ref = None
        self.about_proc_ref = None
        self.about_hwnd = None
        self.processing = False

    # ---- 创建与字体 -------------------------------------------------------
    def create(self):
        """注册窗口类并创建主窗口"""
        try:
            user32.SetProcessDPIAware()
        except Exception:
            pass
        self.wndproc_ref = WNDPROC(self._wndproc)
        wc = WNDCLASSEXW()
        wc.cbSize = ctypes.sizeof(WNDCLASSEXW)
        wc.style = CS_HREDRAW | CS_VREDRAW
        wc.lpfnWndProc = self.wndproc_ref
        wc.cbClsExtra = 0
        wc.cbWndExtra = 0
        wc.hInstance = self.hinstance
        # 原版: wc.hIcon = user32.LoadIconW(None, IDI_APPLICATION)  -> 系统默认图标
        # 修复: 用随程序打包的设计图标
        hicon_big, hicon_small = load_app_icons()
        wc.hIcon = hicon_big if hicon_big else user32.LoadIconW(None, IDI_APPLICATION)
        wc.hCursor = user32.LoadCursorW(None, IDC_ARROW)
        wc.hbrBackground = ctypes.c_void_p(COLOR_BTNFACE + 1)
        wc.lpszMenuName = None
        wc.lpszClassName = WINDOW_CLASS
        wc.hIconSm = hicon_small if hicon_small else None
        atom = user32.RegisterClassExW(ctypes.byref(wc))
        if atom == 0:
            err = kernel32.GetLastError()
            raise RuntimeError(f'RegisterClassExW failed: {err}')
        ex_style = WS_EX_LAYOUTRTL | WS_EX_RTLREADING if LANG.data.get('rtl') else 0
        self.hwnd = user32.CreateWindowExW(
            ex_style, WINDOW_CLASS, TR('title'), WS_OVERLAPPEDWINDOW,
            100, 50, WINDOW_WIDTH, WINDOW_HEIGHT,
            None, None, self.hinstance, None)
        if not self.hwnd:
            err = kernel32.GetLastError()
            raise RuntimeError(f'CreateWindowExW failed: {err}')
        shell32.DragAcceptFiles(self.hwnd, True)
        user32.ShowWindow(self.hwnd, SW_SHOW)
        user32.UpdateWindow(self.hwnd)

    def _create_font(self, bold=False):
        """按当前语言选用合适字体（中日韩与阿拉伯语各自指定字体）。"""
        face = LANG.data.get('font') or 'Segoe UI'
        return gdi32.CreateFontW(
            14, 0, 0, 0, FW_BOLD if bold else FW_NORMAL, 0, 0, 0,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, face)

    def _set_font_all(self):
        old = self.hfont
        self.hfont = self._create_font()
        if self.hfont:
            for ctrl_hwnd in self.controls.values():
                user32.SendMessageW(ctrl_hwnd, WM_SETFONT, self.hfont, 0)
        if old:
            gdi32.DeleteObject(old)

    # ---- 消息循环 ---------------------------------------------------------
    def _wndproc(self, hwnd, msg, wparam, lparam):
        """主窗口过程"""
        try:
            if msg == WM_CREATE:
                self._on_create(hwnd)
                return 0
            if msg == WM_SIZE:
                self._on_size(hwnd, wparam, lparam)
                return 0
            if msg == WM_COMMAND:
                self._on_command(hwnd, wparam, lparam)
                return 0
            if msg == WM_DROPFILES:
                self._on_drop_files(hwnd, wparam)
                return 0
            if msg == WM_CLOSE:
                self._on_close(hwnd)
                return 0
            if msg == WM_DESTROY:
                self._on_destroy(hwnd)
                return 0
            return user32.DefWindowProcW(hwnd, msg, wparam, lparam)
        except Exception as e:
            try:
                user32.MessageBoxW(None, str(e), TR('title'), MB_ICONERROR)
            except Exception:
                pass
            return user32.DefWindowProcW(hwnd, msg, wparam, lparam)

    def _on_create(self, hwnd):
        self.hwnd = hwnd
        self._create_menu()
        self._create_button(hwnd, TR('btn_add_file'), IDC_BTN_ADD_FILE)
        self._create_button(hwnd, TR('btn_add_folder'), IDC_BTN_ADD_FOLDER)
        self._create_button(hwnd, TR('btn_remove'), IDC_BTN_REMOVE)
        self._create_button(hwnd, TR('btn_clear'), IDC_BTN_CLEAR)
        self.controls[IDC_FILE_LIST] = user32.CreateWindowExW(
            WS_EX_CLIENTEDGE, 'LISTBOX', '',
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL
            | LBS_NOTIFY | LBS_MULTIPLESEL | LBS_EXTENDEDSEL
            | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | LBS_DISABLENOSCROLL,
            0, 0, 0, 0, hwnd, IDC_FILE_LIST, self.hinstance, None)
        self.controls[IDC_CHK_RECURSIVE] = user32.CreateWindowExW(
            0, 'BUTTON', TR('chk_recursive'),
            WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | BS_LEFT,
            0, 0, 0, 0, hwnd, IDC_CHK_RECURSIVE, self.hinstance, None)
        self._create_button(hwnd, TR('btn_hidden'), IDC_BTN_HIDDEN)
        self._create_button(hwnd, TR('btn_hidden_sys'), IDC_BTN_HIDDEN_SYS)
        self._create_button(hwnd, TR('btn_normal'), IDC_BTN_NORMAL)
        self._create_button(hwnd, TR('btn_refresh'), IDC_BTN_REFRESH)
        self.controls[IDC_LOG] = user32.CreateWindowExW(
            WS_EX_CLIENTEDGE, 'EDIT', '',
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL
            | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | ES_WANTRETURN,
            0, 0, 0, 0, hwnd, IDC_LOG, self.hinstance, None)
        self.controls[IDC_STATUS] = user32.CreateWindowExW(
            0, 'STATIC', TR('status_ready'),
            WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
            0, 0, 0, 0, hwnd, IDC_STATUS, self.hinstance, None)
        self._set_font_all()
        self._log(TR('log_started'))
        self._log(TR('log_tip'))
        self._log('')

    def _create_button(self, parent, text, ctrl_id):
        self.controls[ctrl_id] = user32.CreateWindowExW(
            0, 'BUTTON', text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
            0, 0, 0, 0, parent, ctrl_id, self.hinstance, None)

    # ---- 菜单与语言切换 ---------------------------------------------------
    def _create_menu(self):
        hmenu = user32.CreateMenu()
        lang_menu = user32.CreatePopupMenu()
        user32.AppendMenuW(lang_menu, MF_STRING, ID_LANG_AUTO, TR('menu_auto'))
        user32.AppendMenuW(lang_menu, MF_SEPARATOR, 0, None)
        for i, tag in enumerate(TAGS):
            name = LOCALES[tag]['name']
            checked = MF_CHECKED if tag == LANG.tag else MF_UNCHECKED
            user32.AppendMenuW(lang_menu, MF_STRING | checked,
                               ID_LANG_BASE + i, name)
        user32.AppendMenuW(hmenu, MF_POPUP, lang_menu, TR('menu_lang'))
        user32.AppendMenuW(hmenu, MF_STRING, ID_ABOUT, TR('menu_about'))
        user32.SetMenu(self.hwnd, hmenu)
        user32.DrawMenuBar(self.hwnd)

    def _rebuild_menu(self):
        old = user32.GetMenu(self.hwnd)
        self._create_menu()
        if old:
            user32.DestroyMenu(old)

    def set_language(self, tag):
        if not LANG.set(tag):
            return
        save_lang(tag)
        user32.SetWindowTextW(self.hwnd, TR('title'))
        text_map = {
            IDC_BTN_ADD_FILE: 'btn_add_file',
            IDC_BTN_ADD_FOLDER: 'btn_add_folder',
            IDC_BTN_REMOVE: 'btn_remove',
            IDC_BTN_CLEAR: 'btn_clear',
            IDC_CHK_RECURSIVE: 'chk_recursive',
            IDC_BTN_HIDDEN: 'btn_hidden',
            IDC_BTN_HIDDEN_SYS: 'btn_hidden_sys',
            IDC_BTN_NORMAL: 'btn_normal',
            IDC_BTN_REFRESH: 'btn_refresh',
            IDC_STATUS: 'status_ready',
        }
        for ctrl_id, key in text_map.items():
            if ctrl_id in self.controls:
                send_msg_string(self.controls[ctrl_id], WM_SETTEXT, 0, TR(key))
        self._set_font_all()
        ex = user32.GetWindowLongW(self.hwnd, GWL_EXSTYLE)
        if LANG.data.get('rtl'):
            ex |= WS_EX_LAYOUTRTL | WS_EX_RTLREADING
        else:
            ex &= ~(WS_EX_LAYOUTRTL | WS_EX_RTLREADING)
        user32.SetWindowLongW(self.hwnd, GWL_EXSTYLE, ex)
        user32.SetWindowPos(self.hwnd, None, 0, 0, 0, 0,
                            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED)
        self._rebuild_menu()
        self._log(TF('status_items', len(self.file_list)))

    # ---- 关于对话框 -------------------------------------------------------
    def _about_wndproc(self, hwnd, msg, wparam, lparam):
        if msg == WM_COMMAND:
            ctrl = wparam & 0xFFFF
            if ctrl == IDC_ABOUT_LINK:
                try:
                    shell32.ShellExecuteW(hwnd, 'open', REPO_URL, None, None, SW_SHOWNORMAL)
                except Exception:
                    pass
                return 0
            if ctrl == IDC_ABOUT_OK:
                user32.DestroyWindow(hwnd)
                return 0
        if msg == WM_CLOSE:
            user32.DestroyWindow(hwnd)
            return 0
        if msg == WM_DESTROY:
            self.about_hwnd = None
            return 0
        return user32.DefWindowProcW(hwnd, msg, wparam, lparam)

    def show_about(self):
        if self.about_hwnd:
            return
        self.about_proc_ref = WNDPROC(self._about_wndproc)
        wc = WNDCLASSEXW()
        wc.cbSize = ctypes.sizeof(WNDCLASSEXW)
        wc.style = CS_HREDRAW | CS_VREDRAW
        wc.lpfnWndProc = self.about_proc_ref
        wc.cbClsExtra = 0
        wc.cbWndExtra = 0
        wc.hInstance = self.hinstance
        hicon_big, hicon_small = load_app_icons()
        wc.hIcon = hicon_big if hicon_big else user32.LoadIconW(None, IDI_APPLICATION)
        wc.hCursor = user32.LoadCursorW(None, IDC_ARROW)
        wc.hbrBackground = ctypes.c_void_p(COLOR_BTNFACE + 1)
        wc.lpszClassName = ABOUT_CLASS
        wc.hIconSm = hicon_small if hicon_small else None
        user32.RegisterClassExW(ctypes.byref(wc))

        w, h = 460, 260
        sw, sh = user32.GetSystemMetrics(0), user32.GetSystemMetrics(1)
        x = max(0, (sw - w) // 2)
        y = max(0, (sh - h) // 2)
        self.about_hwnd = user32.CreateWindowExW(
            0, ABOUT_CLASS, TR('menu_about'),
            WS_OVERLAPPEDWINDOW & ~(WS_VSCROLL | WS_HSCROLL),
            x, y, w, h, self.hwnd, None, self.hinstance, None)
        if not self.about_hwnd:
            return
        font = self._create_font()

        def label(text, xx, yy, ww, hh):
            hw = user32.CreateWindowExW(0, 'STATIC', text,
                                        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                                        xx, yy, ww, hh, self.about_hwnd, 0,
                                        self.hinstance, None)
            user32.SendMessageW(hw, WM_SETFONT, font, 0)
            return hw

        def button(text, cid, xx, yy, ww, hh):
            hw = user32.CreateWindowExW(0, 'BUTTON', text,
                                        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
                                        xx, yy, ww, hh, self.about_hwnd, cid,
                                        self.hinstance, None)
            user32.SendMessageW(hw, WM_SETFONT, font, 0)
            return hw

        label(TR('title'), 20, 18, 420, 30)
        label(TR('a_desc'), 20, 52, 420, 42)
        label('%s: %s' % (TR('a_author'), AUTHOR), 20, 100, 420, 26)
        label('%s:' % TR('a_repo'), 20, 132, 80, 28)
        button(REPO_URL, IDC_ABOUT_LINK, 108, 130, 330, 30)
        button(TR('a_ok'), IDC_ABOUT_OK, 350, 180, 88, 30)
        user32.ShowWindow(self.about_hwnd, SW_SHOW)
        user32.UpdateWindow(self.about_hwnd)

        msg = MSG()
        while self.about_hwnd:
            ret = user32.GetMessageW(ctypes.byref(msg), None, 0, 0)
            if ret <= 0:
                break
            user32.TranslateMessage(ctypes.byref(msg))
            user32.DispatchMessageW(ctypes.byref(msg))
        gdi32.DeleteObject(font)

    # ---- 布局 -------------------------------------------------------------
    def _text_width(self, text):
        hdc = user32.GetDC(self.hwnd)
        if not hdc:
            return len(text) * 9
        sz = SIZE()
        try:
            gdi32.GetTextExtentPoint32W(hdc, text, len(text), ctypes.byref(sz))
            return sz.cx
        except Exception:
            return len(text) * 9
        finally:
            user32.ReleaseDC(self.hwnd, hdc)

    def _layout_row(self, btn_ids, x, y, w):
        """按文本实测宽度分配按钮宽度，避免德语/俄语长标签被截断。"""
        texts = [get_window_text(self.controls[bid]) for bid in btn_ids]
        widths = [max(96, self._text_width(t) + 26) for t in texts]
        avail = w - ROW_SPACING * (len(btn_ids) - 1)
        total = sum(widths)
        if total > avail:
            ratio = float(avail) / total
            widths = [max(50, int(v * ratio)) for v in widths]
        else:
            extra = (avail - total) // len(btn_ids)
            widths = [v + extra for v in widths]
            widths[-1] += avail - sum(widths)
        cursor = x
        for bid, bw in zip(btn_ids, widths):
            user32.MoveWindow(self.controls[bid], cursor, y, bw, BTN_HEIGHT, True)
            cursor += bw + ROW_SPACING

    def _on_size(self, hwnd, wparam, lparam):
        if IDC_FILE_LIST not in self.controls:
            return
        width = lparam & 0xFFFF
        height = (lparam >> 16) & 0xFFFF
        x = MARGIN
        w = width - 2 * MARGIN
        y = MARGIN
        self._layout_row([IDC_BTN_ADD_FILE, IDC_BTN_ADD_FOLDER,
                          IDC_BTN_REMOVE, IDC_BTN_CLEAR], x, y, w)
        y2 = y + BTN_HEIGHT + ROW_SPACING
        remaining = (height - y2 - BTN_HEIGHT - STATUS_HEIGHT
                     - 3 * ROW_SPACING - BTN_HEIGHT - ROW_SPACING)
        list_h = max(80, int(remaining * 0.45))
        user32.MoveWindow(self.controls[IDC_FILE_LIST], x, y2, w, list_h, True)
        y3 = y2 + list_h + ROW_SPACING
        user32.MoveWindow(self.controls[IDC_CHK_RECURSIVE], x, y3, w, BTN_HEIGHT, True)
        y4 = y3 + BTN_HEIGHT + ROW_SPACING
        self._layout_row([IDC_BTN_HIDDEN, IDC_BTN_HIDDEN_SYS,
                          IDC_BTN_NORMAL, IDC_BTN_REFRESH], x, y4, w)
        y5 = y4 + BTN_HEIGHT + ROW_SPACING
        log_h = height - y5 - STATUS_HEIGHT - ROW_SPACING
        if log_h < 50:
            log_h = 50
        user32.MoveWindow(self.controls[IDC_LOG], x, y5, w, log_h, True)
        y6 = height - STATUS_HEIGHT
        user32.MoveWindow(self.controls[IDC_STATUS], x, y6, w, STATUS_HEIGHT, True)

    # ---- 命令 -------------------------------------------------------------
    def _on_command(self, hwnd, wparam, lparam):
        ctrl_id = wparam & 0xFFFF
        notify_code = (wparam >> 16) & 0xFFFF
        if ID_LANG_BASE <= ctrl_id < ID_LANG_BASE + len(TAGS):
            self.set_language(TAGS[ctrl_id - ID_LANG_BASE])
            return
        if ctrl_id == ID_LANG_AUTO:
            tag = detect_system_lang() or 'zh-CN'
            self.set_language(tag)
            return
        if ctrl_id == ID_ABOUT:
            self.show_about()
            return
        if notify_code != BN_CLICKED:
            return
        if ctrl_id == IDC_BTN_ADD_FILE:
            self._browse_files()
            return
        if ctrl_id == IDC_BTN_ADD_FOLDER:
            self._browse_folder()
            return
        if ctrl_id == IDC_BTN_REMOVE:
            self._remove_selected()
            return
        if ctrl_id == IDC_BTN_CLEAR:
            self._clear_list()
            return
        if ctrl_id == IDC_BTN_HIDDEN:
            self._set_attributes(FILE_ATTRIBUTE_HIDDEN, TR('attr_hidden'))
            return
        if ctrl_id == IDC_BTN_HIDDEN_SYS:
            self._set_attributes(FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM,
                                 TR('attr_hidden_sys'))
            return
        if ctrl_id == IDC_BTN_NORMAL:
            self._set_attributes(FILE_ATTRIBUTE_NORMAL, TR('attr_normal'))
            return
        if ctrl_id == IDC_BTN_REFRESH:
            self._refresh_status()
            return

    def _on_drop_files(self, hwnd, hdrop):
        count = shell32.DragQueryFileW(hdrop, 0xFFFFFFFF, None, 0)
        added = 0
        for i in range(count):
            length = shell32.DragQueryFileW(hdrop, i, None, 0)
            buf = ctypes.create_unicode_buffer(length + 1)
            shell32.DragQueryFileW(hdrop, i, buf, length + 1)
            path = buf.value
            if self._add_path(path):
                added += 1
        shell32.DragFinish(hdrop)
        if added > 0:
            self._log(TF('log_drag_added', added))
            self._update_status(TF('status_items', len(self.file_list)))
            self._refresh_listbox()

    def _on_close(self, hwnd):
        if self.processing:
            user32.MessageBoxW(hwnd, TR('msg_busy'), TR('title'), MB_ICONWARNING)
            return
        user32.DestroyWindow(hwnd)

    def _on_destroy(self, hwnd):
        user32.PostQuitMessage(0)

    # ---- 业务逻辑 ---------------------------------------------------------
    def _add_path(self, path):
        """添加路径到列表，去重。返回是否新增。"""
        path = os.path.normpath(path)
        for p, _ in self.file_list:
            if os.path.normpath(p).lower() == path.lower():
                return False
        display = path
        if len(path) > 80:
            display = '...' + path[-77:]
        self.file_list.append((path, display))
        return True

    def _refresh_listbox(self):
        """刷新 ListBox 显示"""
        lb = self.controls[IDC_FILE_LIST]
        user32.SendMessageW(lb, LB_RESETCONTENT, 0, 0)
        for path, display in self.file_list:
            send_msg_string(lb, LB_ADDSTRING, 0, display)

    def _browse_files(self):
        """打开文件选择对话框（多选）"""
        file_buf = ctypes.create_unicode_buffer(65536)
        filter_buf = ctypes.create_unicode_buffer(
            (TR('filter_all') + '\x00*.*\x00'))
        ofn = OPENFILENAMEW()
        ofn.lStructSize = ctypes.sizeof(OPENFILENAMEW)
        ofn.hwndOwner = self.hwnd
        ofn.hInstance = None
        ofn.lpstrFilter = ctypes.addressof(filter_buf)
        ofn.lpstrCustomFilter = None
        ofn.nMaxCustFilter = 0
        ofn.nFilterIndex = 1
        ofn.lpstrFile = ctypes.cast(file_buf, wintypes.LPWSTR)
        ofn.nMaxFile = 65536
        ofn.lpstrFileTitle = None
        ofn.nMaxFileTitle = 0
        ofn.lpstrInitialDir = None
        ofn.lpstrTitle = TR('dlg_open_title')
        ofn.Flags = (OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST
                     | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY)
        ofn.nFileOffset = 0
        ofn.nFileExtension = 0
        ofn.lpstrDefExt = None
        ofn.lCustData = 0
        ofn.lpfnHook = None
        ofn.lpTemplateName = None
        ofn.pvReserved = None
        ofn.dwReserved = 0
        ofn.FlagsEx = 0
        if comdlg32.GetOpenFileNameW(ctypes.byref(ofn)):
            addr = ctypes.addressof(file_buf)
            parts = []
            offset = 0
            max_offset = 65536 * 2
            while offset < max_offset:
                s = ctypes.wstring_at(addr + offset)
                if not s:
                    break
                parts.append(s)
                offset += (len(s) + 1) * 2
            added = 0
            if len(parts) == 1:
                if self._add_path(parts[0]):
                    added += 1
            elif len(parts) >= 2:
                directory = parts[0]
                for filename in parts[1:]:
                    full_path = os.path.join(directory, filename)
                    if self._add_path(full_path):
                        added += 1
            if added > 0:
                self._log(TF('log_browse_added', added))
                self._update_status(TF('status_items', len(self.file_list)))
                self._refresh_listbox()
            else:
                if len(parts) > 0:
                    self._log(TR('log_dup'))

    def _browse_folder(self):
        """打开文件夹选择对话框"""
        display_buf = ctypes.create_unicode_buffer(MAX_PATH)
        bi = BROWSEINFOW()
        bi.hwndOwner = self.hwnd
        bi.pidlRoot = None
        bi.pszDisplayName = ctypes.cast(display_buf, wintypes.LPWSTR)
        bi.lpszTitle = TR('dlg_folder_title')
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE
        bi.lpfn = None
        bi.lParam = 0
        bi.iImage = 0
        pidl = shell32.SHBrowseForFolderW(ctypes.byref(bi))
        if pidl:
            path_buf = ctypes.create_unicode_buffer(MAX_PATH)
            if shell32.SHGetPathFromIDListW(pidl, path_buf):
                folder_path = path_buf.value
                if folder_path and self._add_path(folder_path):
                    self._log(TF('log_folder_added', folder_path))
                    self._update_status(TF('status_items', len(self.file_list)))
                    self._refresh_listbox()
            ole32.CoTaskMemFree(pidl)

    def _remove_selected(self):
        """移除选中的列表项"""
        lb = self.controls[IDC_FILE_LIST]
        sel_count = user32.SendMessageW(lb, LB_GETSELCOUNT, 0, 0)
        if sel_count <= 0:
            user32.MessageBoxW(self.hwnd, TR('msg_no_select'),
                               TR('title'), MB_ICONINFORMATION)
            return
        sel_items = (wintypes.DWORD * sel_count)()
        user32.SendMessageW(lb, LB_GETSELITEMS, sel_count, ctypes.addressof(sel_items))
        indices_to_remove = sorted([sel_items[i] for i in range(sel_count)], reverse=True)
        for idx in indices_to_remove:
            if 0 <= idx < len(self.file_list):
                path, _ = self.file_list[idx]
                self._log(TF('log_removed', path))
                del self.file_list[idx]
        self._refresh_listbox()
        self._update_status(TF('status_list', len(self.file_list)))

    def _clear_list(self):
        if not self.file_list:
            return
        result = user32.MessageBoxW(
            self.hwnd, TR('msg_clear_confirm'), TR('title'),
            MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING)
        if result == IDYES:
            count = len(self.file_list)
            self.file_list.clear()
            self._refresh_listbox()
            self._log(TF('log_cleared', count))
            self._update_status(TR('status_cleared'))

    def _set_attributes(self, attrs, label):
        """为列表中的所有项目设置文件属性"""
        if not self.file_list:
            user32.MessageBoxW(self.hwnd, TR('msg_empty'),
                               TR('title'), MB_ICONINFORMATION)
            return
        recursive = self._is_checkbox_checked(IDC_CHK_RECURSIVE)
        self.processing = True
        self._set_controls_enabled(False)
        try:
            success_count = 0
            fail_count = 0
            total_recursive = 0
            for path, display in self.file_list:
                ok, sub_count = self._set_attr_recursive(
                    path, attrs, label, recursive, is_top=True)
                if ok:
                    success_count += 1
                    if sub_count > 0:
                        total_recursive += sub_count
                        self._log(TF('log_ok_sub', label, path, sub_count))
                    else:
                        self._log(TF('log_ok', label, path))
                else:
                    fail_count += 1
                    err_code = kernel32.GetLastError()
                    err_msg = ctypes.FormatError(err_code) if err_code else TR('err_unknown')
                    self._log(TF('log_fail', label, path, err_msg.strip()))
            self._log('')
            if recursive and total_recursive > 0:
                self._log(TF('log_done_sub', success_count, fail_count, total_recursive))
            else:
                self._log(TF('log_done', success_count, fail_count))
            self._log('')
            if fail_count > 0:
                self._update_status(TF('status_done', success_count, fail_count))
            else:
                self._update_status(TF('status_done_ok', success_count, label))
        finally:
            self.processing = False
            self._set_controls_enabled(True)

    def _set_attr_recursive(self, path, attrs, label, recursive, is_top=False, depth=0):
        """
        递归设置文件属性。
        返回 (success: bool, sub_item_count: int)
        """
        sub_count = 0
        result = kernel32.SetFileAttributesW(path, attrs)
        if not result:
            if attrs == FILE_ATTRIBUTE_NORMAL:
                current = kernel32.GetFileAttributesW(path)
                if current != INVALID_FILE_ATTRIBUTES:
                    new_attrs = current & ~(FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)
                    result = kernel32.SetFileAttributesW(path, new_attrs)
                    if not result:
                        return False, 0
                else:
                    return False, 0
            else:
                return False, 0
        if is_top:
            self._log(TF('log_processing', path))
        if recursive and os.path.isdir(path):
            sub_count += self._process_folder_recursive(path, attrs, depth + 1)
        return True, sub_count

    def _process_folder_recursive(self, folder_path, attrs, depth):
        """递归处理文件夹内的所有文件和子文件夹"""
        if depth > 20:
            return 0
        count = 0
        search_pattern = os.path.join(folder_path, '*')
        find_data = WIN32_FIND_DATAW()
        h_find = kernel32.FindFirstFileW(search_pattern, ctypes.byref(find_data))
        if h_find == INVALID_HANDLE_VALUE or not h_find:
            return 0
        try:
            while True:
                name = find_data.cFileName
                if name == '.' or name == '..':
                    if not kernel32.FindNextFileW(h_find, ctypes.byref(find_data)):
                        break
                    continue
                if find_data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT:
                    if not kernel32.FindNextFileW(h_find, ctypes.byref(find_data)):
                        break
                    continue
                full_path = os.path.join(folder_path, name)
                result = kernel32.SetFileAttributesW(full_path, attrs)
                if not result and attrs == FILE_ATTRIBUTE_NORMAL:
                    current = kernel32.GetFileAttributesW(full_path)
                    if current != INVALID_FILE_ATTRIBUTES:
                        new_attrs = current & ~(FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)
                        kernel32.SetFileAttributesW(full_path, new_attrs)
                count += 1
                if find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY:
                    count += self._process_folder_recursive(full_path, attrs, depth + 1)
                if not kernel32.FindNextFileW(h_find, ctypes.byref(find_data)):
                    break
        finally:
            kernel32.FindClose(h_find)
        return count

    def _refresh_status(self):
        """刷新并显示当前列表中各项目的属性状态"""
        if not self.file_list:
            self._log(TR('log_empty'))
            return
        self._log(TR('log_status_header'))
        for path, display in self.file_list:
            attrs = kernel32.GetFileAttributesW(path)
            if attrs == INVALID_FILE_ATTRIBUTES:
                self._log(TF('log_unreadable', display))
                continue
            flags = []
            if attrs & FILE_ATTRIBUTE_HIDDEN:
                flags.append(TR('flag_hidden'))
            if attrs & FILE_ATTRIBUTE_SYSTEM:
                flags.append(TR('flag_system'))
            if attrs & FILE_ATTRIBUTE_DIRECTORY:
                flags.append(TR('flag_dir'))
            if not flags:
                flags_str = TR('flag_normal')
            else:
                flags_str = ' + '.join(flags)
            self._log(display)
            self._log('    -> ' + flags_str)
        self._log(TR('log_status_footer'))
        self._log('')
        self._update_status(TF('log_refreshed', len(self.file_list)))

    def _is_checkbox_checked(self, ctrl_id):
        result = user32.SendMessageW(self.controls[ctrl_id], BM_GETCHECK, 0, 0)
        return result == BST_CHECKED

    def _set_controls_enabled(self, enabled):
        """启用/禁用所有操作按钮"""
        btn_ids = [
            IDC_BTN_ADD_FILE, IDC_BTN_ADD_FOLDER, IDC_BTN_REMOVE, IDC_BTN_CLEAR,
            IDC_BTN_HIDDEN, IDC_BTN_HIDDEN_SYS, IDC_BTN_NORMAL, IDC_BTN_REFRESH]
        for btn_id in btn_ids:
            if btn_id in self.controls:
                user32.EnableWindow(self.controls[btn_id], enabled)

    def _log(self, message):
        """向日志区域追加文本"""
        timestamp = time.strftime('%H:%M:%S')
        line = f'[{timestamp}] {message}\r\n'
        log_hwnd = self.controls[IDC_LOG]
        text_len = user32.SendMessageW(log_hwnd, WM_GETTEXTLENGTH, 0, 0)
        user32.SendMessageW(log_hwnd, EM_SETSEL, text_len, text_len)
        send_msg_string(log_hwnd, EM_REPLACESEL, 0, line)
        user32.SendMessageW(log_hwnd, EM_SCROLLCARET, 0, 0)

    def _update_status(self, text):
        """更新状态栏文本"""
        send_msg_string(self.controls[IDC_STATUS], WM_SETTEXT, 0, text)

    def run(self):
        """运行消息循环"""
        ole32.CoInitialize(None)
        self.create()
        msg = MSG()
        while True:
            ret = user32.GetMessageW(ctypes.byref(msg), None, 0, 0)
            if ret <= 0:
                break
            user32.TranslateMessage(ctypes.byref(msg))
            user32.DispatchMessageW(ctypes.byref(msg))
        ole32.CoUninitialize()


def diagnostics():
    """--list-langs / --dump-lang：诊断输出，写入文件避免 GBK 控制台乱码。"""
    path = os.environ.get('FAT_DUMP_FILE') or os.path.join(
        os.environ.get('TEMP', '.'), 'fileattr_lang_dump.txt')
    if '--list-langs' in sys.argv:
        with open(path, 'w', encoding='utf-8') as f:
            for tag in TAGS:
                f.write('%s\t%s\n' % (tag, LOCALES[tag]['name']))
        print('LANG_LIST_WRITTEN:', path)
        return True
    if any(a.startswith('--dump-lang') for a in sys.argv):
        tag = 'zh-CN'
        for arg in sys.argv[1:]:
            if arg.startswith('--dump-lang='):
                tag = normalize_tag(arg[12:]) or 'zh-CN'
        with open(path, 'w', encoding='utf-8') as f:
            f.write('TAG=%s\nAUTHOR=%s\nREPO=%s\n' % (LANG.tag, AUTHOR, REPO_URL))
            for k, v in LOCALES.get(tag, LOCALES['zh-CN']).items():
                f.write('%s=%s\n' % (k, v))
        print('LANG_DUMP_WRITTEN:', path)
        return True
    return False


def main():
    if diagnostics():
        return
    init_lang()
    app = FileAttrApp()
    app.run()


if __name__ == '__main__':
    main()
