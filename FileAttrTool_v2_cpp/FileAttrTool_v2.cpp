#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

// FileAttrTool v2 - C++ native Win32 rewrite
// Equivalent to the original PyQt5 tool: view/edit file attributes, browse
// directories, toggle system-file display and open Folder Options.
// Build: g++ -std=c++17 -O2 -static -mwindows FileAttrTool_v2.cpp -o FileAttrTool_v2_cpp.exe -lcomctl32 -lshell32 -lshlwapi -lole32

#include <windows.h>
#include "appicon.h"
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <objbase.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <climits>

#ifndef LVS_EX_DOUBLEBUFFER
#define LVS_EX_DOUBLEBUFFER 0x00010000
#endif

#define ID_DIR_LABEL     1001
#define ID_DIR_EDIT      1002
#define ID_BTN_BROWSE    1003
#define ID_BTN_REFRESH   1004
#define ID_CHK_SHOWSYS   1005
#define ID_BTN_FOLDOPT   1006
#define ID_LIST_GROUP    1007
#define ID_LISTVIEW      1008
#define ID_ATTR_GROUP    1009
#define ID_CHK_RO        1010
#define ID_CHK_HIDDEN    1011
#define ID_CHK_SYSTEM    1012
#define ID_CHK_ARCHIVE   1013
#define ID_BTN_APPLY     1014
#define ID_BTN_CLEAR     1015
#define ID_LABEL_SHORTCUT 1016
#define ID_BTN_HIDE      1017
#define ID_BTN_UNHIDE    1018
#define ID_BTN_RO        1019
#define ID_BTN_UNRO      1020
#define ID_TIP1          1021
#define ID_TIP2          1022
#define ID_RELOAD_EDIT   (WM_APP + 1)

static const wchar_t* CLASS_NAME = L"FileAttrToolCppClass";

struct RowInfo {
    std::wstring name;
    bool isDir = false;
    bool isSystem = false;
    bool isParent = false;
};

static HINSTANCE g_hInst = nullptr;
static HWND g_hwnd = nullptr;
static HWND g_hDirEdit = nullptr;
static HWND g_hList = nullptr;
static HWND g_hStatus = nullptr;
static HWND g_chkRo = nullptr;
static HWND g_chkHidden = nullptr;
static HWND g_chkSystem = nullptr;
static HWND g_chkArchive = nullptr;
static HWND g_chkShowSys = nullptr;
static HFONT g_font = nullptr;
static int g_dpi = 96;
static std::wstring g_currentDir;
static std::wstring g_initialDir;
static std::vector<RowInfo> g_rows;
static WNDPROC g_oldEditProc = nullptr;

// ---------- helpers ----------

static std::wstring Utf8ToWide(const char* s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring r(static_cast<size_t>(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, &r[0], n);
    return r;
}

// Always create control text from UTF-8 source literals.
#define T(s) Utf8ToWide(s)

static std::wstring JoinPath(const std::wstring& base, const std::wstring& name)
{
    if (base.empty()) return name;
    if (base.back() == L'\\' || base.back() == L'/') return base + name;
    return base + L"\\" + name;
}

static std::wstring ParentDir(const std::wstring& path)
{
    size_t p = path.find_last_of(L"\\/");
    if (p == std::wstring::npos) return path;
    if (p == path.size() - 1) { // trailing separator
        size_t q = path.find_last_of(L"\\/", p - 1);
        if (q == std::wstring::npos) return path.substr(0, p + 1);
        return path.substr(0, q + 1);
    }
    if (p == 2 && path.size() >= 3 && path[1] == L':') // C:\foo
        return path.substr(0, 3);
    return path.substr(0, p);
}

static std::wstring FormatSize(LONGLONG bytes)
{
    static const wchar_t* units[] = { L"B", L"KB", L"MB", L"GB", L"TB" };
    double v = static_cast<double>(bytes);
    for (int i = 0; i < 5; ++i) {
        if (v < 1024.0) {
            wchar_t buf[64];
            swprintf(buf, 64, L"%.1f %s", v, units[i]);
            return buf;
        }
        v /= 1024.0;
    }
    wchar_t buf[64];
    swprintf(buf, 64, L"%.1f PB", v);
    return buf;
}

static std::wstring FormatTime(const FILETIME& ft)
{
    FILETIME local = {};
    SYSTEMTIME st = {};
    if (!FileTimeToLocalFileTime(&ft, &local) || !FileTimeToSystemTime(&local, &st))
        return L"-";
    wchar_t buf[64];
    swprintf(buf, 64, L"%04d-%02d-%02d %02d:%02d:%02d",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

static std::wstring AttrString(DWORD a)
{
    std::wstring s;
    if (a & FILE_ATTRIBUTE_READONLY) s += L"R";
    if (a & FILE_ATTRIBUTE_HIDDEN) s += L"H";
    if (a & FILE_ATTRIBUTE_SYSTEM) s += L"S";
    if (a & FILE_ATTRIBUTE_ARCHIVE) s += L"A";
    if (s.empty()) return L"-";
    std::wstring out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i) out += L", ";
        out += s[i];
    }
    return out;
}

static void SetStatus(const std::wstring& text)
{
    if (g_hStatus) SendMessageW(g_hStatus, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(text.c_str()));
}

static void SetButtonCheck(HWND h, bool checked)
{
    SendMessageW(h, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
}

static bool IsChecked(HWND h)
{
    return SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

// ---------- directory listing ----------

struct Entry {
    std::wstring name;
    bool isDir = false;
    bool isSystem = false;
    DWORD attrs = 0;
    LARGE_INTEGER size = {};
    FILETIME mtime = {};
};

static std::wstring FileTypeOf(const std::wstring& name, bool isDir)
{
    if (isDir) return T("文件夹");
    size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos || dot == 0) return T("文件");
    std::wstring ext = name.substr(dot);
    for (size_t i = 0; i < ext.size(); ++i) ext[i] = towupper(ext[i]);
    return ext;
}

static bool LoadDirectory(const std::wstring& dir)
{
    DWORD a = GetFileAttributesW(dir.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(g_hwnd, (T("目录不存在: ") + dir).c_str(), T("错误").c_str(), MB_OK | MB_ICONERROR);
        return false;
    }

    g_currentDir = dir;
    SetWindowTextW(g_hDirEdit, dir.c_str());

    ListView_DeleteAllItems(g_hList);
    g_rows.clear();

    std::wstring parent = ParentDir(dir);
    if (!parent.empty() && parent != dir) {
        RowInfo r;
        r.name = L"..";
        r.isParent = true;
        g_rows.push_back(r);

        LVITEMW item = {};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = 0;
        item.iSubItem = 0;
        item.pszText = const_cast<wchar_t*>(r.name.c_str());
        item.lParam = 0;
        ListView_InsertItem(g_hList, &item);
        ListView_SetItemText(g_hList, 0, 1, const_cast<wchar_t*>(L""));
        std::wstring folder = T("文件夹");
        ListView_SetItemText(g_hList, 0, 2, const_cast<wchar_t*>(folder.c_str()));
        ListView_SetItemText(g_hList, 0, 3, const_cast<wchar_t*>(L""));
        ListView_SetItemText(g_hList, 0, 4, const_cast<wchar_t*>(L""));
    }

    std::vector<Entry> entries;
    std::wstring pattern = JoinPath(dir, L"*");
    WIN32_FIND_DATAW fd = {};
    HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            bool isSystem = (fd.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM) != 0;
            if (!IsChecked(g_chkShowSys) && isSystem) continue;
            Entry e;
            e.name = fd.cFileName;
            e.isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            e.isSystem = isSystem;
            e.attrs = fd.dwFileAttributes;
            e.size.HighPart = fd.nFileSizeHigh;
            e.size.LowPart = fd.nFileSizeLow;
            e.mtime = fd.ftLastWriteTime;
            entries.push_back(e);
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }

    std::sort(entries.begin(), entries.end(), [](const Entry& x, const Entry& y) {
        if (x.isDir != y.isDir) return x.isDir;
        return _wcsicmp(x.name.c_str(), y.name.c_str()) < 0;
    });

    int folderCount = 0, fileCount = 0, sysCount = 0;
    for (const Entry& e : entries) {
        int idx = ListView_GetItemCount(g_hList);
        LVITEMW item = {};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = idx;
        item.iSubItem = 0;
        item.pszText = const_cast<wchar_t*>(e.name.c_str());
        item.lParam = static_cast<LPARAM>(g_rows.size());
        ListView_InsertItem(g_hList, &item);

        RowInfo row;
        row.name = e.name;
        row.isDir = e.isDir;
        row.isSystem = e.isSystem;
        g_rows.push_back(row);

        std::wstring sizeStr = e.isDir ? L"" : FormatSize(e.size.QuadPart);
        std::wstring typeStr = FileTypeOf(e.name, e.isDir);
        std::wstring attrStr = AttrString(e.attrs);
        std::wstring timeStr = FormatTime(e.mtime);
        ListView_SetItemText(g_hList, idx, 1, const_cast<wchar_t*>(sizeStr.c_str()));
        ListView_SetItemText(g_hList, idx, 2, const_cast<wchar_t*>(typeStr.c_str()));
        ListView_SetItemText(g_hList, idx, 3, const_cast<wchar_t*>(attrStr.c_str()));
        ListView_SetItemText(g_hList, idx, 4, const_cast<wchar_t*>(timeStr.c_str()));

        if (e.isDir) ++folderCount; else ++fileCount;
        if (e.isSystem) ++sysCount;
    }

    std::wstring status = std::to_wstring(folderCount) + T(" 个文件夹, ") +
                          std::to_wstring(fileCount) + T(" 个文件");
    if (IsChecked(g_chkShowSys) && sysCount > 0)
        status += L" | " + std::to_wstring(sysCount) + T(" 个系统文件");
    status += L" | " + T("当前: ") + dir;
    SetStatus(status);
    return true;
}

static void LoadDirectoryFromEdit()
{
    wchar_t buf[4096] = {};
    GetWindowTextW(g_hDirEdit, buf, 4096);
    std::wstring dir(buf);
    while (!dir.empty() && (dir.back() == L' ' || dir.back() == L'\t')) dir.pop_back();
    if (!dir.empty()) LoadDirectory(dir);
}

// ---------- selection / attributes ----------

static void UpdateSelectionChecks()
{
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    if (sel < 0 || sel >= static_cast<int>(g_rows.size())) return;
    if (g_rows[sel].isParent) return;
    std::wstring full = JoinPath(g_currentDir, g_rows[sel].name);
    DWORD a = GetFileAttributesW(full.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) return;
    SetButtonCheck(g_chkRo, (a & FILE_ATTRIBUTE_READONLY) != 0);
    SetButtonCheck(g_chkHidden, (a & FILE_ATTRIBUTE_HIDDEN) != 0);
    SetButtonCheck(g_chkSystem, (a & FILE_ATTRIBUTE_SYSTEM) != 0);
    SetButtonCheck(g_chkArchive, (a & FILE_ATTRIBUTE_ARCHIVE) != 0);
}

static void ClearSelection()
{
    int idx = -1;
    while ((idx = ListView_GetNextItem(g_hList, idx, LVNI_SELECTED)) >= 0)
        ListView_SetItemState(g_hList, idx, 0, LVIS_SELECTED);
    SetButtonCheck(g_chkRo, false);
    SetButtonCheck(g_chkHidden, false);
    SetButtonCheck(g_chkSystem, false);
    SetButtonCheck(g_chkArchive, false);
}

static void ApplyAllAttributes()
{
    int count = 0;
    int idx = -1;
    while ((idx = ListView_GetNextItem(g_hList, idx, LVNI_SELECTED)) >= 0) ++count;
    if (count == 0) {
        MessageBoxW(g_hwnd, T("请先选择文件").c_str(), T("提示").c_str(), MB_OK | MB_ICONWARNING);
        return;
    }
    if (MessageBoxW(g_hwnd, T("确定要修改所选文件的属性吗？").c_str(), T("确认").c_str(),
                    MB_YESNO | MB_ICONQUESTION) == IDNO) return;

    int ok = 0, failed = 0;
    idx = -1;
    while ((idx = ListView_GetNextItem(g_hList, idx, LVNI_SELECTED)) >= 0) {
        if (idx < 0 || idx >= static_cast<int>(g_rows.size()) || g_rows[idx].isParent) continue;
        std::wstring full = JoinPath(g_currentDir, g_rows[idx].name);
        DWORD cur = GetFileAttributesW(full.c_str());
        if (cur == INVALID_FILE_ATTRIBUTES) { ++failed; continue; }
        DWORD n = cur;
        if (IsChecked(g_chkRo)) n |= FILE_ATTRIBUTE_READONLY; else n &= ~FILE_ATTRIBUTE_READONLY;
        if (IsChecked(g_chkHidden)) n |= FILE_ATTRIBUTE_HIDDEN; else n &= ~FILE_ATTRIBUTE_HIDDEN;
        if (IsChecked(g_chkSystem)) n |= FILE_ATTRIBUTE_SYSTEM; else n &= ~FILE_ATTRIBUTE_SYSTEM;
        if (IsChecked(g_chkArchive)) n |= FILE_ATTRIBUTE_ARCHIVE; else n &= ~FILE_ATTRIBUTE_ARCHIVE;
        if (SetFileAttributesW(full.c_str(), n)) ++ok; else ++failed;
    }
    if (ok > 0) {
        LoadDirectoryFromEdit();
    }
    if (failed > 0) {
        MessageBoxW(g_hwnd, (T("成功修改 ") + std::to_wstring(ok) + T(" 个文件\n失败 ") +
                             std::to_wstring(failed) + T(" 个文件")).c_str(),
                    T("完成").c_str(), MB_OK | MB_ICONWARNING);
    } else {
        MessageBoxW(g_hwnd, (T("已成功修改 ") + std::to_wstring(ok) + T(" 个文件的属性")).c_str(),
                    T("成功").c_str(), MB_OK | MB_ICONINFORMATION);
    }
}

enum QuickAction { ACT_HIDDEN, ACT_UNHIDDEN, ACT_READONLY, ACT_UNREADONLY };

static void QuickApply(QuickAction action)
{
    std::wstring actionName;
    DWORD bit = 0;
    bool add = false;
    switch (action) {
        case ACT_HIDDEN:     actionName = T("隐藏"); bit = FILE_ATTRIBUTE_HIDDEN; add = true; break;
        case ACT_UNHIDDEN:   actionName = T("取消隐藏"); bit = FILE_ATTRIBUTE_HIDDEN; add = false; break;
        case ACT_READONLY:   actionName = T("设为只读"); bit = FILE_ATTRIBUTE_READONLY; add = true; break;
        case ACT_UNREADONLY: actionName = T("取消只读"); bit = FILE_ATTRIBUTE_READONLY; add = false; break;
    }

    int count = 0;
    int idx = -1;
    while ((idx = ListView_GetNextItem(g_hList, idx, LVNI_SELECTED)) >= 0) ++count;
    if (count == 0) {
        MessageBoxW(g_hwnd, T("请先选择文件").c_str(), T("提示").c_str(), MB_OK | MB_ICONWARNING);
        return;
    }
    if (MessageBoxW(g_hwnd, (T("确定要将所选文件") + actionName + T("吗？")).c_str(),
                    T("确认").c_str(), MB_YESNO | MB_ICONQUESTION) == IDNO) return;

    int ok = 0, failed = 0;
    idx = -1;
    while ((idx = ListView_GetNextItem(g_hList, idx, LVNI_SELECTED)) >= 0) {
        if (idx < 0 || idx >= static_cast<int>(g_rows.size()) || g_rows[idx].isParent) continue;
        std::wstring full = JoinPath(g_currentDir, g_rows[idx].name);
        DWORD cur = GetFileAttributesW(full.c_str());
        if (cur == INVALID_FILE_ATTRIBUTES) { ++failed; continue; }
        DWORD n = add ? (cur | bit) : (cur & ~bit);
        if (SetFileAttributesW(full.c_str(), n)) ++ok; else ++failed;
    }
    if (ok > 0) LoadDirectoryFromEdit();
    if (failed > 0) {
        MessageBoxW(g_hwnd, (T("成功") + actionName + L" " + std::to_wstring(ok) +
                             T(" 个文件\n失败 ") + std::to_wstring(failed) + T(" 个文件")).c_str(),
                    T("完成").c_str(), MB_OK | MB_ICONWARNING);
    } else {
        MessageBoxW(g_hwnd, (T("已成功") + actionName + L" " + std::to_wstring(ok) + T(" 个文件")).c_str(),
                    T("成功").c_str(), MB_OK | MB_ICONINFORMATION);
    }
}

static void BrowseDirectory()
{
    wchar_t display[MAX_PATH] = {};
    BROWSEINFOW bi = {};
    bi.hwndOwner = g_hwnd;
    bi.lpszTitle = T("选择目录").c_str();
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    bi.pszDisplayName = display;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;
    wchar_t path[MAX_PATH] = {};
    if (SHGetPathFromIDListW(pidl, path)) {
        SetWindowTextW(g_hDirEdit, path);
        LoadDirectory(path);
    }
    CoTaskMemFree(pidl);
}

static void OpenFolderOptions()
{
    HINSTANCE r = ShellExecuteW(g_hwnd, L"open", L"explorer",
        L"shell:::{6DFD7C5C-2451-11d3-A299-00C04F8EF1AF}", nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(r) <= 32) {
        MessageBoxW(g_hwnd, T("无法打开文件夹选项").c_str(), T("错误").c_str(), MB_OK | MB_ICONERROR);
    }
}

static void OnDoubleClick(int item)
{
    if (item < 0 || item >= static_cast<int>(g_rows.size())) return;
    const RowInfo& row = g_rows[item];
    if (row.isParent) {
        std::wstring parent = ParentDir(g_currentDir);
        SetWindowTextW(g_hDirEdit, parent.c_str());
        LoadDirectory(parent);
        return;
    }
    std::wstring full = JoinPath(g_currentDir, row.name);
    if (row.isDir) {
        SetWindowTextW(g_hDirEdit, full.c_str());
        LoadDirectory(full);
    }
}

// ---------- layout ----------

static void MoveRaw(HWND h, int x, int y, int w, int ht)
{
    if (h) SetWindowPos(h, nullptr, x, y, w, ht, SWP_NOZORDER | SWP_NOACTIVATE);
}

// Layout coordinates are authored at 96 DPI and scaled for Win10/Win11 high-DPI screens.
static void Move(HWND h, int x, int y, int w, int ht)
{
    MoveRaw(h, MulDiv(x, g_dpi, 96), MulDiv(y, g_dpi, 96),
            MulDiv(w, g_dpi, 96), MulDiv(ht, g_dpi, 96));
}

static void DoLayout()
{
    RECT rc = {};
    GetClientRect(g_hwnd, &rc);
    int cw = rc.right, ch = rc.bottom;
    int sh = 24;
    if (g_hStatus) {
        RECT sr = {};
        GetWindowRect(g_hStatus, &sr);
        sh = sr.bottom - sr.top;
        MoveRaw(g_hStatus, 0, ch - sh, cw, sh);
    }

    const int topY = 10, ctlH = 24, x0 = 12;
    Move(GetDlgItem(g_hwnd, ID_DIR_LABEL), x0, topY + 3, 44, ctlH);
    int x = x0 + 50;
    int rightBlock = 70 + 8 + 70 + 20 + 140 + 20 + 150 + 12;
    int editW = cw - x - rightBlock;
    if (editW < 100) editW = 100;
    Move(g_hDirEdit, x, topY, editW, ctlH);
    x += editW + 8;
    Move(GetDlgItem(g_hwnd, ID_BTN_BROWSE), x, topY, 70, ctlH); x += 78;
    Move(GetDlgItem(g_hwnd, ID_BTN_REFRESH), x, topY, 70, ctlH); x += 90;
    Move(g_chkShowSys, x, topY + 2, 140, ctlH); x += 160;
    Move(GetDlgItem(g_hwnd, ID_BTN_FOLDOPT), x, topY, 150, ctlH);

    int midY = topY + ctlH + 12;
    int midH = ch - midY - sh - 12;
    if (midH < 200) midH = 200;
    int attrW = 260;
    int listW = cw - x0 - attrW - 12 - x0;
    if (listW < 300) listW = 300;
    int ax = x0 + listW + 12;

    Move(GetDlgItem(g_hwnd, ID_LIST_GROUP), x0, midY, listW, midH);
    Move(g_hList, x0 + 10, midY + 24, listW - 20, midH - 34);
    Move(GetDlgItem(g_hwnd, ID_ATTR_GROUP), ax, midY, attrW, midH);

    Move(g_chkRo, ax + 14, midY + 30, attrW - 28, 22);
    Move(g_chkHidden, ax + 14, midY + 58, attrW - 28, 22);
    Move(g_chkSystem, ax + 14, midY + 86, attrW - 28, 22);
    Move(g_chkArchive, ax + 14, midY + 114, attrW - 28, 22);
    Move(GetDlgItem(g_hwnd, ID_BTN_APPLY), ax + 14, midY + 158, attrW - 28, ctlH);
    Move(GetDlgItem(g_hwnd, ID_BTN_CLEAR), ax + 14, midY + 190, attrW - 28, ctlH);
    Move(GetDlgItem(g_hwnd, ID_LABEL_SHORTCUT), ax + 14, midY + 232, attrW - 28, 20);
    Move(GetDlgItem(g_hwnd, ID_BTN_HIDE), ax + 14, midY + 258, attrW - 28, ctlH);
    Move(GetDlgItem(g_hwnd, ID_BTN_UNHIDE), ax + 14, midY + 290, attrW - 28, ctlH);
    Move(GetDlgItem(g_hwnd, ID_BTN_RO), ax + 14, midY + 322, attrW - 28, ctlH);
    Move(GetDlgItem(g_hwnd, ID_BTN_UNRO), ax + 14, midY + 354, attrW - 28, ctlH);
    Move(GetDlgItem(g_hwnd, ID_TIP1), ax + 14, midY + 400, attrW - 28, 20);
    Move(GetDlgItem(g_hwnd, ID_TIP2), ax + 14, midY + 424, attrW - 28, 20);
}

static HWND MakeControl(HWND parent, const wchar_t* cls, const std::wstring& text,
                        DWORD style, int id, DWORD exStyle = 0)
{
    HWND h = CreateWindowExW(exStyle, cls, text.c_str(), style, 0, 0, 10, 10, parent,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_hInst, nullptr);
    if (h && g_font) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
    return h;
}

static LRESULT CALLBACK EditProc(HWND h, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
        SendMessageW(GetParent(h), ID_RELOAD_EDIT, 0, 0);
        return 0;
    }
    return CallWindowProcW(g_oldEditProc, h, msg, wParam, lParam);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE: {
        g_hwnd = hwnd;
        HDC screenDc = GetDC(nullptr);
        g_dpi = GetDeviceCaps(screenDc, LOGPIXELSY);
        if (g_dpi < 96) g_dpi = 96;
        ReleaseDC(nullptr, screenDc);
        g_font = CreateFontW(-MulDiv(10, g_dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");

        MakeControl(hwnd, WC_STATICW, T("目录:"), WS_CHILD | WS_VISIBLE | SS_LEFT, ID_DIR_LABEL);
        g_hDirEdit = MakeControl(hwnd, WC_EDITW, L"", WS_CHILD | WS_VISIBLE | WS_BORDER |
                                 WS_TABSTOP | ES_AUTOHSCROLL, ID_DIR_EDIT, WS_EX_CLIENTEDGE);
        g_oldEditProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g_hDirEdit, GWLP_WNDPROC,
                                                   reinterpret_cast<LONG_PTR>(EditProc)));
        MakeControl(hwnd, WC_BUTTONW, T("浏览"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_BROWSE);
        MakeControl(hwnd, WC_BUTTONW, T("刷新"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_REFRESH);
        g_chkShowSys = MakeControl(hwnd, WC_BUTTONW, T("显示系统文件"),
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_CHK_SHOWSYS);
        MakeControl(hwnd, WC_BUTTONW, T("打开文件夹选项"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_FOLDOPT);

        MakeControl(hwnd, WC_BUTTONW, T("文件列表"), WS_CHILD | WS_VISIBLE | BS_GROUPBOX, ID_LIST_GROUP);
        g_hList = MakeControl(hwnd, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER |
                              LVS_REPORT | LVS_SHOWSELALWAYS, ID_LISTVIEW);
        ListView_SetExtendedListViewStyleEx(g_hList, 0,
            LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        const wchar_t* headers[] = { L"文件名", L"大小", L"类型", L"属性", L"修改时间" };
        int widths[] = { 280, 100, 80, 120, 160 };
        for (int i = 0; i < 5; ++i) {
            LVCOLUMNW col = {};
            col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            col.pszText = const_cast<wchar_t*>(headers[i]);
            col.cx = MulDiv(widths[i], g_dpi, 96);
            col.iSubItem = i;
            ListView_InsertColumn(g_hList, i, &col);
        }

        MakeControl(hwnd, WC_BUTTONW, T("文件属性"), WS_CHILD | WS_VISIBLE | BS_GROUPBOX, ID_ATTR_GROUP);
        g_chkRo = MakeControl(hwnd, WC_BUTTONW, T("只读 (R)"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_CHK_RO);
        g_chkHidden = MakeControl(hwnd, WC_BUTTONW, T("隐藏 (H)"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_CHK_HIDDEN);
        g_chkSystem = MakeControl(hwnd, WC_BUTTONW, T("系统 (S)"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_CHK_SYSTEM);
        g_chkArchive = MakeControl(hwnd, WC_BUTTONW, T("存档 (A)"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_CHK_ARCHIVE);
        MakeControl(hwnd, WC_BUTTONW, T("应用属性"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_APPLY);
        MakeControl(hwnd, WC_BUTTONW, T("取消选择"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_CLEAR);
        MakeControl(hwnd, WC_STATICW, T("快捷操作:"), WS_CHILD | WS_VISIBLE | SS_LEFT, ID_LABEL_SHORTCUT);
        MakeControl(hwnd, WC_BUTTONW, T("设为隐藏"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_HIDE);
        MakeControl(hwnd, WC_BUTTONW, T("取消隐藏"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_UNHIDE);
        MakeControl(hwnd, WC_BUTTONW, T("设为只读"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_RO);
        MakeControl(hwnd, WC_BUTTONW, T("取消只读"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_UNRO);
        HWND tip1 = MakeControl(hwnd, WC_STATICW, T("提示：双击文件夹进入"), WS_CHILD | WS_VISIBLE | SS_LEFT, ID_TIP1);
        HWND tip2 = MakeControl(hwnd, WC_STATICW, T("系统文件以红色显示"), WS_CHILD | WS_VISIBLE | SS_LEFT, ID_TIP2);
        // Gray / red labels
        SendMessageW(tip1, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(T("提示：双击文件夹进入").c_str()));
        (void)tip2;

        g_hStatus = CreateWindowExW(0, STATUSCLASSNAMEW, T("就绪").c_str(),
                                    WS_CHILD | WS_VISIBLE | SB_SIMPLE, 0, 0, 100, 24,
                                    hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(3001)), g_hInst, nullptr);

        if (g_initialDir.empty()) {
            wchar_t cwd[MAX_PATH] = {};
            GetCurrentDirectoryW(MAX_PATH, cwd);
            g_initialDir = cwd;
        }
        SetWindowTextW(g_hDirEdit, g_initialDir.c_str());
        DoLayout();
        LoadDirectory(g_initialDir);
        return 0;
    }
    case ID_RELOAD_EDIT:
        LoadDirectoryFromEdit();
        return 0;
    case WM_SIZE:
        DoLayout();
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        switch (id) {
        case ID_BTN_BROWSE: BrowseDirectory(); break;
        case ID_BTN_REFRESH: LoadDirectoryFromEdit(); break;
        case ID_CHK_SHOWSYS: LoadDirectoryFromEdit(); break;
        case ID_BTN_FOLDOPT: OpenFolderOptions(); break;
        case ID_BTN_APPLY: ApplyAllAttributes(); break;
        case ID_BTN_CLEAR: ClearSelection(); break;
        case ID_BTN_HIDE: QuickApply(ACT_HIDDEN); break;
        case ID_BTN_UNHIDE: QuickApply(ACT_UNHIDDEN); break;
        case ID_BTN_RO: QuickApply(ACT_READONLY); break;
        case ID_BTN_UNRO: QuickApply(ACT_UNREADONLY); break;
        }
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR* h = reinterpret_cast<NMHDR*>(lParam);
        if (h->hwndFrom == g_hList) {
            if (h->code == LVN_ITEMCHANGED) {
                NMLISTVIEW* lv = reinterpret_cast<NMLISTVIEW*>(lParam);
                if (lv->uChanged & LVIF_STATE) UpdateSelectionChecks();
            } else if (h->code == NM_DBLCLK) {
                NMITEMACTIVATE* na = reinterpret_cast<NMITEMACTIVATE*>(lParam);
                OnDoubleClick(na->iItem);
            } else if (h->code == NM_CUSTOMDRAW) {
                NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(lParam);
                if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    int i = static_cast<int>(cd->nmcd.dwItemSpec);
                    if (i >= 0 && i < static_cast<int>(g_rows.size())) {
                        if (g_rows[i].isSystem) cd->clrText = RGB(220, 0, 0);
                        else if (g_rows[i].isDir || g_rows[i].isParent) cd->clrText = RGB(0, 0, 220);
                        else cd->clrText = GetSysColor(COLOR_WINDOWTEXT);
                        return CDRF_NEWFONT;
                    }
                }
            }
        }
        return 0;
    }
    case WM_DESTROY:
        if (g_font) DeleteObject(g_font);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int)
{
    g_hInst = hInst;
    INITCOMMONCONTROLSEX icc = {};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadAppIcon(hInst);
    wc.hIconSm = LoadAppIcon(hInst);
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = CLASS_NAME;
    RegisterClassExW(&wc);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc > 1) {
        if (GetFileAttributesW(argv[1]) != INVALID_FILE_ATTRIBUTES) g_initialDir = argv[1];
        LocalFree(argv);
    }

    HDC startupDc = GetDC(nullptr);
    int startupDpi = GetDeviceCaps(startupDc, LOGPIXELSY);
    ReleaseDC(nullptr, startupDc);

    HWND hwnd = CreateWindowExW(WS_EX_WINDOWEDGE, CLASS_NAME, T("文件属性工具 v2.0").c_str(),
                                WS_OVERLAPPEDWINDOW,
                                MulDiv(100, startupDpi, 96), MulDiv(100, startupDpi, 96),
                                MulDiv(1100, startupDpi, 96), MulDiv(700, startupDpi, 96),
                                nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;
    // 设置标题栏大图标与小图标
    ApplyAppIcon(hwnd, hInst);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
