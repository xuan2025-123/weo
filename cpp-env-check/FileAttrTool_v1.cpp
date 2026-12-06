#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include "appicon.h"
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <commdlg.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cwctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>

/*
 * FileAttrTool (初版) - 原生 C++ Win32 重写
 * 复刻自 FileAttrTool.exe (PyInstaller + ctypes 原版)
 * 纯 Win32 API，无 Qt / Python / 运行库依赖，静态链接。
 */

#define IDC_BTN_ADD_FILE    2001
#define IDC_BTN_ADD_FOLDER  2002
#define IDC_BTN_REMOVE      2003
#define IDC_BTN_CLEAR       2004
#define IDC_FILE_LIST       2005
#define IDC_CHK_RECURSIVE   2006
#define IDC_BTN_HIDDEN      2007
#define IDC_BTN_HIDDEN_SYS  2008
#define IDC_BTN_NORMAL      2009
#define IDC_BTN_REFRESH     2010
#define IDC_LOG             2011
#define IDC_STATUS          2012

#define WINDOW_TITLE        L"文件属性设置工具"
#define WINDOW_CLASS        L"FileAttrToolClass"

static const int WINDOW_W = 720;
static const int WINDOW_H = 580;
static const int MARGIN = 10;
static const int BTN_H = 30;
static const int SPACING = 6;
static const int STATUS_H = 24;

struct Entry { std::wstring path; std::wstring display; };

static HINSTANCE g_hInst = nullptr;
static HWND g_hwnd = nullptr;
static HWND g_hAddFile, g_hAddFolder, g_hRemove, g_hClear;
static HWND g_hList, g_hChk;
static HWND g_hHidden, g_hHiddenSys, g_hNormal, g_hRefresh;
static HWND g_hLog, g_hStatus;
static HFONT g_hFont = nullptr;
static std::vector<Entry> g_files;
static bool g_processing = false;

/* ---------- helpers ---------- */

static std::wstring NormPath(std::wstring p)
{
    for (auto &c : p) if (c == L'/') c = L'\\';
    while (p.size() > 3 && p.back() == L'\\') p.pop_back();
    return p;
}

static std::wstring LowerStr(std::wstring s)
{
    for (auto &c : s) c = (wchar_t)towlower(c);
    return s;
}

static std::wstring ErrorMsg(DWORD err)
{
    if (!err) return L"未知错误";
    LPWSTR buf = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                   FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, err,
                   MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&buf, 0, nullptr);
    std::wstring s = buf ? buf : L"未知错误";
    if (buf) LocalFree(buf);
    while (!s.empty() && (s.back() == L'\r' || s.back() == L'\n' || s.back() == L'.')) s.pop_back();
    return s;
}

static void Log(const std::wstring &message)
{
    if (!g_hLog) return;
    time_t t = time(nullptr);
    struct tm tm;
    localtime_s(&tm, &t);
    wchar_t ts[16];
    swprintf(ts, 16, L"%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
    std::wstring line = std::wstring(L"[") + ts + L"] " + message + L"\r\n";
    LRESULT len = SendMessageW(g_hLog, WM_GETTEXTLENGTH, 0, 0);
    SendMessageW(g_hLog, EM_SETSEL, len, len);
    SendMessageW(g_hLog, EM_REPLACESEL, 0, (LPARAM)line.c_str());
    SendMessageW(g_hLog, EM_SCROLLCARET, 0, 0);
}

static void UpdateStatus(const std::wstring &s)
{
    if (g_hStatus) SetWindowTextW(g_hStatus, s.c_str());
}

static void RefreshListBox()
{
    SendMessageW(g_hList, LB_RESETCONTENT, 0, 0);
    for (const auto &e : g_files)
        SendMessageW(g_hList, LB_ADDSTRING, 0, (LPARAM)e.display.c_str());
}

static bool AddPath(const std::wstring &raw)
{
    std::wstring path = NormPath(raw);
    std::wstring low = LowerStr(path);
    for (const auto &e : g_files)
        if (LowerStr(e.path) == low) return false;

    std::wstring display = path;
    if (path.size() > 80)
        display = L"..." + path.substr(path.size() - 77);
    g_files.push_back({path, display});
    return true;
}

/* ---------- attribute core ---------- */

static bool SetOneAttr(const std::wstring &path, DWORD attrs)
{
    if (SetFileAttributesW(path.c_str(), attrs)) return true;
    // Python 原版：NORMAL 失败时，读取当前属性并清除 HIDDEN|SYSTEM 后重试
    if (attrs == FILE_ATTRIBUTE_NORMAL) {
        DWORD cur = GetFileAttributesW(path.c_str());
        if (cur != INVALID_FILE_ATTRIBUTES) {
            DWORD na = cur & ~(FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
            return SetFileAttributesW(path.c_str(), na) != 0;
        }
    }
    return false;
}

static int ProcessFolderRecursive(const std::wstring &folder, DWORD attrs, int depth)
{
    if (depth > 20) return 0;
    int count = 0;
    std::wstring pattern = folder + L"\\*";
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE || !h) return 0;
    do {
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        std::wstring full = folder + L"\\" + name;
        SetOneAttr(full, attrs);
        ++count;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            count += ProcessFolderRecursive(full, attrs, depth + 1);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return count;
}

static std::pair<bool, int> SetAttrRecursive(const std::wstring &path, DWORD attrs,
                                             bool recursive, bool is_top)
{
    if (!SetOneAttr(path, attrs)) return {false, 0};
    if (is_top) Log(L"正在处理: " + path);
    int sub = 0;
    if (recursive) {
        DWORD a = GetFileAttributesW(path.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY))
            sub = ProcessFolderRecursive(path, attrs, 1);
    }
    return {true, sub};
}

static void SetControlsEnabled(bool enabled)
{
    HWND all[] = {g_hAddFile, g_hAddFolder, g_hRemove, g_hClear, g_hList,
                  g_hChk, g_hHidden, g_hHiddenSys, g_hNormal, g_hRefresh};
    for (HWND h : all) if (h) EnableWindow(h, enabled ? TRUE : FALSE);
}

static void SetAttributes(DWORD attrs, const std::wstring &label)
{
    if (g_files.empty()) {
        MessageBoxW(g_hwnd, L"列表为空，请先添加文件或文件夹。", WINDOW_TITLE, MB_ICONINFORMATION);
        return;
    }
    bool recursive = (IsDlgButtonChecked(g_hwnd, IDC_CHK_RECURSIVE) == BST_CHECKED);
    g_processing = true;
    SetControlsEnabled(false);

    int success = 0, fail = 0, total_recursive = 0;
    for (const auto &e : g_files) {
        auto r = SetAttrRecursive(e.path, attrs, recursive, true);
        bool ok = r.first;
        int sub = r.second;
        if (ok) {
            ++success;
            if (sub > 0) {
                total_recursive += sub;
                Log(L"  [OK] [" + label + L"] " + e.path + L" (含 " +
                    std::to_wstring(sub) + L" 个子项目)");
            } else {
                Log(L"  [OK] [" + label + L"] " + e.path);
            }
        } else {
            ++fail;
            Log(L"  [FAIL] [" + label + L"] " + e.path + L" - " + ErrorMsg(GetLastError()));
        }
    }
    Log(L"");
    if (recursive && total_recursive > 0)
        Log(L"完成: " + std::to_wstring(success) + L" 成功, " + std::to_wstring(fail) +
            L" 失败 (递归处理了 " + std::to_wstring(total_recursive) + L" 个子项目)");
    else
        Log(L"完成: " + std::to_wstring(success) + L" 成功, " + std::to_wstring(fail) + L" 失败");
    Log(L"");

    if (fail > 0)
        UpdateStatus(L"完成: " + std::to_wstring(success) + L" 成功, " + std::to_wstring(fail) + L" 失败");
    else
        UpdateStatus(L"完成: " + std::to_wstring(success) + L" 个项目已设置为[" + label + L"]");

    g_processing = false;
    SetControlsEnabled(true);
}

static void RefreshStatus()
{
    if (g_files.empty()) { Log(L"列表为空。"); return; }
    Log(L"=== 当前属性状态 ===");
    for (const auto &e : g_files) {
        DWORD a = GetFileAttributesW(e.path.c_str());
        if (a == INVALID_FILE_ATTRIBUTES) {
            Log(L"  " + e.display + L" -> [无法读取]");
            continue;
        }
        std::vector<std::wstring> flags;
        if (a & FILE_ATTRIBUTE_HIDDEN) flags.push_back(L"隐藏");
        if (a & FILE_ATTRIBUTE_SYSTEM) flags.push_back(L"系统");
        if (a & FILE_ATTRIBUTE_DIRECTORY) flags.push_back(L"目录");
        std::wstring fs;
        if (flags.empty()) fs = L"正常";
        else {
            for (size_t i = 0; i < flags.size(); ++i) {
                if (i) fs += L" + ";
                fs += flags[i];
            }
        }
        Log(L"  " + e.display);
        Log(L"    -> " + fs);
    }
    Log(L"====================");
    Log(L"");
    UpdateStatus(L"已刷新 " + std::to_wstring(g_files.size()) + L" 个项目的属性状态");
}

/* ---------- dialogs ---------- */

static void BrowseFiles()
{
    std::vector<wchar_t> buf(65536, 0);
    wchar_t filter[] = L"所有文件\0*.*\0\0";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = (DWORD)buf.size();
    ofn.lpstrTitle = L"选择文件（可多选）";
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;

    int added = 0;
    wchar_t *p = buf.data();
    std::wstring dir = p;
    p += wcslen(p) + 1;
    if (*p == 0) {
        if (AddPath(dir)) ++added;
    } else {
        while (*p) {
            std::wstring full = dir + L"\\" + p;
            if (AddPath(full)) ++added;
            p += wcslen(p) + 1;
        }
    }
    RefreshListBox();
    if (added > 0) {
        Log(L"通过浏览添加了 " + std::to_wstring(added) + L" 个文件。");
        UpdateStatus(L"已添加 " + std::to_wstring(g_files.size()) + L" 个项目");
    } else {
        Log(L"所选文件已在列表中（已去重）。");
    }
}

static void BrowseFolder()
{
    BROWSEINFOW bi = {};
    bi.hwndOwner = g_hwnd;
    wchar_t disp[MAX_PATH] = {0};
    bi.pszDisplayName = disp;
    bi.lpszTitle = L"选择文件夹";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;
    wchar_t path[MAX_PATH] = {0};
    if (SHGetPathFromIDListW(pidl, path)) {
        Log(L"添加文件夹: " + std::wstring(path));
        AddPath(path);
        RefreshListBox();
        UpdateStatus(L"已添加 " + std::to_wstring(g_files.size()) + L" 个项目");
    }
    CoTaskMemFree(pidl);
}

static void RemoveSelected()
{
    int cnt = (int)SendMessageW(g_hList, LB_GETSELCOUNT, 0, 0);
    if (cnt <= 0) { Log(L"请先在列表中选中要移除的项目。"); return; }
    std::vector<int> idx(cnt);
    SendMessageW(g_hList, LB_GETSELITEMS, cnt, (LPARAM)idx.data());
    std::sort(idx.begin(), idx.end(), std::greater<int>());
    for (int i : idx) {
        if (i >= 0 && i < (int)g_files.size()) {
            Log(L"移除: " + g_files[i].display);
            g_files.erase(g_files.begin() + i);
            SendMessageW(g_hList, LB_DELETESTRING, i, 0);
        }
    }
    UpdateStatus(L"当前列表有 " + std::to_wstring(g_files.size()) + L" 个项目");
}

static void ClearList()
{
    if (g_files.empty()) { UpdateStatus(L"列表已清空"); return; }
    if (MessageBoxW(g_hwnd, L"确定要清空整个列表吗？", WINDOW_TITLE,
                    MB_YESNO | MB_ICONQUESTION) == IDYES) {
        int n = (int)g_files.size();
        g_files.clear();
        SendMessageW(g_hList, LB_RESETCONTENT, 0, 0);
        Log(L"已清空列表（移除了 " + std::to_wstring(n) + L" 个项目）。");
        UpdateStatus(L"列表已清空");
    }
}

/* ---------- window ---------- */

static HWND MakeCtl(const wchar_t *cls, const wchar_t *text, DWORD style, int id, HWND parent)
{
    return CreateWindowExW(0, cls, text, style, 0, 0, 0, 0, parent,
                           (HMENU)(INT_PTR)id, g_hInst, nullptr);
}

static void Layout(int width, int height)
{
    int w = width - 2 * MARGIN;
    int btn_w = (w - 3 * SPACING) / 4;
    int y = MARGIN;
    HWND row1[] = {g_hAddFile, g_hAddFolder, g_hRemove, g_hClear};
    for (int i = 0; i < 4; ++i)
        MoveWindow(row1[i], MARGIN + i * (btn_w + SPACING), y, btn_w, BTN_H, TRUE);

    int y2 = y + BTN_H + SPACING;
    int remaining = height - y2 - BTN_H - STATUS_H - 3 * SPACING - BTN_H - SPACING;
    int list_h = std::max(80, (int)(remaining * 0.45));
    MoveWindow(g_hList, MARGIN, y2, w, list_h, TRUE);

    int y3 = y2 + list_h + SPACING;
    MoveWindow(g_hChk, MARGIN, y3, w, BTN_H, TRUE);

    int y4 = y3 + BTN_H + SPACING;
    int attr_btn_w = (w - 3 * SPACING) / 4;
    HWND row2[] = {g_hHidden, g_hHiddenSys, g_hNormal, g_hRefresh};
    for (int i = 0; i < 4; ++i)
        MoveWindow(row2[i], MARGIN + i * (attr_btn_w + SPACING), y4, attr_btn_w, BTN_H, TRUE);

    int y5 = y4 + BTN_H + SPACING;
    int log_h = height - y5 - STATUS_H - SPACING;
    if (log_h < 50) log_h = 50;
    MoveWindow(g_hLog, MARGIN, y5, w, log_h, TRUE);

    MoveWindow(g_hStatus, MARGIN, height - STATUS_H, w, STATUS_H, TRUE);
}

static void OnCreate(HWND hwnd)
{
    g_hwnd = hwnd;
    HDC dc = GetDC(nullptr);
    int dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(nullptr, dc);
    int fontH = -MulDiv(9, dpi, 72);
    g_hFont = CreateFontW(fontH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    DWORD bs = WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON;
    g_hAddFile   = MakeCtl(L"BUTTON", L"+ 添加文件",        bs, IDC_BTN_ADD_FILE, hwnd);
    g_hAddFolder = MakeCtl(L"BUTTON", L"+ 添加文件夹",      bs, IDC_BTN_ADD_FOLDER, hwnd);
    g_hRemove    = MakeCtl(L"BUTTON", L"- 移除选中",        bs, IDC_BTN_REMOVE, hwnd);
    g_hClear     = MakeCtl(L"BUTTON", L"x 清空列表",        bs, IDC_BTN_CLEAR, hwnd);

    g_hList = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | WS_HSCROLL |
        LBS_NOTIFY | LBS_MULTIPLESEL | LBS_EXTENDEDSEL | LBS_HASSTRINGS |
        LBS_NOINTEGRALHEIGHT | LBS_DISABLENOSCROLL,
        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_FILE_LIST, g_hInst, nullptr);

    g_hChk = CreateWindowExW(0, L"BUTTON", L"递归处理子文件夹中的内容",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX | BS_LEFT,
        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_CHK_RECURSIVE, g_hInst, nullptr);

    g_hHidden    = MakeCtl(L"BUTTON", L"设为隐藏",          bs, IDC_BTN_HIDDEN, hwnd);
    g_hHiddenSys = MakeCtl(L"BUTTON", L"设为隐藏+系统文件", bs, IDC_BTN_HIDDEN_SYS, hwnd);
    g_hNormal    = MakeCtl(L"BUTTON", L"恢复正常属性",      bs, IDC_BTN_NORMAL, hwnd);
    g_hRefresh   = MakeCtl(L"BUTTON", L"刷新状态",          bs, IDC_BTN_REFRESH, hwnd);

    g_hLog = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | WS_HSCROLL |
        ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | ES_WANTRETURN,
        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_LOG, g_hInst, nullptr);

    g_hStatus = CreateWindowExW(0, L"STATIC", L"就绪 - 请添加文件或文件夹",
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)IDC_STATUS, g_hInst, nullptr);

    HWND ctrls[] = {g_hAddFile, g_hAddFolder, g_hRemove, g_hClear, g_hList,
                    g_hChk, g_hHidden, g_hHiddenSys, g_hNormal, g_hRefresh,
                    g_hLog, g_hStatus};
    for (HWND c : ctrls) if (c && g_hFont) SendMessageW(c, WM_SETFONT, (WPARAM)g_hFont, TRUE);

    DragAcceptFiles(hwnd, TRUE);

    RECT rc;
    GetClientRect(hwnd, &rc);
    Layout(rc.right, rc.bottom);

    Log(L"文件属性设置工具已启动。");
    Log(L"提示: 可以拖拽文件/文件夹到窗口，或点击「添加文件/文件夹」按钮。");
    Log(L"");
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        OnCreate(hwnd);
        return 0;
    case WM_SIZE:
        if (g_hList) Layout(LOWORD(lp), HIWORD(lp));
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        if (code != BN_CLICKED) break;
        switch (id) {
        case IDC_BTN_ADD_FILE:   BrowseFiles(); break;
        case IDC_BTN_ADD_FOLDER: BrowseFolder(); break;
        case IDC_BTN_REMOVE:     RemoveSelected(); break;
        case IDC_BTN_CLEAR:      ClearList(); break;
        case IDC_BTN_HIDDEN:     SetAttributes(FILE_ATTRIBUTE_HIDDEN, L"隐藏"); break;
        case IDC_BTN_HIDDEN_SYS: SetAttributes(FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM, L"隐藏+系统"); break;
        case IDC_BTN_NORMAL:     SetAttributes(FILE_ATTRIBUTE_NORMAL, L"正常"); break;
        case IDC_BTN_REFRESH:    RefreshStatus(); break;
        }
        return 0;
    }
    case WM_DROPFILES: {
        HDROP hd = (HDROP)wp;
        UINT n = DragQueryFileW(hd, 0xFFFFFFFF, nullptr, 0);
        int added = 0;
        for (UINT i = 0; i < n; ++i) {
            wchar_t p[MAX_PATH] = {0};
            DragQueryFileW(hd, i, p, MAX_PATH);
            if (AddPath(p)) ++added;
        }
        DragFinish(hd);
        RefreshListBox();
        if (added > 0) {
            Log(L"拖拽添加了 " + std::to_wstring(added) + L" 个项目。");
            UpdateStatus(L"已添加 " + std::to_wstring(g_files.size()) + L" 个项目");
        }
        return 0;
    }
    case WM_CLOSE:
        if (g_processing) {
            MessageBoxW(hwnd, L"正在处理中，请稍候...", WINDOW_TITLE, MB_ICONINFORMATION);
            return 0;
        }
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (g_hFont) DeleteObject(g_hFont);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow)
{
    g_hInst = hInst;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadAppIcon(hInst);
    wc.hIconSm = LoadAppIcon(hInst);
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = WINDOW_CLASS;
    if (!RegisterClassExW(&wc)) return 1;

    HWND hwnd = CreateWindowExW(0, WINDOW_CLASS, WINDOW_TITLE, WS_OVERLAPPEDWINDOW,
                                100, 50, WINDOW_W, WINDOW_H,
                                nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;
    // 设置标题栏大图标与小图标
    ApplyAppIcon(hwnd, hInst);

    // 可选：命令行参数作为初始路径加入列表（便于自动化；原版无此行为但不影响功能）
    // 必须在 ShowWindow 之前完成，避免窗口已可见但列表尚未填充。
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        for (int i = 1; i < argc; ++i) {
            if (argv[i][0] == L'-') continue;
            AddPath(argv[i]);
        }
        LocalFree(argv);
        if (!g_files.empty()) {
            RefreshListBox();
            UpdateStatus(L"已添加 " + std::to_wstring(g_files.size()) + L" 个项目");
        }
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
