// TaskbarIconHider — 任务栏图标收纳工具（多语言增强版）
// 作者: Xuanhhx  https://github.com/xuanhhx/taskbariconhider
// 原生 Win32 C++，静态链接，零运行时依赖。
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <objbase.h>
#include <shlwapi.h>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <string>
#include <vector>
#include <algorithm>
#include <algorithm>
#include "Locales.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "dwmapi.lib")

#ifndef DWMWA_CLOAKED
#define DWMWA_CLOAKED 14
#endif
#ifndef WS_EX_TOOLWINDOW
#define WS_EX_TOOLWINDOW 0x00000080L
#endif
#ifndef LVS_EX_DOUBLEBUFFER
#define LVS_EX_DOUBLEBUFFER 0x00010000
#endif

#define APP_VER        L"v2.0"
#define CLASS_NAME     L"TaskbarIconHiderWndClass"
#define ABOUT_CLASS    L"TaskbarHiderAboutClass"
#define REG_LANG       L"Software\\Xuanhhx\\TaskbarIconHider"
#define TRAY_ICON_ID   1
#define WM_TRAY        (WM_APP + 1)
#define WM_RELOAD      (WM_APP + 2)

// 控件 ID
#define ID_EDIT        1001
#define ID_HIDE_INPUT  1002
#define ID_RESTORE_IN  1003
#define ID_LIST        1004
#define ID_BTN_REFRESH 1005
#define ID_BTN_HIDESEL 1006
#define ID_BTN_RESTSEL 1007
#define ID_BTN_RESTALL 1008
#define ID_CHK_KEEP    1009
#define ID_ST_STATUS   1010
#define ID_LBL_INPUT   1011

// 菜单 ID
#define ID_ABOUT       3998
#define ID_LANG_AUTO   3999
#define ID_LANG_BASE   4000

// 托盘菜单 ID
#define ID_TRAY_SHOW   4101
#define ID_TRAY_RESTALL 4102
#define ID_TRAY_EXITKEEP 4103
#define ID_TRAY_EXITREST 4104

// 关于对话框控件
#define IDC_ABOUT_LINK 5001
#define IDC_ABOUT_OK   5002

static const wchar_t* REPO_URL = L"https://github.com/xuanhhx/taskbariconhider";

/* ---------- 多语言状态 ---------- */
static int g_langIdx = 0;
static const LocaleInfo* L = &g_locales[0];
#define TR(key) (L->key)
static std::wstring appTitle() { return std::wstring(TR(title)); }

// MinGW 的 vswprintf 把 %s 当窄串；这里统一把格式串里的裸 %s 规范成 %ls
static std::wstring normFmt(const wchar_t* fmt)
{
    std::wstring in(fmt), out;
    size_t i = 0;
    while (i < in.size()) {
        if (in[i] != L'%') { out += in[i++]; continue; }
        if (i + 1 < in.size() && in[i + 1] == L'%') { out += L'%%'; i += 2; continue; }
        size_t j = i + 1;
        // 跳过 flags / width / precision
        while (j < in.size() && (in[j] == L'-' || in[j] == L'+' || in[j] == L' ' ||
               in[j] == L'#' || in[j] == L'0' || (in[j] >= L'0' && in[j] <= L'9') ||
               in[j] == L'.')) ++j;
        out += in.substr(i, j - i);
        if (j < in.size() && in[j] == L's') {
            // 仅当没有长度修饰符 l 时补 l
            bool hasL = (j > i + 1 && in[j - 1] == L'l');
            if (!hasL) out += L'l';
            out += L's';
            i = j + 1;
        } else if (j < in.size()) {
            out += in[j];
            i = j + 1;
        } else {
            i = j;
        }
    }
    return out;
}

static std::wstring Fmt(const wchar_t* fmt, ...)
{
    std::wstring nf = normFmt(fmt);
    wchar_t buf[16384];
    va_list ap;
    va_start(ap, fmt);
    int n = vswprintf(buf, 16384, nf.c_str(), ap);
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

static std::wstring configDir()
{
    wchar_t base[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    std::wstring dir = (n > 0 && n < MAX_PATH) ? std::wstring(base) : std::wstring();
    if (dir.empty()) {
        wchar_t home[MAX_PATH] = {};
        if (GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH) > 0) dir = home;
    }
    dir += L"\\Xuanhhx\\TaskbarIconHider";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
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
    std::wstring cfg = configDir() + L"\\lang.txt";
    FILE* f = _wfopen(cfg.c_str(), L"rb");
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
    std::wstring cfg = configDir() + L"\\lang.txt";
    FILE* f = _wfopen(cfg.c_str(), L"wb");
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

static std::wstring g_langArg;   // --lang=TAG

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

/* ---------- 全局状态 ---------- */
static HINSTANCE g_hInst = nullptr;
static HWND g_hwnd = nullptr;
static HWND g_hList = nullptr;
static HWND g_hEdit = nullptr;
static HWND g_hStatus = nullptr;
static HFONT g_font = nullptr;
static HMENU g_hMenu = nullptr;
static int g_dpi = 96;
static bool g_guiMode = false;
static bool g_keepMode = false;
static std::vector<HWND> g_hidden;      // 已被本工具隐藏的窗口
static NOTIFYICONDATAW g_nid = {};
static bool g_trayAdded = false;
static bool g_exitRestore = false;
static HWND g_aboutHwnd = nullptr;

static int S(int x) { return MulDiv(x, g_dpi, 96); }

// 用当前字体测量文本像素宽度
static int textWidth(const wchar_t* s)
{
    HWND tmp = g_hwnd ? g_hwnd : GetDesktopWindow();
    HDC dc = GetDC(tmp);
    if (g_font) SelectObject(dc, g_font);
    SIZE sz = {};
    GetTextExtentPoint32W(dc, s, (int)wcslen(s), &sz);
    ReleaseDC(tmp, dc);
    return sz.cx;
}

static void CenterWindow(HWND h, HWND parent)
{
    RECT rc, pr, wr;
    GetWindowRect(h, &rc);
    int w = rc.right - rc.left, hgt = rc.bottom - rc.top;
    int sx, sy;
    if (parent && IsWindow(parent)) {
        GetWindowRect(parent, &pr);
        sx = (pr.left + pr.right) / 2; sy = (pr.top + pr.bottom) / 2;
    } else {
        sx = GetSystemMetrics(SM_CXSCREEN) / 2;
        sy = GetSystemMetrics(SM_CYSCREEN) / 2;
    }
    SetWindowPos(h, nullptr, sx - w / 2, sy - hgt / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    (void)wr;
}

static bool isHidden(HWND h)
{
    return std::find(g_hidden.begin(), g_hidden.end(), h) != g_hidden.end();
}
static void addHidden(HWND h)
{
    if (!isHidden(h)) g_hidden.push_back(h);
}
static void removeHidden(HWND h)
{
    g_hidden.erase(std::remove(g_hidden.begin(), g_hidden.end(), h), g_hidden.end());
}

/* ---------- 核心：隐藏/恢复 ---------- */
static void hideWindow(HWND hwnd)
{
    if (!IsWindow(hwnd)) return;
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) { addHidden(hwnd); return; }
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex | WS_EX_TOOLWINDOW);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    addHidden(hwnd);
}

static void restoreWindow(HWND hwnd)
{
    if (!IsWindow(hwnd)) { removeHidden(hwnd); return; }
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (!(ex & WS_EX_TOOLWINDOW)) { removeHidden(hwnd); return; }
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex & ~WS_EX_TOOLWINDOW);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    removeHidden(hwnd);
}

static void restoreAll()
{
    std::vector<HWND> snap = g_hidden;
    for (HWND h : snap) restoreWindow(h);
    g_hidden.clear();
}

struct WinInfo {
    HWND hwnd;
    DWORD pid;
    std::wstring proc;
    std::wstring title;
    bool hidden;
};

static std::wstring procNameOf(DWORD pid)
{
    std::wstring name;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h) {
        wchar_t buf[MAX_PATH] = {};
        DWORD sz = MAX_PATH;
        if (QueryFullProcessImageNameW(h, 0, buf, &sz)) {
            std::wstring full(buf);
            size_t p = full.find_last_of(L"\\/");
            name = (p == std::wstring::npos) ? full : full.substr(p + 1);
        }
        CloseHandle(h);
    }
    return name;
}

static bool isCloaked(HWND hwnd)
{
    BOOL cloaked = FALSE;
    HRESULT hr = DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
    return SUCCEEDED(hr) && cloaked;
}

static std::vector<WinInfo> enumerateWindows()
{
    std::vector<WinInfo> out;
    DWORD self = GetCurrentProcessId();
    EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
        std::vector<WinInfo>* v = reinterpret_cast<std::vector<WinInfo>*>(lp);
        if (!IsWindowVisible(hwnd)) return TRUE;
        if (GetWindow(hwnd, GW_OWNER) != nullptr) return TRUE;
        int len = GetWindowTextLengthW(hwnd);
        if (len <= 0) return TRUE;
        if (isCloaked(hwnd)) return TRUE;
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == GetCurrentProcessId()) return TRUE;
        wchar_t buf[1024] = {};
        GetWindowTextW(hwnd, buf, 1024);
        WinInfo wi;
        wi.hwnd = hwnd; wi.pid = pid;
        wi.title = buf;
        wi.proc = procNameOf(pid);
        // 以窗口真实样式位判定隐藏状态（跨 CLI 进程有效）
        wi.hidden = ((GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) != 0);
        v->push_back(wi);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&out));
    return out;
}

static bool matchTarget(const WinInfo& wi, const std::wstring& key, int mode)
{
    if (mode == 0) {  // PID
        return Fmt(L"%lu", wi.pid) == key;
    } else if (mode == 1) {  // 进程名
        std::wstring k = key, p = wi.proc;
        std::transform(k.begin(), k.end(), k.begin(), towlower);
        std::transform(p.begin(), p.end(), p.begin(), towlower);
        return p == k || (p + L".exe") == k || p == k + L".exe";
    } else {  // 标题（子串、不区分大小写）
        std::wstring k = key, t = wi.title;
        std::transform(k.begin(), k.end(), k.begin(), towlower);
        std::transform(t.begin(), t.end(), t.begin(), towlower);
        return t.find(k) != std::wstring::npos;
    }
}

/* ---------- 控制台帮助 ---------- */
static bool g_outRedirected = false;

// 统一输出：诊断文件用 UTF-8 写入，真实控制台走 wprintf
static void emit(const std::wstring& s)
{
    if (g_outRedirected) {
        int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
        std::string u(n, '\0');
        if (n > 0) WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &u[0], n, nullptr, nullptr);
        fwrite(u.data(), 1, u.size(), stdout);
    } else {
        wprintf(L"%s", s.c_str());
    }
}

static void ensureConsole()
{
    // 诊断用：TBH_DUMP_FILE 环境变量存在时把 stdout 重定向到 UTF-8 文件
    if (!g_outRedirected) {
        wchar_t dump[MAX_PATH] = {};
        DWORD n = GetEnvironmentVariableW(L"TBH_DUMP_FILE", dump, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            FILE* f = nullptr;
            (void)_wsetlocale(LC_ALL, L".UTF8");
            if (freopen_s(&f, WToA(dump).c_str(), "wb", stdout) == 0 && f) {
                g_outRedirected = true;
                return;
            }
        }
    }
    if (g_outRedirected) return;
    if (GetConsoleWindow()) return;
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE* f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stdout);
        freopen_s(&f, "CONIN$", "r", stdin);
    } else {
        AllocConsole();
        FILE* f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stdout);
        freopen_s(&f, "CONIN$", "r", stdin);
    }
    SetConsoleOutputCP(CP_UTF8);
    setlocale(LC_ALL, ".UTF8");
}

static void printHelp()
{
    ensureConsole();
    std::wstring s;
    s += Fmt(L"Taskbar Icon Hider %s - %s\n", APP_VER, TR(app_name));
    struct Row { const wchar_t* flag; const wchar_t* desc; } rows[] = {
        { L"", TR(usage) }, { L"", TR(d_noargs) }, { L"--gui", TR(d_gui) },
        { L"--list", TR(d_list) }, { L"--hide --pid <PID>", TR(d_hide_pid) },
        { L"--hide --name <name>", TR(d_hide_name) }, { L"--hide --title <title>", TR(d_hide_title) },
        { L"--restore --pid <PID>", TR(d_restore_pid) }, { L"--restore --name <name>", TR(d_restore_name) },
        { L"--restore --title <title>", TR(d_restore_title) }, { L"--restore --all", TR(d_restore_all) },
        { L"--keep", TR(d_keep) },
        { L"--lang=TAG", L"Specify language / 指定语言" },
        { L"--list-langs", L"List languages / 列出语言" },
        { L"--help", TR(d_help) },
    };
    for (auto& r : rows) {
        std::wstring f(r.flag);
        while (f.size() < 25) f += L" ";
        s += Fmt(L"  %s%s\n", f.c_str(), r.desc);
    }
    s += Fmt(L"\n%s\n", TR(examples));
    s += L"  TaskbarIconHider.exe --list\n";
    s += L"  TaskbarIconHider.exe --hide --name notepad.exe --keep\n";
    s += L"  TaskbarIconHider.exe --hide --title \"Untitled - Notepad\"\n";
    s += L"  TaskbarIconHider.exe --restore --all\n";
    s += Fmt(L"\nAuthor: Xuanhhx\nRepo:   %s\n", REPO_URL);
    emit(s);
}

static void printLangs()
{
    ensureConsole();
    std::wstring s = Fmt(L"%d languages:\n", g_localeCount);
    for (int i = 0; i < g_localeCount; ++i) {
        std::wstring tag(g_locales[i].tag);
        while (tag.size() < 8) tag += L" ";
        s += Fmt(L"  %s%s\n", tag.c_str(), g_locales[i].name);
    }
    emit(s);
}

static void consoleList()
{
    ensureConsole();
    std::vector<WinInfo> v = enumerateWindows();
    std::wstring s = Fmt(L"%-8s %-24s %s\n", L"PID", TR(col_proc), TR(col_title));
    for (const WinInfo& wi : v)
        s += Fmt(L"%-8lu %-24s %s%s\n", wi.pid, wi.proc.c_str(), wi.title.c_str(),
                 wi.hidden ? L" *" : L"");
    s += Fmt(L"%s\n", Fmt(TR(msg_total), (int)v.size()).c_str());
    emit(s);
}

/* ---------- 托盘 ---------- */
static void addTray(HWND hwnd)
{
    if (g_trayAdded) return;
    memset(&g_nid, 0, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = hwnd;
    g_nid.uID = TRAY_ICON_ID;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCE(1), IMAGE_ICON,
                                    S(16), S(16), LR_DEFAULTCOLOR);
    if (!g_nid.hIcon) g_nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcsncpy(g_nid.szTip, TR(tray_tip), 128);
    Shell_NotifyIconW(NIM_ADD, &g_nid);
    g_trayAdded = true;
}
static void removeTray()
{
    if (!g_trayAdded) return;
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    g_trayAdded = false;
}
static void updateTrayTip()
{
    if (!g_trayAdded) return;
    wcsncpy(g_nid.szTip, TR(tray_tip), 128);
    g_nid.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

static void showTrayMenu(HWND hwnd)
{
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_TRAY_SHOW, TR(tray_show));
    AppendMenuW(menu, MF_STRING, ID_TRAY_RESTALL, TR(tray_restore_all));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXITKEEP, TR(tray_exit_keep));
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXITREST, TR(tray_exit_restore));
    POINT pt; GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                              pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);
    switch (cmd) {
    case ID_TRAY_SHOW:
        ShowWindow(hwnd, SW_SHOW); UpdateWindow(hwnd); SetForegroundWindow(hwnd);
        break;
    case ID_TRAY_RESTALL:
        restoreAll();
        if (g_hwnd) PostMessageW(g_hwnd, WM_RELOAD, 0, 0);
        break;
    case ID_TRAY_EXITKEEP:
        g_exitRestore = false;
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
        break;
    case ID_TRAY_EXITREST:
        g_exitRestore = true;
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
        break;
    }
}

/* ---------- 字体与菜单 ---------- */
static HFONT makeFont(const wchar_t* face, int height)
{
    return CreateFontW(-S(height), 0, 0, 0, FW_NORMAL, 0, 0, 0,
                       DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

static void buildMenuBar(HWND hwnd)
{
    if (g_hMenu) DestroyMenu(g_hMenu);
    HMENU bar = CreateMenu();
    HMENU lang = CreatePopupMenu();
    AppendMenuW(lang, MF_STRING, ID_LANG_AUTO, TR(menu_auto));
    if (g_langIdx < 0) CheckMenuItem(lang, ID_LANG_AUTO, MF_CHECKED);
    AppendMenuW(lang, MF_SEPARATOR, 0, nullptr);
    for (int i = 0; i < g_localeCount; ++i) {
        UINT flags = MF_STRING;
        if (i == g_langIdx) flags |= MF_CHECKED;
        AppendMenuW(lang, flags, ID_LANG_BASE + i, g_locales[i].name);
    }
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)lang, TR(menu_lang));
    HMENU about = CreatePopupMenu();
    AppendMenuW(about, MF_STRING, ID_ABOUT, TR(menu_about));
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)about, TR(menu_about));
    g_hMenu = bar;
    SetMenu(hwnd, bar);
    DrawMenuBar(hwnd);
}

/* ---------- 关于对话框 ---------- */
static HFONT g_aboutFont = nullptr, g_aboutLinkFont = nullptr;

static LRESULT CALLBACK AboutProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_CREATE: {
        RECT rc; GetClientRect(h, &rc);
        int cw = rc.right, ch = rc.bottom;
        g_aboutFont = makeFont(L->font, 10);
        g_aboutLinkFont = makeFont(L->font, 10);
        // 让链接字体带下划线
        LOGFONTW lf = {};
        GetObjectW(g_aboutLinkFont, sizeof(lf), &lf);
        lf.lfUnderline = TRUE;
        HFONT nl = CreateFontIndirectW(&lf);
        DeleteObject(g_aboutLinkFont);
        g_aboutLinkFont = nl;

        CreateWindowExW(0, L"STATIC", appTitle().c_str(), WS_CHILD | WS_VISIBLE | SS_CENTER,
                        S(10), S(14), cw - S(20), S(28), h, nullptr, g_hInst, nullptr);
        CreateWindowExW(0, L"STATIC", APP_VER, WS_CHILD | WS_VISIBLE | SS_CENTER,
                        S(10), S(42), cw - S(20), S(20), h, nullptr, g_hInst, nullptr);
        CreateWindowExW(0, L"STATIC", TR(a_author), WS_CHILD | WS_VISIBLE | SS_LEFT,
                        S(26), S(78), S(90), S(22), h, nullptr, g_hInst, nullptr);
        CreateWindowExW(0, L"STATIC", L"Xuanhhx", WS_CHILD | WS_VISIBLE | SS_LEFT,
                        S(120), S(78), cw - S(140), S(22), h, nullptr, g_hInst, nullptr);
        CreateWindowExW(0, L"STATIC", TR(a_repo), WS_CHILD | WS_VISIBLE | SS_LEFT,
                        S(26), S(106), S(90), S(22), h, nullptr, g_hInst, nullptr);
        HWND link = CreateWindowExW(0, L"STATIC", REPO_URL,
                        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOTIFY,
                        S(120), S(106), cw - S(140), S(22), h,
                        (HMENU)(INT_PTR)IDC_ABOUT_LINK, g_hInst, nullptr);
        CreateWindowExW(0, L"STATIC", TR(a_desc), WS_CHILD | WS_VISIBLE | SS_LEFT,
                        S(26), S(140), cw - S(52), S(52), h, nullptr, g_hInst, nullptr);
        CreateWindowExW(0, L"BUTTON", TR(a_ok), WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                        cw / 2 - S(50), S(200), S(100), S(28), h,
                        (HMENU)(INT_PTR)IDC_ABOUT_OK, g_hInst, nullptr);
        EnumChildWindows(h, [](HWND c, LPARAM) -> BOOL {
            SendMessageW(c, WM_SETFONT, (WPARAM)g_aboutFont, TRUE);
            return TRUE;
        }, 0);
        SendMessageW(link, WM_SETFONT, (WPARAM)g_aboutLinkFont, TRUE);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)w;
        HWND c = (HWND)l;
        if (GetDlgCtrlID(c) == IDC_ABOUT_LINK)
            SetTextColor(dc, RGB(0, 90, 230));
        else
            SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
        SetBkMode(dc, TRANSPARENT);
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    }
    case WM_COMMAND:
        if (LOWORD(w) == IDC_ABOUT_OK) { DestroyWindow(h); return 0; }
        break;
    case WM_LBUTTONUP: {
        POINT pt = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        HWND c = ChildWindowFromPoint(h, pt);
        if (c && GetDlgCtrlID(c) == IDC_ABOUT_LINK) {
            ShellExecuteW(nullptr, L"open", REPO_URL, nullptr, nullptr, SW_SHOWNORMAL);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE || w == VK_RETURN) { DestroyWindow(h); return 0; }
        break;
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
    if (g_aboutHwnd && IsWindow(g_aboutHwnd)) {
        SetForegroundWindow(g_aboutHwnd); return;
    }
    WNDCLASSW wc = {};
    wc.lpfnWndProc = AboutProc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = ABOUT_CLASS;
    RegisterClassW(&wc);
    int cw = S(360), chh = S(256);
    RECT wr = { 0, 0, cw, chh };
    AdjustWindowRectEx(&wr, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    int w = wr.right - wr.left, h = wr.bottom - wr.top;
    HWND dlg = CreateWindowExW(L->rtl ? WS_EX_LAYOUTRTL | WS_EX_RTLREADING | WS_EX_DLGMODALFRAME : WS_EX_DLGMODALFRAME,
                 ABOUT_CLASS, TR(menu_about), WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                 CW_USEDEFAULT, CW_USEDEFAULT, w, h, parent, nullptr, g_hInst, nullptr);
    g_aboutHwnd = dlg;
    CenterWindow(dlg, parent);
    ShowWindow(dlg, SW_SHOW);
    UpdateWindow(dlg);
}

/* ---------- 主界面 ---------- */
static HWND makeControl(const wchar_t* cls, const wchar_t* text, DWORD style,
                        int x, int y, int w, int h, HWND parent, int id)
{
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             S(x), S(y), S(w), S(h), parent, (HMENU)(INT_PTR)id, g_hInst, nullptr);
    if (c) SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    return c;
}

static void relayout()
{
    if (!g_hwnd) return;
    RECT rc; GetClientRect(g_hwnd, &rc);
    int cw = rc.right;
    const int pad = 12;

    auto btnW = [](const wchar_t* t) -> int { return S(textWidth(t) + 20); };

    // 顶行：标签 + 输入框 + 两个按钮（按钮按实测宽度，靠右对齐）
    int wRestore = btnW(TR(btn_restore_input));
    int wHide = btnW(TR(btn_hide_input));
    int yTop = S(10), hTop = S(26);
    int xRestore = cw - S(pad) - wRestore;
    int xHide = xRestore - S(6) - wHide;
    int labelW = S(textWidth(TR(input_label)) + 6);
    HWND hLbl = GetDlgItem(g_hwnd, ID_LBL_INPUT);
    if (hLbl) SetWindowPos(hLbl, nullptr, S(pad), S(12), labelW, S(20), SWP_NOZORDER);
    int editX = S(pad) + labelW + S(6);
    int editW = xHide - editX - S(6);
    if (editW < S(120)) editW = S(120);
    if (g_hEdit) SetWindowPos(g_hEdit, nullptr, editX, yTop, editW, hTop, SWP_NOZORDER);
    HWND hHide = GetDlgItem(g_hwnd, ID_HIDE_INPUT);
    HWND hRest = GetDlgItem(g_hwnd, ID_RESTORE_IN);
    if (hHide) SetWindowPos(hHide, nullptr, xHide, yTop - S(1), wHide, hTop, SWP_NOZORDER);
    if (hRest) SetWindowPos(hRest, nullptr, xRestore, yTop - S(1), wRestore, hTop, SWP_NOZORDER);

    // 列表宽度随客户区伸展
    if (g_hList) SetWindowPos(g_hList, nullptr, S(pad), S(42), cw - S(pad * 2), S(300), SWP_NOZORDER);

    // 底行：4 个按钮按实测宽度 + 复选框占剩余
    int yBot = S(350), hBot = S(26);
    struct BI { int id; const wchar_t* txt; } bs[] = {
        { ID_BTN_REFRESH, TR(btn_refresh) }, { ID_BTN_HIDESEL, TR(btn_hide_sel) },
        { ID_BTN_RESTSEL, TR(btn_restore_sel) }, { ID_BTN_RESTALL, TR(btn_restore_all) },
    };
    int x = S(pad);
    for (auto& b : bs) {
        int w = btnW(b.txt);
        HWND h = GetDlgItem(g_hwnd, b.id);
        if (h) SetWindowPos(h, nullptr, x, yBot, w, hBot, SWP_NOZORDER);
        x += w + S(6);
    }
    HWND hChk = GetDlgItem(g_hwnd, ID_CHK_KEEP);
    if (hChk) SetWindowPos(hChk, nullptr, x + S(4), yBot + S(2), cw - x - S(pad) - S(4), hBot, SWP_NOZORDER);

    if (g_hStatus) SetWindowPos(g_hStatus, nullptr, S(pad), S(384), cw - S(pad * 2), S(22), SWP_NOZORDER);
}

static void setColumns()
{
    if (!g_hList) return;
    // 删除旧列（语言切换时重建）
    HWND hdr = ListView_GetHeader(g_hList);
    int colCount = hdr ? Header_GetItemCount(hdr) : 0;
    for (int i = colCount - 1; i >= 0; --i)
        ListView_DeleteColumn(g_hList, i);
    LVCOLUMNW col = {};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    const wchar_t* names[] = { L"PID", TR(col_proc), TR(col_title), TR(col_status) };
    int widths[] = { 62, 130, 290, 86 };
    for (int i = 0; i < 4; ++i) {
        col.pszText = const_cast<wchar_t*>(names[i]);
        col.cx = S(widths[i]);
        col.iSubItem = i;
        ListView_InsertColumn(g_hList, i, &col);
    }
}

static void clearList()
{
    if (g_hList) ListView_DeleteAllItems(g_hList);
}

static void updateStatus();

static void loadList()
{
    if (!g_hList) return;
    clearList();
    std::vector<WinInfo> v = enumerateWindows();
    for (size_t i = 0; i < v.size(); ++i) {
        LVITEMW it = {};
        it.mask = LVIF_TEXT | LVIF_PARAM;
        it.iItem = (int)i;
        it.iSubItem = 0;
        it.lParam = (LPARAM)v[i].hwnd;
        std::wstring pid = Fmt(L"%lu", v[i].pid);
        it.pszText = const_cast<wchar_t*>(pid.c_str());
        int idx = ListView_InsertItem(g_hList, &it);
        if (idx < 0) continue;
        ListView_SetItemText(g_hList, idx, 1, const_cast<wchar_t*>(v[i].proc.c_str()));
        ListView_SetItemText(g_hList, idx, 2, const_cast<wchar_t*>(v[i].title.c_str()));
        ListView_SetItemText(g_hList, idx, 3,
            const_cast<wchar_t*>(v[i].hidden ? TR(st_hidden) : TR(st_normal)));
    }
    updateStatus();
}

static void updateStatus()
{
    if (!g_hStatus) return;
    int total = g_hList ? ListView_GetItemCount(g_hList) : 0;
    int nh = 0;
    for (HWND h : g_hidden) if (IsWindow(h)) ++nh;
    SetWindowTextW(g_hStatus, Fmt(TR(statusbar), total, nh).c_str());
}

static std::vector<HWND> selectedWindows()
{
    std::vector<HWND> out;
    if (!g_hList) return out;
    int n = ListView_GetItemCount(g_hList);
    for (int i = 0; i < n; ++i) {
        if (!(ListView_GetItemState(g_hList, i, LVIS_SELECTED) & LVIS_SELECTED)) continue;
        LVITEMW it = {};
        it.mask = LVIF_PARAM;
        it.iItem = i; it.iSubItem = 0;
        ListView_GetItem(g_hList, &it);
        if (it.lParam) out.push_back((HWND)it.lParam);
    }
    return out;
}

static void hideByInput()
{
    wchar_t buf[1024] = {};
    GetWindowTextW(g_hEdit, buf, 1024);
    std::wstring key(buf);
    if (key.empty()) {
        MessageBoxW(g_hwnd, TR(msg_input_hint), TR(msg_tip), MB_OK | MB_ICONINFORMATION);
        return;
    }
    int mode = -1;
    if (isdigit(key[0])) mode = 0;
    else if (key.size() > 4 && _wcsicmp(key.c_str() + key.size() - 4, L".exe") == 0) mode = 1;
    else mode = 2;

    bool found = false;
    int count = 0;
    for (const WinInfo& wi : enumerateWindows()) {
        if (!matchTarget(wi, key, mode)) continue;
        hideWindow(wi.hwnd);
        found = true; ++count;
    }
    if (found) {
        MessageBoxW(g_hwnd, Fmt(TR(msg_hidden_n), count).c_str(), TR(msg_tip), MB_OK | MB_ICONINFORMATION);
        loadList();
    } else {
        MessageBoxW(g_hwnd, TR(msg_no_match), TR(msg_tip), MB_OK | MB_ICONINFORMATION);
    }
}

static void restoreByInput()
{
    wchar_t buf[1024] = {};
    GetWindowTextW(g_hEdit, buf, 1024);
    std::wstring key(buf);
    if (key.empty()) {
        MessageBoxW(g_hwnd, TR(msg_input_hint), TR(msg_tip), MB_OK | MB_ICONINFORMATION);
        return;
    }
    int mode = -1;
    if (isdigit(key[0])) mode = 0;
    else if (key.size() > 4 && _wcsicmp(key.c_str() + key.size() - 4, L".exe") == 0) mode = 1;
    else mode = 2;
    bool found = false;
    for (const WinInfo& wi : enumerateWindows()) {
        if (!matchTarget(wi, key, mode)) continue;
        if (wi.hidden) { restoreWindow(wi.hwnd); found = true; }
    }
    for (HWND h : g_hidden) {
        if (!IsWindow(h)) { removeHidden(h); found = true; }
    }
    if (found) loadList();
    else MessageBoxW(g_hwnd, TR(msg_no_restore), TR(msg_tip), MB_OK | MB_ICONINFORMATION);
}

static void setLanguage(int idx)
{
    if (idx < 0) {
        // 跟随系统
        int detected = detectSystemLocale();
        if (detected < 0) detected = 0;
        saveLangPref(L"");
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_LANG, 0, KEY_SET_VALUE, &key) == ERROR_SUCCESS) {
            RegDeleteValueW(key, L"Language");
            RegCloseKey(key);
        }
        idx = detected;
    } else {
        saveLangPref(g_locales[idx].tag);
    }
    g_langIdx = idx;
    L = &g_locales[idx];
    // 字体切换：先创建新字体并重新绑定到所有控件，最后才删除旧字体。
    // 旧实现先 DeleteObject 旧 g_font，控件仍持有已失效的旧句柄，
    // 绘制时退回系统字体导致阿拉伯文/中文等显示成方块（豆腐块）。
    HFONT oldFont = g_font;
    g_font = makeFont(L->font, 9);
    if (g_hwnd) {
        EnumChildWindows(g_hwnd, [](HWND c, LPARAM) -> BOOL {
            SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
            return TRUE;
        }, 0);
        // 列表列头与菜单使用系统字体，同样需要跟随语言字体重绘
        if (g_hList) {
            HWND hdr = ListView_GetHeader(g_hList);
            if (hdr) SendMessageW(hdr, WM_SETFONT, (WPARAM)g_font, TRUE);
        }
    }
    if (oldFont) DeleteObject(oldFont);

    if (g_hwnd) {
        // 更新 RTL 样式（运行时切换 ar-SA 需要）
        LONG_PTR ex = GetWindowLongPtrW(g_hwnd, GWL_EXSTYLE);
        DWORD rtlBits = WS_EX_LAYOUTRTL | WS_EX_RTLREADING;
        if (L->rtl) ex |= rtlBits; else ex &= ~rtlBits;
        SetWindowLongPtrW(g_hwnd, GWL_EXSTYLE, ex);
        SetWindowTextW(g_hwnd, Fmt(L"%s %s", TR(title), APP_VER).c_str());
        // 更新菜单栏
        buildMenuBar(g_hwnd);
        // 重建控件文本
        if (g_hEdit) SetWindowTextW(g_hEdit, L"");
        // 按钮/标签在 WM_CREATE 里按 id 创建，这里逐一更新
        struct Map { int id; const wchar_t* txt; } m[] = {
            { ID_LBL_INPUT, TR(input_label) },
            { ID_HIDE_INPUT, TR(btn_hide_input) },
            { ID_RESTORE_IN, TR(btn_restore_input) },
            { ID_BTN_REFRESH, TR(btn_refresh) },
            { ID_BTN_HIDESEL, TR(btn_hide_sel) },
            { ID_BTN_RESTSEL, TR(btn_restore_sel) },
            { ID_BTN_RESTALL, TR(btn_restore_all) },
            { ID_CHK_KEEP, TR(chk_keep) },
        };
        for (auto& e : m) {
            HWND c = GetDlgItem(g_hwnd, e.id);
            if (c) SetWindowTextW(c, e.txt);
        }
        // 列表列头（setColumns 内部会先删除旧列）
        clearList();
        setColumns();
        relayout();
        loadList();
        updateTrayTip();
        InvalidateRect(g_hwnd, nullptr, TRUE);
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    switch (msg) {
    case WM_CREATE: {
        g_hwnd = hwnd;
        g_font = makeFont(L->font, 9);
        int cw = 610, ch = 430;
        // 第一行：标签 + 输入框 + 两个按钮
        makeControl(L"STATIC", TR(input_label), SS_LEFT, 12, 12, 190, 20, hwnd, ID_LBL_INPUT);
        g_hEdit = makeControl(L"EDIT", L"", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
                              200, 10, 210, 24, hwnd, ID_EDIT);
        makeControl(L"BUTTON", TR(btn_hide_input), BS_PUSHBUTTON | WS_TABSTOP,
                    416, 9, 88, 26, hwnd, ID_HIDE_INPUT);
        makeControl(L"BUTTON", TR(btn_restore_input), BS_PUSHBUTTON | WS_TABSTOP,
                    508, 9, 88, 26, hwnd, ID_RESTORE_IN);
        // 列表
        g_hList = makeControl(WC_LISTVIEWW, L"", WS_BORDER | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                              12, 42, 584, 300, hwnd, ID_LIST);
        ListView_SetExtendedListViewStyle(g_hList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_GRIDLINES);
        setColumns();
        // 底部按钮行
        makeControl(L"BUTTON", TR(btn_refresh), BS_PUSHBUTTON | WS_TABSTOP,
                    12, 350, 90, 26, hwnd, ID_BTN_REFRESH);
        makeControl(L"BUTTON", TR(btn_hide_sel), BS_PUSHBUTTON | WS_TABSTOP,
                    108, 350, 90, 26, hwnd, ID_BTN_HIDESEL);
        makeControl(L"BUTTON", TR(btn_restore_sel), BS_PUSHBUTTON | WS_TABSTOP,
                    204, 350, 90, 26, hwnd, ID_BTN_RESTSEL);
        makeControl(L"BUTTON", TR(btn_restore_all), BS_PUSHBUTTON | WS_TABSTOP,
                    300, 350, 90, 26, hwnd, ID_BTN_RESTALL);
        makeControl(L"BUTTON", TR(chk_keep), BS_AUTOCHECKBOX | WS_TABSTOP,
                    400, 352, 196, 22, hwnd, ID_CHK_KEEP);
        // 状态栏
        g_hStatus = makeControl(L"STATIC", L"", SS_LEFT, 12, 384, 584, 22, hwnd, ID_ST_STATUS);
        buildMenuBar(hwnd);
        addTray(hwnd);
        relayout();
        loadList();
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(w);
        if (id >= ID_LANG_BASE && id < ID_LANG_BASE + g_localeCount) {
            setLanguage(id - ID_LANG_BASE);
            return 0;
        }
        if (id == ID_LANG_AUTO) { setLanguage(-1); return 0; }
        if (id == ID_ABOUT) { ShowAbout(hwnd); return 0; }
        switch (id) {
        case ID_HIDE_INPUT: hideByInput(); return 0;
        case ID_RESTORE_IN: restoreByInput(); return 0;
        case ID_BTN_REFRESH: loadList(); return 0;
        case ID_BTN_HIDESEL: {
            auto sel = selectedWindows();
            for (HWND h : sel) hideWindow(h);
            if (!sel.empty()) loadList();
            return 0;
        }
        case ID_BTN_RESTSEL: {
            auto sel = selectedWindows();
            for (HWND h : sel) restoreWindow(h);
            if (!sel.empty()) loadList();
            return 0;
        }
        case ID_BTN_RESTALL:
            restoreAll();
            MessageBoxW(hwnd, TR(msg_restored_all), TR(msg_tip), MB_OK | MB_ICONINFORMATION);
            loadList();
            return 0;
        case ID_CHK_KEEP:
            g_keepMode = IsDlgButtonChecked(hwnd, ID_CHK_KEEP) == BST_CHECKED;
            if (g_keepMode) SetTimer(hwnd, 1, 2000, nullptr);
            else KillTimer(hwnd, 1);
            return 0;
        }
        return 0;
    }
    case WM_TIMER:
        if (w == 1) {
            for (HWND h : g_hidden) if (IsWindow(h)) hideWindow(h);
        }
        return 0;
    case WM_TRAY:
        if (LOWORD(l) == WM_RBUTTONUP || LOWORD(l) == WM_LBUTTONUP)
            showTrayMenu(hwnd);
        return 0;
    case WM_RELOAD:
        loadList();
        return 0;
    case WM_SIZE:
        // 固定布局，语言切换时由 relayout 重新按文本宽度排布
        return 0;
    case WM_NOTIFY: {
        NMHDR* nm = (NMHDR*)l;
        if (nm->idFrom == ID_LIST && nm->code == NM_DBLCLK) {
            auto sel = selectedWindows();
            for (HWND h : sel) {
                if (isHidden(h)) restoreWindow(h); else hideWindow(h);
            }
            loadList();
        }
        return 0;
    }
    case WM_CLOSE:
        removeTray();
        if (g_keepMode) KillTimer(hwnd, 1);
        if (g_exitRestore) restoreAll();
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        removeTray();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

/* ---------- 命令行模式 ---------- */
static int runCli(int argc, wchar_t** argv)
{
    std::wstring action;          // hide / restore / list / help
    int mode = -1;                // 0=pid 1=name 2=title
    std::wstring key;
    bool keep = false;
    bool all = false;

    for (int i = 1; i < argc; ++i) {
        std::wstring a(argv[i]);
        if (a == L"--gui" || a == L"-g") { action = L"gui"; }
        else if (a == L"--list") { action = L"list"; }
        else if (a == L"--hide") { action = L"hide"; }
        else if (a == L"--restore") { action = L"restore"; }
        else if (a == L"--help" || a == L"-h" || a == L"/?") { action = L"help"; }
        else if (a == L"--keep") { keep = true; }
        else if (a == L"--all") { all = true; }
        else if (a == L"--pid") { mode = 0; if (i + 1 < argc) key = argv[++i]; }
        else if (a == L"--name") { mode = 1; if (i + 1 < argc) key = argv[++i]; }
        else if (a == L"--title") { mode = 2; if (i + 1 < argc) key = argv[++i]; }
        else if (a.rfind(L"--lang=", 0) == 0) { /* 已在 main 处理 */ }
        else if (a == L"--list-langs") { /* 已在 main 处理 */ }
        else {
            ensureConsole();
            emit(Fmt(TR(unknown_arg), a.c_str()) + L"\n");
        }
    }

    if (action == L"help" || action.empty()) {
        if (action.empty()) return 2;   // 无参数 → GUI
        printHelp();
        return 0;
    }
    if (action == L"gui") return 2;
    if (action == L"list") { consoleList(); return 0; }

    if (action == L"hide") {
        if (mode < 0 || key.empty()) { printHelp(); return 1; }
        int count = 0;
        for (const WinInfo& wi : enumerateWindows()) {
            if (!matchTarget(wi, key, mode)) continue;
            hideWindow(wi.hwnd);
            ++count;
        }
        ensureConsole();
        emit(Fmt(TR(msg_hidden_n), count) + L"\n");
        if (keep && !g_hidden.empty()) return 3;   // 进入驻留 GUI（托盘）
        return 0;
    }
    if (action == L"restore") {
        if (all) {
            // 扫描当前所有带 TOOLWINDOW 位的顶层窗口并恢复（跨进程有效）
            int n = 0;
            for (const WinInfo& wi : enumerateWindows())
                if (wi.hidden) { restoreWindow(wi.hwnd); ++n; }
            ensureConsole();
            emit(Fmt(L"%s\n", TR(msg_restored_all)));
            (void)n;
            return 0;
        }
        if (mode < 0 || key.empty()) { printHelp(); return 1; }
        int count = 0;
        unsigned long firstPid = 0;
        for (const WinInfo& wi : enumerateWindows()) {
            if (!matchTarget(wi, key, mode)) continue;
            if (wi.hidden) { restoreWindow(wi.hwnd); ++count; firstPid = wi.pid; }
        }
        ensureConsole();
        if (count > 0) emit(Fmt(TR(msg_restored_pid), firstPid) + L"\n");
        else emit(Fmt(L"%s\n", TR(msg_no_restore)));
        return 0;
    }
    return 0;
}

/* ---------- 入口 ---------- */
int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int)
{
    g_hInst = hInst;
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    // 解析 --lang 与 --list-langs（早于 initLanguage）
    for (int i = 1; i < argc; ++i) {
        std::wstring a(argv[i]);
        if (a.rfind(L"--lang=", 0) == 0) g_langArg = a.substr(7);
        else if (a == L"--lang" && i + 1 < argc) g_langArg = argv[++i];
    }
    initLanguage();

    for (int i = 1; i < argc; ++i) {
        if (std::wstring(argv[i]) == L"--list-langs") { printLangs(); return 0; }
    }

    int r = runCli(argc, argv);
    if (r == 0) return 0;   // CLI 命令已完成

    // GUI 模式（无参数、--gui、或 --hide ... --keep 驻留）
    g_guiMode = true;
    if (r == 3) g_keepMode = true;

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCE(1), IMAGE_ICON, S(32), S(32), LR_DEFAULTCOLOR);
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = CLASS_NAME;
    if (!RegisterClassW(&wc)) {
        MessageBoxW(nullptr, TR(err_main), TR(msg_tip), MB_OK | MB_ICONERROR);
        return 1;
    }

    // DPI
    HMODULE ud = LoadLibraryW(L"user32.dll");
    if (ud) {
        using PFN = BOOL(WINAPI*)(int);
        auto setDpi = (PFN)GetProcAddress(ud, "SetProcessDpiAwarenessContext");
        if (setDpi) setDpi(-4); // PerMonitorV2
        FreeLibrary(ud);
    }
    HDC dc = GetDC(nullptr);
    g_dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(nullptr, dc);
    if (g_dpi < 96) g_dpi = 96;

    HWND hwnd = CreateWindowExW(L->rtl ? WS_EX_LAYOUTRTL | WS_EX_RTLREADING : 0,
                 CLASS_NAME, Fmt(L"%s %s", TR(title), APP_VER).c_str(),
                 WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, S(700), S(500),
                 nullptr, nullptr, hInst, nullptr);
    if (!hwnd) {
        MessageBoxW(nullptr, TR(err_main), TR(msg_tip), MB_OK | MB_ICONERROR);
        return 1;
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CoUninitialize();
    return 0;
}
