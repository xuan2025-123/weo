#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

// FileAttrTool v2 - C++ native Win32 rewrite (多语言增强版)
// 基于 FileAttrTool_v2.cpp 的目录浏览逻辑，移植 v1 的 23 语言 i18n 框架：
//   - 23 种 BCP 47 语言/地区变体，ar-SA 从右向左镜像
//   - 菜单栏「语言 / 关于」，关于对话框显示作者 Xuanhhx 与仓库链接
//   - --lang= / 配置文件 / 注册表 / 系统语言 四级回退
// 构建见 build.sh；翻译数据由 gen_sources.py 生成（Locales.h）。

#include <windows.h>
#include "appicon.h"
#include "Locales.h"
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
#include <cwctype>
#include <climits>
#include <cstdarg>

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

/* 菜单 ID：避开控件 1001-1022 与状态栏 3001 */
#define ID_ABOUT        3998
#define ID_LANG_AUTO    3999
#define ID_LANG_BASE    4000

#define ABOUT_CLASS         L"FileAttrV2AboutClass"
#define REG_LANG            L"Software\\Xuanhhx\\FileAttrTool"
#define CLASS_NAME          L"FileAttrToolV2CppClass"
#define IDC_ABOUT_LINK  5001
#define IDC_ABOUT_OK    5002

static const wchar_t* W_CLASS = L"FileAttrToolV2CppClass";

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
static HMENU g_hMenu = nullptr;
static int g_dpi = 96;
static std::wstring g_currentDir;
static std::wstring g_initialDir;
static std::vector<RowInfo> g_rows;
static WNDPROC g_oldEditProc = nullptr;
static HWND g_aboutHwnd = nullptr;
static std::wstring g_langArg;   // --lang=TAG

/* ---------- 多语言状态 ---------- */
static int g_langIdx = 0;
static const LocaleInfo* L = &g_locales[0];
#define TR(key) (L->key)
static std::wstring appTitle() { return std::wstring(TR(title)); }

static std::wstring Fmt(const wchar_t* fmt, ...)
{
    wchar_t buf[4096];
    va_list ap;
    va_start(ap, fmt);
    int n = vswprintf(buf, 4096, fmt, ap);
    va_end(ap);
    return n > 0 ? std::wstring(buf) : std::wstring();
}

/* ---------- 语言匹配与偏好 ---------- */
static int findLocaleByTag(const std::wstring& tag)
{
    for (int i = 0; i < g_localeCount; ++i)
        if (_wcsicmp(g_locales[i].tag, tag.c_str()) == 0) return i;
    return -1;
}

static int matchLocaleFallback(const std::wstring& in)
{
    std::wstring tag = in;
    std::replace(tag.begin(), tag.end(), L'_', L'-');
    int exact = findLocaleByTag(tag);
    if (exact >= 0) return exact;
    std::wstring base = tag.substr(0, tag.find(L'-'));
    for (int i = 0; i < g_localeCount; ++i) {
        std::wstring lb = g_locales[i].tag;
        lb = lb.substr(0, lb.find(L'-'));
        if (_wcsicmp(lb.c_str(), base.c_str()) != 0) continue;
        if (_wcsicmp(base.c_str(), L"zh") == 0) {
            if (tag.find(L"Hant") != std::wstring::npos ||
                tag.find(L"TW") != std::wstring::npos ||
                tag.find(L"HK") != std::wstring::npos ||
                tag.find(L"MO") != std::wstring::npos)
                return findLocaleByTag(L"zh-TW");
            return findLocaleByTag(L"zh-CN");
        }
        if (_wcsicmp(base.c_str(), L"es") == 0)
            return (tag.find(L"ES") != std::wstring::npos)
                       ? findLocaleByTag(L"es-ES") : findLocaleByTag(L"es-419");
        if (_wcsicmp(base.c_str(), L"pt") == 0)
            return (tag.find(L"BR") != std::wstring::npos)
                       ? findLocaleByTag(L"pt-BR") : findLocaleByTag(L"pt-PT");
        if (_wcsicmp(base.c_str(), L"fr") == 0)
            return (tag.find(L"CA") != std::wstring::npos)
                       ? findLocaleByTag(L"fr-CA") : findLocaleByTag(L"fr-FR");
        if (_wcsicmp(base.c_str(), L"de") == 0)
            return (tag.find(L"CH") != std::wstring::npos)
                       ? findLocaleByTag(L"de-CH") : findLocaleByTag(L"de-DE");
        if (_wcsicmp(base.c_str(), L"nl") == 0)
            return (tag.find(L"BE") != std::wstring::npos)
                       ? findLocaleByTag(L"nl-BE") : findLocaleByTag(L"nl-NL");
        if (_wcsicmp(base.c_str(), L"en") == 0)
            return (tag.find(L"GB") != std::wstring::npos)
                       ? findLocaleByTag(L"en-GB") : findLocaleByTag(L"en-US");
        return i;
    }
    return -1;
}

static std::wstring configFilePath()
{
    wchar_t base[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    std::wstring dir = (n > 0 && n < MAX_PATH) ? std::wstring(base) : std::wstring();
    if (dir.empty()) {
        wchar_t home[MAX_PATH] = {};
        if (GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH) > 0) dir = home;
    }
    dir += L"\\Xuanhhx\\FileAttrTool";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\lang.txt";
}

static std::string WToA(const std::wstring& w)
{
    int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    if (n > 0) WideCharToMultiByte(CP_ACP, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

static std::wstring loadLangPref()
{
    std::string cfg = WToA(configFilePath());
    FILE* f = fopen(cfg.c_str(), "rb");
    if (f) {
        char raw[256] = {};
        size_t n = fread(raw, 1, sizeof(raw) - 1, f);
        fclose(f);
        size_t off = 0;
        if (n >= 3 && (unsigned char)raw[0] == 0xEF &&
            (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF) off = 3;
        std::string s(raw + off, raw + n);
        while (!s.empty() && (s.back() == '\r' || s.back() == '\n' ||
                              s.back() == ' ' || s.back() == '\t')) s.pop_back();
        if (!s.empty()) {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
            std::wstring ws(wlen, L'\0');
            if (wlen > 0) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &ws[0], wlen);
            return ws;
        }
    }
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_LANG, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return L"";
    wchar_t buf[128] = {}; DWORD sz = sizeof(buf); DWORD type = 0;
    LONG r = RegQueryValueExW(key, L"Language", nullptr, &type, (BYTE*)buf, &sz);
    RegCloseKey(key);
    return (r == ERROR_SUCCESS) ? std::wstring(buf) : L"";
}

static void saveLangPref(const std::wstring& tag)
{
    std::string cfg = WToA(configFilePath());
    FILE* f = fopen(cfg.c_str(), "wb");
    if (f) {
        std::string s = WToA(tag);
        fwrite(s.data(), 1, s.size(), f);
        fclose(f);
    }
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_LANG, 0, nullptr, 0, KEY_SET_VALUE,
                        nullptr, &key, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(key, L"Language", 0, REG_SZ, (const BYTE*)tag.c_str(),
                       (DWORD)((tag.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(key);
    }
}

static int detectSystemLocale()
{
    using PFN = BOOL (WINAPI *)(DWORD, PULONG, LPWSTR, PULONG);
    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    if (!k) return -1;
    PFN fn = (PFN)GetProcAddress(k, "GetSystemPreferredUILanguages");
    if (!fn) return -1;
    ULONG cnt = 0, sz = 0;
    fn(MUI_LANGUAGE_NAME, &cnt, nullptr, &sz);
    if (!cnt || !sz || sz > 4096) return -1;
    std::vector<wchar_t> buf(sz);
    if (!fn(MUI_LANGUAGE_NAME, &cnt, buf.data(), &sz)) return -1;
    std::wstring list(buf.data(), sz);
    size_t pos = 0;
    while (pos < list.size()) {
        std::wstring one = list.substr(pos);
        one = one.substr(0, one.find(L'\0'));
        if (!one.empty()) {
            int idx = matchLocaleFallback(one);
            if (idx >= 0) return idx;
        }
        size_t nul = list.find(L'\0', pos);
        if (nul == std::wstring::npos) break;
        pos = nul + 1;
    }
    return -1;
}

static void initLanguage()
{
    int idx = -1;
    if (!g_langArg.empty()) {
        idx = findLocaleByTag(g_langArg);
        if (idx < 0) idx = matchLocaleFallback(g_langArg);
    }
    if (idx < 0) {
        std::wstring pref = loadLangPref();
        if (!pref.empty()) idx = matchLocaleFallback(pref);
    }
    if (idx < 0) idx = detectSystemLocale();
    if (idx < 0) idx = 0;
    g_langIdx = idx;
    L = &g_locales[idx];
}

/* ---------- helpers ---------- */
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
    if (p == path.size() - 1) {
        size_t q = path.find_last_of(L"\\/", p - 1);
        if (q == std::wstring::npos) return path.substr(0, p + 1);
        return path.substr(0, q + 1);
    }
    if (p == 2 && path.size() >= 3 && path[1] == L':') return path.substr(0, 3);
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
    if (isDir) return TR(type_folder);
    size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos || dot == 0) return TR(type_file);
    std::wstring ext = name.substr(dot);
    for (size_t i = 0; i < ext.size(); ++i) ext[i] = towupper(ext[i]);
    return ext;
}

static bool LoadDirectory(const std::wstring& dir)
{
    DWORD a = GetFileAttributesW(dir.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(g_hwnd, Fmt(TR(err_dir_missing), dir.c_str()).c_str(),
                    TR(err_title), MB_OK | MB_ICONERROR);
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
        std::wstring folder = TR(type_folder);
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

    std::wstring status = Fmt(TR(q_status), folderCount, fileCount);
    if (IsChecked(g_chkShowSys) && sysCount > 0)
        status += Fmt(TR(q_status_sys), sysCount);
    status += Fmt(TR(q_status_cur), dir.c_str());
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
        MessageBoxW(g_hwnd, TR(msg_no_select), TR(msg_hint), MB_OK | MB_ICONWARNING);
        return;
    }
    if (MessageBoxW(g_hwnd, TR(q_confirm_apply), TR(msg_confirm),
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
    if (ok > 0) LoadDirectoryFromEdit();
    if (failed > 0) {
        MessageBoxW(g_hwnd, Fmt(TR(q_apply_fail), ok, failed).c_str(),
                    TR(msg_done), MB_OK | MB_ICONWARNING);
    } else {
        MessageBoxW(g_hwnd, Fmt(TR(q_apply_ok), ok).c_str(),
                    TR(msg_success), MB_OK | MB_ICONINFORMATION);
    }
}

enum QuickAction { ACT_HIDDEN, ACT_UNHIDDEN, ACT_READONLY, ACT_UNREADONLY };

static void QuickApply(QuickAction action)
{
    const wchar_t* actionName = TR(act_hide);
    DWORD bit = 0;
    bool add = false;
    switch (action) {
        case ACT_HIDDEN:     actionName = TR(act_hide);   bit = FILE_ATTRIBUTE_HIDDEN; add = true; break;
        case ACT_UNHIDDEN:   actionName = TR(act_unhide); bit = FILE_ATTRIBUTE_HIDDEN; add = false; break;
        case ACT_READONLY:   actionName = TR(act_ro);     bit = FILE_ATTRIBUTE_READONLY; add = true; break;
        case ACT_UNREADONLY: actionName = TR(act_unro);   bit = FILE_ATTRIBUTE_READONLY; add = false; break;
    }

    int count = 0;
    int idx = -1;
    while ((idx = ListView_GetNextItem(g_hList, idx, LVNI_SELECTED)) >= 0) ++count;
    if (count == 0) {
        MessageBoxW(g_hwnd, TR(msg_no_select), TR(msg_hint), MB_OK | MB_ICONWARNING);
        return;
    }
    if (MessageBoxW(g_hwnd, Fmt(TR(q_confirm_action), actionName).c_str(),
                    TR(msg_confirm), MB_YESNO | MB_ICONQUESTION) == IDNO) return;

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
        MessageBoxW(g_hwnd, Fmt(TR(q_act_fail), actionName, ok, failed).c_str(),
                    TR(msg_done), MB_OK | MB_ICONWARNING);
    } else {
        MessageBoxW(g_hwnd, Fmt(TR(q_act_ok), actionName, ok).c_str(),
                    TR(msg_success), MB_OK | MB_ICONINFORMATION);
    }
}

static void BrowseDirectory()
{
    wchar_t display[MAX_PATH] = {};
    BROWSEINFOW bi = {};
    bi.hwndOwner = g_hwnd;
    bi.lpszTitle = TR(sel_dir);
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
        MessageBoxW(g_hwnd, TR(err_foldopt), TR(err_title), MB_OK | MB_ICONERROR);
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

static void Move(HWND h, int x, int y, int w, int ht)
{
    MoveRaw(h, MulDiv(x, g_dpi, 96), MulDiv(y, g_dpi, 96),
            MulDiv(w, g_dpi, 96), MulDiv(ht, g_dpi, 96));
}

static int TextWidth(HWND h)
{
    if (!h) return 0;
    wchar_t buf[512] = {};
    GetWindowTextW(h, buf, 512);
    HDC dc = GetDC(h);
    if (!dc) return 0;
    HFONT old = (HFONT)SelectObject(dc, g_font ? g_font : (HFONT)GetStockObject(DEFAULT_GUI_FONT));
    SIZE sz = {};
    GetTextExtentPoint32W(dc, buf, (int)wcslen(buf), &sz);
    if (old) SelectObject(dc, old);
    ReleaseDC(h, dc);
    return sz.cx * 96 / g_dpi;  // 回到 96 DPI 基准
}

static void SetColumns()
{
    if (!g_hList) return;
    ListView_DeleteColumn(g_hList, 0);
    ListView_DeleteColumn(g_hList, 0);
    ListView_DeleteColumn(g_hList, 0);
    ListView_DeleteColumn(g_hList, 0);
    ListView_DeleteColumn(g_hList, 0);
    const wchar_t* headers[] = { TR(col_name), TR(col_size), TR(col_type), TR(col_attr), TR(col_mtime) };
    int widths[] = { 280, 100, 90, 120, 160 };
    for (int i = 0; i < 5; ++i) {
        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        col.pszText = const_cast<wchar_t*>(headers[i]);
        col.cx = MulDiv(widths[i], g_dpi, 96);
        col.iSubItem = i;
        ListView_InsertColumn(g_hList, i, &col);
    }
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
    int lblW = std::max(40, TextWidth(GetDlgItem(g_hwnd, ID_DIR_LABEL)) + 8);
    Move(GetDlgItem(g_hwnd, ID_DIR_LABEL), x0, topY + 3, lblW, ctlH);
    int x = x0 + lblW + 6;
    int browseW = std::max(60, TextWidth(GetDlgItem(g_hwnd, ID_BTN_BROWSE)) + 20);
    int refreshW = std::max(60, TextWidth(GetDlgItem(g_hwnd, ID_BTN_REFRESH)) + 20);
    int showW = std::max(90, TextWidth(g_chkShowSys) + 24);
    int foldW = std::max(90, TextWidth(GetDlgItem(g_hwnd, ID_BTN_FOLDOPT)) + 20);
    int rightBlock = browseW + 8 + refreshW + 20 + showW + 20 + foldW + 12;
    int editW = cw * 96 / g_dpi - x - rightBlock;
    if (editW < 100) editW = 100;
    Move(g_hDirEdit, x, topY, editW, ctlH);
    x += editW + 8;
    Move(GetDlgItem(g_hwnd, ID_BTN_BROWSE), x, topY, browseW, ctlH); x += browseW + 8;
    Move(GetDlgItem(g_hwnd, ID_BTN_REFRESH), x, topY, refreshW, ctlH); x += refreshW + 20;
    Move(g_chkShowSys, x, topY + 2, showW, ctlH); x += showW + 20;
    Move(GetDlgItem(g_hwnd, ID_BTN_FOLDOPT), x, topY, foldW, ctlH);

    int midY = topY + ctlH + 12;
    int midH = ch * 96 / g_dpi - midY - (sh * 96 / g_dpi) - 12;
    if (midH < 200) midH = 200;
    int attrW = 280;
    int listW = cw * 96 / g_dpi - x0 - attrW - 12 - x0;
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

/* ---------- 关于对话框 ---------- */
static HFONT g_aboutFont = nullptr, g_aboutLinkFont = nullptr;
static LRESULT CALLBACK AboutProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_CREATE: {
        g_aboutFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L->font);
        g_aboutLinkFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, TRUE, FALSE,
            DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L->font);
        HWND t = CreateWindowExW(0, WC_STATICW, appTitle().c_str(),
                    WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                    20, 16, 420, 30, h, nullptr, nullptr, nullptr);
        HWND d = CreateWindowExW(0, WC_STATICW, TR(a_desc),
                    WS_CHILD | WS_VISIBLE | SS_LEFT,
                    20, 50, 420, 44, h, nullptr, nullptr, nullptr);
        std::wstring a = std::wstring(TR(a_author)) + L": " + APP_AUTHOR;
        HWND sa = CreateWindowExW(0, WC_STATICW, a.c_str(),
                    WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                    20, 100, 420, 26, h, nullptr, nullptr, nullptr);
        std::wstring r = std::wstring(TR(a_repo)) + L":";
        HWND sr = CreateWindowExW(0, WC_STATICW, r.c_str(),
                    WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                    20, 130, 90, 28, h, nullptr, nullptr, nullptr);
        HWND link = CreateWindowExW(0, WC_STATICW, APP_REPO,
                    WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_NOTIFY,
                    116, 130, 324, 28, h, (HMENU)(INT_PTR)IDC_ABOUT_LINK, nullptr, nullptr);
        CreateWindowExW(0, WC_BUTTONW, TR(a_ok),
                    WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP,
                    350, 186, 88, 30, h, (HMENU)(INT_PTR)IDC_ABOUT_OK, nullptr, nullptr);
        HWND ctrls[] = { t, d, sa, sr, link };
        for (HWND c : ctrls) SendMessageW(c, WM_SETFONT, (WPARAM)g_aboutFont, TRUE);
        SendMessageW(link, WM_SETFONT, (WPARAM)g_aboutLinkFont, TRUE);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)w;
        if ((int)GetDlgCtrlID((HWND)l) == IDC_ABOUT_LINK) SetTextColor(dc, RGB(0, 80, 220));
        else SetTextColor(dc, RGB(30, 40, 55));
        SetBkMode(dc, TRANSPARENT);
        return (LRESULT)GetStockObject(WHITE_BRUSH);
    }
    case WM_COMMAND:
        if (LOWORD(w) == IDC_ABOUT_OK) { DestroyWindow(h); return 0; }
        if (LOWORD(w) == IDC_ABOUT_LINK && HIWORD(w) == STN_CLICKED) {
            ShellExecuteW(nullptr, L"open", APP_REPO, nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        }
        return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
        g_aboutHwnd = nullptr;
        if (g_aboutFont) { DeleteObject(g_aboutFont); g_aboutFont = nullptr; }
        if (g_aboutLinkFont) { DeleteObject(g_aboutLinkFont); g_aboutLinkFont = nullptr; }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void ShowAbout(HWND parent)
{
    if (g_aboutHwnd) return;
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = AboutProc;
        wc.hInstance = g_hInst;
        wc.hIcon = LoadAppIcon(g_hInst);
        wc.hIconSm = LoadAppIcon(g_hInst);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
        wc.lpszClassName = ABOUT_CLASS;
        if (RegisterClassExW(&wc)) registered = true;
    }
    int w = 460, h = 250;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    DWORD exStyle = WS_EX_DLGMODALFRAME | (L->rtl ? (WS_EX_LAYOUTRTL | WS_EX_RTLREADING) : 0);
    g_aboutHwnd = CreateWindowExW(exStyle, ABOUT_CLASS, TR(menu_about),
        WS_POPUPWINDOW | WS_CAPTION | WS_SYSMENU,
        x, y, w, h, parent, nullptr, g_hInst, nullptr);
    if (g_aboutHwnd) {
        ApplyAppIcon(g_aboutHwnd, g_hInst);
        EnableWindow(parent, FALSE);
        ShowWindow(g_aboutHwnd, SW_SHOW);
        UpdateWindow(g_aboutHwnd);
        MSG msg;
        while (g_aboutHwnd && GetMessageW(&msg, nullptr, 0, 0)) {
            if (!IsDialogMessageW(g_aboutHwnd, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
    }
}

/* ---------- 菜单 ---------- */
static void BuildMenuBar(HWND hwnd)
{
    if (g_hMenu) { DestroyMenu(g_hMenu); g_hMenu = nullptr; }
    HMENU bar = CreateMenu();
    HMENU lang = CreatePopupMenu();
    AppendMenuW(lang, MF_STRING, ID_LANG_AUTO, TR(menu_auto));
    AppendMenuW(lang, MF_SEPARATOR, 0, nullptr);
    for (int i = 0; i < g_localeCount; ++i)
        AppendMenuW(lang, MF_STRING | (i == g_langIdx ? MF_CHECKED : MF_UNCHECKED),
                    ID_LANG_BASE + i, g_locales[i].name);
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)lang, TR(menu_lang));
    AppendMenuW(bar, MF_STRING, ID_ABOUT, TR(menu_about));
    SetMenu(hwnd, bar);
    DrawMenuBar(hwnd);
    g_hMenu = bar;
}

struct TextMap { HWND h; const wchar_t* v; };

static void SetLanguage(int idx)
{
    if (idx < 0 || idx >= g_localeCount) return;
    g_langIdx = idx;
    L = &g_locales[idx];
    saveLangPref(L->tag);

    SetWindowTextW(g_hwnd, appTitle().c_str());

    TextMap texts[] = {
        { GetDlgItem(g_hwnd, ID_DIR_LABEL), TR(dir_label) },
        { GetDlgItem(g_hwnd, ID_BTN_BROWSE), TR(btn_browse) },
        { GetDlgItem(g_hwnd, ID_BTN_REFRESH), TR(btn_refresh) },
        { g_chkShowSys, TR(chk_showsys) },
        { GetDlgItem(g_hwnd, ID_BTN_FOLDOPT), TR(btn_foldopt) },
        { GetDlgItem(g_hwnd, ID_LIST_GROUP), TR(grp_filelist) },
        { GetDlgItem(g_hwnd, ID_ATTR_GROUP), TR(grp_attr) },
        { g_chkRo, TR(chk_ro) }, { g_chkHidden, TR(chk_hidden) },
        { g_chkSystem, TR(chk_system) }, { g_chkArchive, TR(chk_archive) },
        { GetDlgItem(g_hwnd, ID_BTN_APPLY), TR(btn_apply) },
        { GetDlgItem(g_hwnd, ID_BTN_CLEAR), TR(btn_clear) },
        { GetDlgItem(g_hwnd, ID_LABEL_SHORTCUT), TR(lbl_shortcut) },
        { GetDlgItem(g_hwnd, ID_BTN_HIDE), TR(btn_hide) },
        { GetDlgItem(g_hwnd, ID_BTN_UNHIDE), TR(btn_unhide) },
        { GetDlgItem(g_hwnd, ID_BTN_RO), TR(btn_ro) },
        { GetDlgItem(g_hwnd, ID_BTN_UNRO), TR(btn_unro) },
        { GetDlgItem(g_hwnd, ID_TIP1), TR(tip1) },
        { GetDlgItem(g_hwnd, ID_TIP2), TR(tip2) },
    };
    for (auto& t : texts) if (t.h) SetWindowTextW(t.h, t.v);

    if (g_font) DeleteObject(g_font);
    g_font = CreateFontW(-MulDiv(10, g_dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L->font);
    HWND ctrls[] = { g_hDirEdit, g_hList, g_hStatus, g_chkRo, g_chkHidden,
                     g_chkSystem, g_chkArchive, g_chkShowSys,
                     GetDlgItem(g_hwnd, ID_DIR_LABEL), GetDlgItem(g_hwnd, ID_BTN_BROWSE),
                     GetDlgItem(g_hwnd, ID_BTN_REFRESH), GetDlgItem(g_hwnd, ID_BTN_FOLDOPT),
                     GetDlgItem(g_hwnd, ID_LIST_GROUP), GetDlgItem(g_hwnd, ID_ATTR_GROUP),
                     GetDlgItem(g_hwnd, ID_BTN_APPLY), GetDlgItem(g_hwnd, ID_BTN_CLEAR),
                     GetDlgItem(g_hwnd, ID_LABEL_SHORTCUT), GetDlgItem(g_hwnd, ID_BTN_HIDE),
                     GetDlgItem(g_hwnd, ID_BTN_UNHIDE), GetDlgItem(g_hwnd, ID_BTN_RO),
                     GetDlgItem(g_hwnd, ID_BTN_UNRO), GetDlgItem(g_hwnd, ID_TIP1),
                     GetDlgItem(g_hwnd, ID_TIP2) };
    for (HWND c : ctrls) if (c && g_font) SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);

    LONG_PTR ex = GetWindowLongPtrW(g_hwnd, GWL_EXSTYLE);
    if (L->rtl) ex |= (WS_EX_LAYOUTRTL | WS_EX_RTLREADING);
    else ex &= ~(LONG_PTR)(WS_EX_LAYOUTRTL | WS_EX_RTLREADING);
    SetWindowLongPtrW(g_hwnd, GWL_EXSTYLE, ex);
    SetWindowPos(g_hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

    BuildMenuBar(g_hwnd);
    SetColumns();
    DoLayout();
    if (!g_currentDir.empty()) LoadDirectory(g_currentDir);
    InvalidateRect(g_hwnd, nullptr, TRUE);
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
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L->font);

        MakeControl(hwnd, WC_STATICW, TR(dir_label), WS_CHILD | WS_VISIBLE | SS_LEFT, ID_DIR_LABEL);
        g_hDirEdit = MakeControl(hwnd, WC_EDITW, L"", WS_CHILD | WS_VISIBLE | WS_BORDER |
                                 WS_TABSTOP | ES_AUTOHSCROLL, ID_DIR_EDIT, WS_EX_CLIENTEDGE);
        g_oldEditProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g_hDirEdit, GWLP_WNDPROC,
                                                   reinterpret_cast<LONG_PTR>(EditProc)));
        MakeControl(hwnd, WC_BUTTONW, TR(btn_browse), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_BROWSE);
        MakeControl(hwnd, WC_BUTTONW, TR(btn_refresh), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_REFRESH);
        g_chkShowSys = MakeControl(hwnd, WC_BUTTONW, TR(chk_showsys),
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_CHK_SHOWSYS);
        MakeControl(hwnd, WC_BUTTONW, TR(btn_foldopt), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_FOLDOPT);

        MakeControl(hwnd, WC_BUTTONW, TR(grp_filelist), WS_CHILD | WS_VISIBLE | BS_GROUPBOX, ID_LIST_GROUP);
        g_hList = MakeControl(hwnd, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER |
                              LVS_REPORT | LVS_SHOWSELALWAYS, ID_LISTVIEW);
        ListView_SetExtendedListViewStyleEx(g_hList, 0,
            LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        SetColumns();

        MakeControl(hwnd, WC_BUTTONW, TR(grp_attr), WS_CHILD | WS_VISIBLE | BS_GROUPBOX, ID_ATTR_GROUP);
        g_chkRo = MakeControl(hwnd, WC_BUTTONW, TR(chk_ro), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_CHK_RO);
        g_chkHidden = MakeControl(hwnd, WC_BUTTONW, TR(chk_hidden), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_CHK_HIDDEN);
        g_chkSystem = MakeControl(hwnd, WC_BUTTONW, TR(chk_system), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_CHK_SYSTEM);
        g_chkArchive = MakeControl(hwnd, WC_BUTTONW, TR(chk_archive), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, ID_CHK_ARCHIVE);
        MakeControl(hwnd, WC_BUTTONW, TR(btn_apply), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_APPLY);
        MakeControl(hwnd, WC_BUTTONW, TR(btn_clear), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_CLEAR);
        MakeControl(hwnd, WC_STATICW, TR(lbl_shortcut), WS_CHILD | WS_VISIBLE | SS_LEFT, ID_LABEL_SHORTCUT);
        MakeControl(hwnd, WC_BUTTONW, TR(btn_hide), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_HIDE);
        MakeControl(hwnd, WC_BUTTONW, TR(btn_unhide), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_UNHIDE);
        MakeControl(hwnd, WC_BUTTONW, TR(btn_ro), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_RO);
        MakeControl(hwnd, WC_BUTTONW, TR(btn_unro), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, ID_BTN_UNRO);
        MakeControl(hwnd, WC_STATICW, TR(tip1), WS_CHILD | WS_VISIBLE | SS_LEFT, ID_TIP1);
        MakeControl(hwnd, WC_STATICW, TR(tip2), WS_CHILD | WS_VISIBLE | SS_LEFT, ID_TIP2);

        g_hStatus = CreateWindowExW(0, STATUSCLASSNAMEW, TR(status_ready),
                                    WS_CHILD | WS_VISIBLE | SB_SIMPLE, 0, 0, 100, 24,
                                    hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(3001)), g_hInst, nullptr);

        if (g_initialDir.empty()) {
            wchar_t cwd[MAX_PATH] = {};
            GetCurrentDirectoryW(MAX_PATH, cwd);
            g_initialDir = cwd;
        }
        SetWindowTextW(g_hDirEdit, g_initialDir.c_str());
        if (L->rtl) {
            LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
            ex |= (WS_EX_LAYOUTRTL | WS_EX_RTLREADING);
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex);
        }
        BuildMenuBar(hwnd);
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
        if (id == ID_ABOUT) { ShowAbout(hwnd); return 0; }
        if (id == ID_LANG_AUTO) {
            HKEY key = nullptr;
            if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_LANG, 0, KEY_SET_VALUE, &key) == ERROR_SUCCESS) {
                RegDeleteValueW(key, L"Language");
                RegCloseKey(key);
            }
            saveLangPref(L"auto");
            SetLanguage(detectSystemLocale() >= 0 ? detectSystemLocale() : 0);
            return 0;
        }
        if (id >= ID_LANG_BASE && id < ID_LANG_BASE + g_localeCount) {
            SetLanguage(id - ID_LANG_BASE);
            return 0;
        }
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

    // 启用 Per-Monitor DPI 感知（不用 manifest，避免与 MinGW 默认 manifest 冲突）
    {
        typedef BOOL (WINAPI *PFN_SETDPI)(void*);
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32) {
            PFN_SETDPI p = (PFN_SETDPI)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
            if (p) p((void*)-4);  // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        }
    }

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
    wc.lpszClassName = W_CLASS;
    RegisterClassExW(&wc);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        for (int i = 1; i < argc; ++i) {
            std::wstring a(argv[i]);
            if (a.compare(0, 7, L"--lang=") == 0) g_langArg = a.substr(7);
            else if (GetFileAttributesW(argv[i]) != INVALID_FILE_ATTRIBUTES) g_initialDir = a;
        }
        LocalFree(argv);
    }
    initLanguage();

    HDC startupDc = GetDC(nullptr);
    int startupDpi = GetDeviceCaps(startupDc, LOGPIXELSY);
    ReleaseDC(nullptr, startupDc);

    HWND hwnd = CreateWindowExW(WS_EX_WINDOWEDGE, W_CLASS, appTitle().c_str(),
                                WS_OVERLAPPEDWINDOW,
                                MulDiv(100, startupDpi, 96), MulDiv(100, startupDpi, 96),
                                MulDiv(1100, startupDpi, 96), MulDiv(700, startupDpi, 96),
                                nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;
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
