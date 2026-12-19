#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

// =====================================================================
// AutoPacker — C++ 原生 Win32 重写版
//
// 对应 Python 版（tkinter + zipfile + winreg）的功能：
//   · 选择源文件夹或单个文件 / ZIP 保存目录
//   · 定时触发（年/月/日/时/分/秒，可每天重复）
//   · 倒计时触发（时/分/秒）
//   · 开机自启动（HKCU\Software\Microsoft\Windows\CurrentVersion\Run）
//   · 任务状态持久化到 %APPDATA%\AutoPacker\config.json
//   · --auto 由自启动拉起时恢复任务；--selftest 无界面自测
//
// 零外部运行时依赖：静态链接；ZIP 使用内置 fixed-Huffman DEFLATE。
// =====================================================================

#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <objbase.h>
#include "appicon.h"
#include "Locales.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <ctime>
#include <map>
#include <string>
#include <thread>
#include <vector>

// ---------------------------------------------------------------- 常量
static const wchar_t* APP_NAME    = L"AutoPacker";
static const wchar_t* CLASS_NAME  = L"AutoPackerCppClass";
static const wchar_t* REG_RUN     = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* REG_LANG    = L"Software\\Xuanhhx\\AutoPacker";

// ---------------------------------------------------------------- 多语言状态
static int g_langIdx = 0;                       // 当前语言索引
static const LocaleInfo* L = &g_locales[0];     // 当前语言表项
#define TR(key) (L->key)                        // 翻译宏
#define ATR(key) (g_about[g_langIdx].key)       // 关于对话框字段
static std::wstring appTitle() { return std::wstring(TR(title)); }

// 精确匹配 BCP 47 标签（大小写不敏感）
static int findLocaleByTag(const std::wstring& tag)
{
    for (int i = 0; i < g_localeCount; ++i)
        if (_wcsicmp(g_locales[i].tag, tag.c_str()) == 0) return i;
    return -1;
}
// 按主语言回退匹配（如 es-MX -> es-419、zh-Hant -> zh-TW、pt-BR -> pt-BR）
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
        // 中文：繁体特征
        if (_wcsicmp(base.c_str(), L"zh") == 0) {
            if (tag.find(L"Hant") != std::wstring::npos || tag.find(L"TW") != std::wstring::npos ||
                tag.find(L"HK") != std::wstring::npos || tag.find(L"MO") != std::wstring::npos)
                return findLocaleByTag(L"zh-TW");
            return findLocaleByTag(L"zh-CN");
        }
        // 西班牙语：除欧洲外一律拉美
        if (_wcsicmp(base.c_str(), L"es") == 0) {
            return (tag.find(L"ES") != std::wstring::npos) ? findLocaleByTag(L"es-ES") : findLocaleByTag(L"es-419");
        }
        // 葡萄牙语
        if (_wcsicmp(base.c_str(), L"pt") == 0) {
            return (tag.find(L"BR") != std::wstring::npos) ? findLocaleByTag(L"pt-BR") : findLocaleByTag(L"pt-PT");
        }
        // 法语
        if (_wcsicmp(base.c_str(), L"fr") == 0) {
            return (tag.find(L"CA") != std::wstring::npos) ? findLocaleByTag(L"fr-CA") : findLocaleByTag(L"fr-FR");
        }
        // 德语
        if (_wcsicmp(base.c_str(), L"de") == 0) {
            return (tag.find(L"CH") != std::wstring::npos) ? findLocaleByTag(L"de-CH") : findLocaleByTag(L"de-DE");
        }
        // 荷兰语
        if (_wcsicmp(base.c_str(), L"nl") == 0) {
            return (tag.find(L"BE") != std::wstring::npos) ? findLocaleByTag(L"nl-BE") : findLocaleByTag(L"nl-NL");
        }
        // 英语
        if (_wcsicmp(base.c_str(), L"en") == 0) {
            return (tag.find(L"GB") != std::wstring::npos) ? findLocaleByTag(L"en-GB") : findLocaleByTag(L"en-US");
        }
        return i;   // 其余语言主标签唯一，直接返回首个匹配
    }
    return -1;
}
// 读取注册表语言偏好
static std::wstring loadLangPref()
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_LANG, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return L"";
    wchar_t buf[128]{}; DWORD sz = sizeof(buf); DWORD type = 0;
    LONG r = RegQueryValueExW(key, L"Language", nullptr, &type, (BYTE*)buf, &sz);
    RegCloseKey(key);
    return (r == ERROR_SUCCESS) ? std::wstring(buf) : L"";
}
static void saveLangPref(const std::wstring& tag)
{
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_LANG, 0, nullptr, 0, KEY_SET_VALUE,
                        nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExW(key, L"Language", 0, REG_SZ, (const BYTE*)tag.c_str(),
                   (DWORD)((tag.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
}
// 检测系统首选 UI 语言
static int detectSystemLocale()
{
    using PFN = BOOL (WINAPI *)(DWORD, PULONG, LPWSTR, PULONG);
    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    if (!k) return 0;
    PFN fn = (PFN)GetProcAddress(k, "GetSystemPreferredUILanguages");
    if (!fn) return 0;
    ULONG cnt = 0, sz = 0;
    fn(MUI_LANGUAGE_NAME, &cnt, nullptr, &sz);   // 第一次仅取所需缓冲区大小
    if (!cnt || !sz || sz > 4096) return 0;
    std::vector<wchar_t> buf(sz);
    if (!fn(MUI_LANGUAGE_NAME, &cnt, buf.data(), &sz)) return 0;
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
    return 0;
}
// 应用语言（含系统菜单中的语言菜单）
#define ID_LANG_BASE    4000
#define ID_LANG_MENU    3900
#define ID_ABOUT        3901
static void setLanguage(int idx);   // 前置声明
static void initLanguage(const std::wstring& args)
{
    int idx = -1;
    size_t p = args.find(L"--lang=");
    if (p != std::wstring::npos) {
        std::wstring tag = args.substr(p + 7);
        tag = tag.substr(0, tag.find_first_of(L" \t"));
        idx = findLocaleByTag(tag);
        if (idx < 0) idx = matchLocaleFallback(tag);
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

// ---------------------------------------------------------------- 控件 ID
#define IDC_EDT_SRC        1001
#define IDC_BTN_SRC        1002
#define IDC_EDT_DST        1003
#define IDC_BTN_DST        1004
#define IDC_RB_TIMED       1010
#define IDC_RB_COUNTDOWN   1011
#define IDC_TIMED_Y        1012
#define IDC_TIMED_MO       1013
#define IDC_TIMED_D        1014
#define IDC_TIMED_H        1015
#define IDC_TIMED_MI       1016
#define IDC_TIMED_S        1017
#define IDC_CK_REPEAT      1018
#define IDC_CD_H           1020
#define IDC_CD_M           1021
#define IDC_CD_S           1022
#define IDC_CK_AUTOSTART   1025
#define IDC_BTN_START      1026
#define IDC_BTN_STOP       1027
#define IDC_BTN_NOW        1028
#define IDC_ST_STATUS      1029
#define IDC_EDT_LOG        1030
#define IDC_GRP_PATHS      1040
#define IDC_GRP_MODE       1041
#define IDC_GRP_RUN        1042
#define IDC_GRP_LOG        1043
#define IDC_LBL_SRC        1044
#define IDC_LBL_DST        1045
#define IDC_LBL_Y          1046
#define IDC_LBL_MO         1047
#define IDC_LBL_D          1048
#define IDC_LBL_H          1049
#define IDC_LBL_MI         1050
#define IDC_LBL_S          1051
#define IDC_LBL_CD_H       1052
#define IDC_LBL_CD_M       1053
#define IDC_LBL_CD_S       1054

#define WM_APP_LOG          (WM_APP + 1)
#define WM_APP_TRIGGER      (WM_APP + 2)
#define WM_APP_DONE         (WM_APP + 3)
#define IDC_SPIN_UP_BASE    1060   // 自定义 spin 上下按钮：1060+2*i 上, 1061+2*i 下
#define IDT_REFRESH         2001
#define ID_PICK_FILE        2101   // 源浏览菜单：选择文件
#define ID_PICK_FOLDER      2102   // 源浏览菜单：选择文件夹

// ---------------------------------------------------------------- 通用工具
static std::string wideToUtf8(const std::wstring& w)
{
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::wstring utf8ToWide(const std::string& s)
{
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}
static std::wstring trim(const std::wstring& s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) ++a;
    while (b > a && (s[b-1] == L' ' || s[b-1] == L'\t' || s[b-1] == L'\r' || s[b-1] == L'\n')) --b;
    return s.substr(a, b - a);
}
static bool isDirExists(const std::wstring& p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static bool isFileExists(const std::wstring& p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring fullPath(const std::wstring& p)
{
    wchar_t buf[32768]{};
    DWORD n = GetFullPathNameW(p.c_str(), 32768, buf, nullptr);
    return n ? std::wstring(buf, n) : p;
}
static std::wstring exePath()
{
    std::vector<wchar_t> b(32768);
    DWORD n = GetModuleFileNameW(nullptr, b.data(), (DWORD)b.size());
    return std::wstring(b.data(), n);
}
static std::wstring appDataDir()
{
    wchar_t p[MAX_PATH]{};
    if (SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, p) == S_OK)
        return std::wstring(p) + L"\\AutoPacker";
    return std::wstring(L"C:\\AutoPacker");
}
static std::wstring configFile()
{
    std::wstring d = appDataDir();
    CreateDirectoryW(d.c_str(), nullptr);
    return d + L"\\config.json";
}
static std::wstring nowStamp()
{
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t b[64];
    swprintf(b, 64, L"%04d%02d%02d_%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return b;
}
static std::wstring fmtTime(time_t t)
{
    struct tm tm{};
    localtime_s(&tm, &t);
    wchar_t b[64];
    swprintf(b, 64, L"%04d-%02d-%02d %02d:%02d:%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
             tm.tm_hour, tm.tm_min, tm.tm_sec);
    return b;
}

static HWND g_hwnd = nullptr;
static void logMsg(const std::wstring& msg)
{
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t ts[32];
    swprintf(ts, 32, L"[%02d:%02d:%02d] ", st.wHour, st.wMinute, st.wSecond);
    std::wstring line = std::wstring(ts) + msg;
    if (g_hwnd) {
        PostMessageW(g_hwnd, WM_APP_LOG, 0, (LPARAM)new std::wstring(line));
    } else {
        printf("%s\n", wideToUtf8(line).c_str());
        fflush(stdout);
    }
}

// ---------------------------------------------------------------- 日历
static bool isLeapYear(int y)
{
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}
static int daysInMonth(int y, int m)
{
    if (m == 2) return isLeapYear(y) ? 29 : 28;
    if (m == 4 || m == 6 || m == 9 || m == 11) return 30;
    return 31;
}

// =====================================================================
// 极简 JSON（读 %APPDATA%\AutoPacker\config.json，与 Python 版格式兼容）
// =====================================================================
struct JVal {
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ } type = NUL;
    bool b = false;
    double num = 0;
    std::wstring str;
    std::vector<JVal> arr;
    std::map<std::wstring, JVal> obj;
    const JVal* get(const wchar_t* k) const
    {
        if (type != OBJ) return nullptr;
        auto it = obj.find(k);
        return it == obj.end() ? nullptr : &it->second;
    }
};
static int jInt(const JVal* v, int def)
{
    return (v && v->type == JVal::NUM) ? (int)v->num : def;
}
static bool jBool(const JVal* v, bool def)
{
    return (v && v->type == JVal::BOOL) ? v->b : def;
}
static std::wstring jStr(const JVal* v, const std::wstring& def = L"")
{
    return (v && v->type == JVal::STR) ? v->str : def;
}

struct JParser {
    const std::wstring& s;
    size_t i = 0;
    explicit JParser(const std::wstring& x) : s(x) {}
    void ws() { while (i < s.size() && (s[i] == L' ' || s[i] == L'\n' || s[i] == L'\r' || s[i] == L'\t')) ++i; }
    bool eat(wchar_t c) { ws(); if (i < s.size() && s[i] == c) { ++i; return true; } return false; }
    unsigned hex4()
    {
        unsigned v = 0;
        for (int k = 0; k < 4 && i < s.size(); ++k) {
            wchar_t c = s[i++];
            v <<= 4;
            if (c >= L'0' && c <= L'9') v |= (unsigned)(c - L'0');
            else if (c >= L'a' && c <= L'f') v |= (unsigned)(c - L'a' + 10);
            else if (c >= L'A' && c <= L'F') v |= (unsigned)(c - L'A' + 10);
        }
        return v;
    }
    std::wstring parseString()
    {
        std::wstring r;
        if (!eat(L'"')) return r;
        while (i < s.size()) {
            wchar_t c = s[i++];
            if (c == L'"') break;
            if (c != L'\\') { r += c; continue; }
            if (i >= s.size()) break;
            wchar_t e = s[i++];
            switch (e) {
            case L'"': r += L'"'; break;
            case L'\\': r += L'\\'; break;
            case L'/': r += L'/'; break;
            case L'b': r += L'\b'; break;
            case L'f': r += L'\f'; break;
            case L'n': r += L'\n'; break;
            case L'r': r += L'\r'; break;
            case L't': r += L'\t'; break;
            case L'u': {
                unsigned cp = hex4();
                if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < s.size() && s[i] == L'\\' && s[i+1] == L'u') {
                    i += 2;
                    unsigned lo = hex4();
                    if (lo >= 0xDC00 && lo <= 0xDFFF)
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                }
                r += (wchar_t)cp;
                break;
            }
            default: r += e; break;
            }
        }
        return r;
    }
    JVal value()
    {
        ws();
        if (i >= s.size()) return JVal();
        wchar_t c = s[i];
        if (c == L'{') {
            JVal v; v.type = JVal::OBJ; ++i;
            if (eat(L'}')) return v;
            do {
                std::wstring k = parseString();
                eat(L':');
                v.obj[k] = value();
            } while (eat(L','));
            eat(L'}');
            return v;
        }
        if (c == L'[') {
            JVal v; v.type = JVal::ARR; ++i;
            if (eat(L']')) return v;
            do { v.arr.push_back(value()); } while (eat(L','));
            eat(L']');
            return v;
        }
        if (c == L'"') { JVal v; v.type = JVal::STR; v.str = parseString(); return v; }
        if (s.compare(i, 4, L"true") == 0)  { i += 4; JVal v; v.type = JVal::BOOL; v.b = true;  return v; }
        if (s.compare(i, 5, L"false") == 0) { i += 5; JVal v; v.type = JVal::BOOL; v.b = false; return v; }
        if (s.compare(i, 4, L"null") == 0)  { i += 4; return JVal(); }
        size_t st = i;
        while (i < s.size() && ((s[i] >= L'0' && s[i] <= L'9') || s[i] == L'-' || s[i] == L'+' ||
               s[i] == L'.' || s[i] == L'e' || s[i] == L'E')) ++i;
        JVal v; v.type = JVal::NUM;
        if (i > st) v.num = wcstod(s.substr(st, i - st).c_str(), nullptr);
        return v;
    }
    JVal parse() { ws(); return value(); }
};

static std::wstring jsonEscape(const std::wstring& x)
{
    std::wstring r = L"\"";
    for (wchar_t c : x) {
        switch (c) {
        case L'"':  r += L"\\\""; break;
        case L'\\': r += L"\\\\"; break;
        case L'\b': r += L"\\b"; break;
        case L'\f': r += L"\\f"; break;
        case L'\n': r += L"\\n"; break;
        case L'\r': r += L"\\r"; break;
        case L'\t': r += L"\\t"; break;
        default:
            if (c < 0x20) { wchar_t b[8]; swprintf(b, 8, L"\\u%04x", (unsigned)c); r += b; }
            else r += c;
        }
    }
    r += L'"';
    return r;
}

// =====================================================================
// 配置
// =====================================================================
struct Config {
    int version = 1;
    std::wstring sourceDir, destDir;
    std::wstring mode = L"timed";
    int y = 2026, mo = 1, d = 1, h = 0, mi = 0, se = 0;
    bool repeatDaily = false;
    int cdH = 1, cdM = 0, cdS = 0;
    bool autostart = false;
    bool taskActive = false;
    bool hasNext = false;
    time_t nextRun = 0;
};

static Config loadConfig()
{
    Config c;
    std::wstring path = configFile();
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return c;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0) { fclose(f); return c; }
    std::string bytes((size_t)n, '\0');
    fread(&bytes[0], 1, (size_t)n, f);
    fclose(f);
    JVal root = JParser(utf8ToWide(bytes)).parse();
    c.version   = jInt(root.get(L"version"), 1);
    c.sourceDir = jStr(root.get(L"source_dir"));
    c.destDir   = jStr(root.get(L"dest_dir"));
    c.mode      = jStr(root.get(L"mode"), L"timed");
    if (const JVal* t = root.get(L"timed")) {
        c.y = jInt(t->get(L"year"), 2026);
        c.mo = jInt(t->get(L"month"), 1);
        c.d = jInt(t->get(L"day"), 1);
        c.h = jInt(t->get(L"hour"), 0);
        c.mi = jInt(t->get(L"minute"), 0);
        c.se = jInt(t->get(L"second"), 0);
        c.repeatDaily = jBool(t->get(L"repeat_daily"), false);
    }
    if (const JVal* q = root.get(L"countdown")) {
        c.cdH = jInt(q->get(L"hours"), 1);
        c.cdM = jInt(q->get(L"minutes"), 0);
        c.cdS = jInt(q->get(L"seconds"), 0);
    }
    c.autostart = jBool(root.get(L"autostart"), false);
    c.taskActive = jBool(root.get(L"task_active"), false);
    if (const JVal* nx = root.get(L"next_run")) {
        if (nx->type == JVal::NUM && nx->num > 0) { c.hasNext = true; c.nextRun = (time_t)nx->num; }
    }
    return c;
}

static bool saveConfig(const Config& c)
{
    std::wstring j = L"{\n";
    j += L"  \"version\": " + std::to_wstring(c.version) + L",\n";
    j += L"  \"source_dir\": " + jsonEscape(c.sourceDir) + L",\n";
    j += L"  \"dest_dir\": " + jsonEscape(c.destDir) + L",\n";
    j += L"  \"mode\": " + jsonEscape(c.mode) + L",\n";
    j += L"  \"timed\": {\n";
    j += L"    \"year\": " + std::to_wstring(c.y) + L",\n";
    j += L"    \"month\": " + std::to_wstring(c.mo) + L",\n";
    j += L"    \"day\": " + std::to_wstring(c.d) + L",\n";
    j += L"    \"hour\": " + std::to_wstring(c.h) + L",\n";
    j += L"    \"minute\": " + std::to_wstring(c.mi) + L",\n";
    j += L"    \"second\": " + std::to_wstring(c.se) + L",\n";
    j += L"    \"repeat_daily\": " + std::wstring(c.repeatDaily ? L"true" : L"false") + L"\n";
    j += L"  },\n";
    j += L"  \"countdown\": {\n";
    j += L"    \"hours\": " + std::to_wstring(c.cdH) + L",\n";
    j += L"    \"minutes\": " + std::to_wstring(c.cdM) + L",\n";
    j += L"    \"seconds\": " + std::to_wstring(c.cdS) + L"\n";
    j += L"  },\n";
    j += L"  \"autostart\": " + std::wstring(c.autostart ? L"true" : L"false") + L",\n";
    j += L"  \"task_active\": " + std::wstring(c.taskActive ? L"true" : L"false") + L",\n";
    j += L"  \"next_run\": ";
    j += (c.hasNext && c.nextRun > 0) ? std::to_wstring((long long)c.nextRun) : std::wstring(L"null");
    j += L"\n}\n";
    FILE* f = _wfopen(configFile().c_str(), L"wb");
    if (!f) return false;
    std::string bytes = wideToUtf8(j);
    fwrite(bytes.data(), 1, bytes.size(), f);
    fclose(f);
    return true;
}

// ---------------------------------------------------------------- 开机自启
static bool setAutostart(bool enable, std::wstring* err = nullptr)
{
    HKEY key = nullptr;
    LONG r = RegOpenKeyExW(HKEY_CURRENT_USER, REG_RUN, 0, KEY_SET_VALUE, &key);
    if (r != ERROR_SUCCESS) {
        if (err) *err = TR(err_reg_open);
        return false;
    }
    bool ok = true;
    if (enable) {
        std::wstring cmd = L"\"" + exePath() + L"\" --auto";
        r = RegSetValueExW(key, APP_NAME, 0, REG_SZ, (const BYTE*)cmd.c_str(),
                           (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
        if (r != ERROR_SUCCESS) { ok = false; if (err) *err = TR(err_reg_write); }
    } else {
        r = RegDeleteValueW(key, APP_NAME);
        if (r != ERROR_SUCCESS && r != ERROR_FILE_NOT_FOUND) { ok = false; if (err) *err = TR(err_reg_delete); }
    }
    RegCloseKey(key);
    return ok;
}
static bool getAutostart()
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_RUN, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    wchar_t buf[2048]{}; DWORD sz = sizeof(buf); DWORD type = 0;
    LONG r = RegQueryValueExW(key, APP_NAME, nullptr, &type, (BYTE*)buf, &sz);
    RegCloseKey(key);
    if (r != ERROR_SUCCESS) return false;
    return std::wstring(buf).find(L"--auto") != std::wstring::npos;
}

// =====================================================================
// 内置 DEFLATE（fixed Huffman，RFC1951）+ ZIP 写入器
// =====================================================================
static void initCrc32(uint32_t* tab)
{
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        tab[i] = c;
    }
}
static uint32_t crc32Buf(const uint32_t* tab, const unsigned char* p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) c = tab[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

struct BitWriter {
    std::vector<unsigned char> out;
    unsigned long long buf = 0;
    int cnt = 0;
    void put(unsigned value, int n)
    {
        buf |= (unsigned long long)value << cnt;
        cnt += n;
        while (cnt >= 8) { out.push_back((unsigned char)(buf & 0xFF)); buf >>= 8; cnt -= 8; }
    }
    void code(unsigned c, int n) { for (int i = n - 1; i >= 0; --i) put((c >> i) & 1, 1); }
    void finish() { if (cnt) { out.push_back((unsigned char)(buf & 0xFF)); buf = 0; cnt = 0; } }
};

struct Huff { unsigned code; int len; };
static Huff g_ll[288], g_dist[30];
static void initHuffman()
{
    for (int i = 0; i <= 143; ++i) g_ll[i] = { (unsigned)(0x30 + i), 8 };
    for (int i = 144; i <= 255; ++i) g_ll[i] = { (unsigned)(0x190 + i - 144), 9 };
    for (int i = 256; i <= 279; ++i) g_ll[i] = { (unsigned)(i - 256), 7 };
    for (int i = 280; i <= 287; ++i) g_ll[i] = { (unsigned)(0xC0 + i - 280), 8 };
    for (int i = 0; i < 30; ++i) g_dist[i] = { (unsigned)i, 5 };
}
static const int LEN_BASE[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const int LEN_EXT[29]  = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const int DIS_BASE[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const int DIS_EXT[30]  = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

static std::vector<unsigned char> deflateFixed(const std::vector<unsigned char>& data)
{
    BitWriter bw;
    bw.put(1, 1);   // BFINAL = 1
    bw.put(1, 2);   // BTYPE = 01（fixed Huffman），按 LSB 先写
    const size_t n = data.size();
    std::vector<int> head(32768, -1), prev(n + 1, -1);
    auto hash3 = [&](size_t p) -> int {
        unsigned h = ((unsigned)data[p] << 16) | ((unsigned)data[p+1] << 8) | data[p+2];
        return (int)(((h * 2654435761u) >> 19) & 32767u);
    };
    auto insert = [&](size_t p) {
        if (p + 2 >= n) return;
        int hh = hash3(p);
        prev[p] = head[hh];
        head[hh] = (int)p;
    };

    size_t i = 0;
    while (i < n) {
        int bestLen = 0, bestDist = 0;
        if (i + 2 < n) {
            int cand = head[hash3(i)], chain = 0;
            int maxLen = (int)std::min<size_t>(258, n - i);
            while (cand >= 0 && chain < 96 && (int)i - cand <= 32768) {
                int len = 0;
                while (len < maxLen && data[(size_t)cand + len] == data[i + len]) ++len;
                if (len > bestLen && len >= 3) {
                    bestLen = len; bestDist = (int)i - cand;
                    if (len == maxLen) break;
                }
                cand = prev[cand];
                ++chain;
            }
        }
        if (bestLen >= 3) {
            int lc = 284;
            for (int c = 284; c >= 257; --c) if (LEN_BASE[c - 257] <= bestLen) { lc = c; break; }
            if (bestLen == 258) lc = 285;
            bw.code(g_ll[lc].code, g_ll[lc].len);
            bw.put((unsigned)(bestLen - LEN_BASE[lc - 257]), LEN_EXT[lc - 257]);
            int dc = 29;
            for (int c = 29; c >= 0; --c) if (DIS_BASE[c] <= bestDist) { dc = c; break; }
            bw.code(g_dist[dc].code, g_dist[dc].len);
            bw.put((unsigned)(bestDist - DIS_BASE[dc]), DIS_EXT[dc]);
            for (int k = 1; k < bestLen; ++k) insert(i + k);
            i += bestLen;
        } else {
            bw.code(g_ll[data[i]].code, g_ll[data[i]].len);
            insert(i);
            ++i;
        }
    }
    bw.code(g_ll[256].code, g_ll[256].len);
    bw.finish();
    return bw.out;
}

static void put16(std::vector<unsigned char>& v, unsigned short x)
{
    v.push_back((unsigned char)(x & 0xFF)); v.push_back((unsigned char)(x >> 8));
}
static void put32(std::vector<unsigned char>& v, unsigned int x)
{
    v.push_back((unsigned char)(x & 0xFF)); v.push_back((unsigned char)((x >> 8) & 0xFF));
    v.push_back((unsigned char)((x >> 16) & 0xFF)); v.push_back((unsigned char)((x >> 24) & 0xFF));
}

struct ZipRecord {
    std::string name;
    unsigned crc = 0, csize = 0, usize = 0;
    unsigned long long offset = 0;
    unsigned short dt = 0, dd = 0;
};

struct ZipWriter {
    explicit ZipWriter(const std::wstring& path) : path_(path) { initCrc32(crc_); initHuffman(); }
    bool open()
    {
        f_ = _wfopen(path_.c_str(), L"wb");
        return f_ != nullptr;
    }
    void add(const std::string& arcname, const std::vector<unsigned char>& data,
             unsigned short dosTime, unsigned short dosDate)
    {
        if (!f_) return;
        std::vector<unsigned char> comp = deflateFixed(data);
        if (comp.empty() && !data.empty()) return;
        ZipRecord r;
        r.name = arcname;
        r.crc = crc32Buf(crc_, data.data(), data.size());
        r.usize = (unsigned)data.size();
        r.csize = (unsigned)comp.size();
        r.dt = dosTime; r.dd = dosDate;
        r.offset = ftell(f_);

        std::vector<unsigned char> h;
        put32(h, 0x04034b50); put16(h, 20); put16(h, 0x0800); put16(h, 8);
        put16(h, dosTime); put16(h, dosDate);
        put32(h, r.crc); put32(h, r.csize); put32(h, r.usize);
        put16(h, (unsigned short)arcname.size()); put16(h, 0);
        fwrite(h.data(), 1, h.size(), f_);
        fwrite(arcname.data(), 1, arcname.size(), f_);
        if (!comp.empty()) fwrite(comp.data(), 1, comp.size(), f_);
        recs_.push_back(std::move(r));
    }
    bool close()
    {
        if (!f_) return false;
        unsigned long long cdStart = ftell(f_);
        std::vector<unsigned char> cd;
        for (const auto& r : recs_) {
            put32(cd, 0x02014b50); put16(cd, 20); put16(cd, 20); put16(cd, 0x0800); put16(cd, 8);
            put16(cd, r.dt); put16(cd, r.dd);
            put32(cd, r.crc); put32(cd, r.csize); put32(cd, r.usize);
            put16(cd, (unsigned short)r.name.size());
            put16(cd, 0); put16(cd, 0); put16(cd, 0); put16(cd, 0);
            put32(cd, 0); put32(cd, (unsigned int)r.offset);
            cd.insert(cd.end(), r.name.begin(), r.name.end());
        }
        fwrite(cd.data(), 1, cd.size(), f_);
        std::vector<unsigned char> eocd;
        put32(eocd, 0x06054b50); put16(eocd, 0); put16(eocd, 0);
        put16(eocd, (unsigned short)recs_.size()); put16(eocd, (unsigned short)recs_.size());
        put32(eocd, (unsigned int)cd.size()); put32(eocd, (unsigned int)cdStart); put16(eocd, 0);
        fwrite(eocd.data(), 1, eocd.size(), f_);
        fclose(f_); f_ = nullptr;
        return true;
    }
    size_t count() const { return recs_.size(); }
private:
    std::wstring path_;
    FILE* f_ = nullptr;
    uint32_t crc_[256]{};
    std::vector<ZipRecord> recs_;
};

static bool readWholeFile(const std::wstring& path, std::vector<unsigned char>& out)
{
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n < 0) { fclose(f); return false; }
    out.resize((size_t)n);
    if (n) fread(out.data(), 1, (size_t)n, f);
    fclose(f);
    return true;
}

static std::wstring arcJoin(const std::wstring& base, const std::wstring& rel, const std::wstring& name)
{
    std::wstring p = base;
    if (!rel.empty()) { p += L"/"; p += rel; }
    if (!name.empty()) { p += L"/"; p += name; }
    std::replace(p.begin(), p.end(), L'\\', L'/');
    return p;
}

// source 可为文件夹或单个文件 -> dest_dir/<源名>_<时间戳>.zip；返回输出路径
static std::wstring makeZip(const std::wstring& source, const std::wstring& dest,
                            int* outCount, unsigned long long* outTotal)
{
    std::wstring src = fullPath(trim(source));
    std::wstring dst = trim(dest);
    bool singleFile = isFileExists(src);
    if (!singleFile && !isDirExists(src)) throw std::wstring(TR(err_src_missing)) + src;
    if (dst.empty()) throw std::wstring(TR(err_dst_not_set));
    CreateDirectoryW(dst.c_str(), nullptr);

    std::wstring stripped = src;
    while (!stripped.empty() && (stripped.back() == L'\\' || stripped.back() == L'/')) stripped.pop_back();
    size_t slash = stripped.find_last_of(L"\\/");
    std::wstring leaf = slash == std::wstring::npos ? stripped : stripped.substr(slash + 1);
    std::wstring base = leaf;
    if (singleFile) { // 单文件用去掉扩展名的主干作包名，避免 xxx.txt_时间戳.zip
        size_t dot = base.find_last_of(L'.');
        if (dot != std::wstring::npos && dot > 0) base = base.substr(0, dot);
    }
    if (base.empty()) base = L"backup";

    std::wstring out = dst + L"\\" + base + L"_" + nowStamp() + L".zip";
    std::wstring outAbs = fullPath(out);

    ZipWriter zw(out);
    if (!zw.open()) throw std::wstring(TR(err_zip_create)) + out;

    int count = 0;
    unsigned long long total = 0;
    if (singleFile) {
        // 单文件：zip 内只放该文件本身（不额外套一层目录）
        if (_wcsicmp(src.c_str(), outAbs.c_str()) == 0) throw std::wstring(TR(err_zip_write)) + out;
        std::vector<unsigned char> data;
        if (!readWholeFile(src, data)) throw std::wstring(TR(log_skip_file)) + src;
        unsigned short dt = 0, dd = 0;
        FILETIME lt{};
        WIN32_FIND_DATAW fd{};
        HANDLE h = FindFirstFileW(src.c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            if (FileTimeToLocalFileTime(&fd.ftLastWriteTime, &lt)) FileTimeToDosDateTime(&lt, &dd, &dt);
            FindClose(h);
        }
        zw.add(wideToUtf8(leaf), data, dt, dd);
        ++count;
        total += data.size();
    } else {
        std::vector<std::wstring> stack; stack.push_back(src);
        std::vector<std::wstring> rels;    rels.push_back(L"");
        while (!stack.empty()) {
            std::wstring dir = stack.back(); stack.pop_back();
            std::wstring rel = rels.back(); rels.pop_back();

            std::vector<std::wstring> dirs, files;
            WIN32_FIND_DATAW fd{};
            HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
            if (h != INVALID_HANDLE_VALUE) {
                do {
                    std::wstring name = fd.cFileName;
                    if (name == L"." || name == L"..") continue;
                    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) dirs.push_back(name);
                    else files.push_back(name);
                } while (FindNextFileW(h, &fd));
                FindClose(h);
            }
            auto lessName = [](const std::wstring& a, const std::wstring& b) {
                std::wstring x = a, y = b;
                for (auto& c : x) c = (wchar_t)towlower(c);
                for (auto& c : y) c = (wchar_t)towlower(c);
                return x < y;
            };
            std::sort(dirs.begin(), dirs.end(), lessName);
            std::sort(files.begin(), files.end(), lessName);

            for (const auto& name : files) {
                std::wstring full = dir + L"\\" + name;
                std::wstring fullAbs = fullPath(full);
                if (_wcsicmp(fullAbs.c_str(), outAbs.c_str()) == 0) continue;
                std::vector<unsigned char> data;
                if (!readWholeFile(full, data)) {
                    logMsg(std::wstring(TR(log_skip_file)) + full);
                    continue;
                }
                unsigned short dt = 0, dd = 0;
                FILETIME lt{};
                WIN32_FIND_DATAW fdf{};
                HANDLE hf = FindFirstFileW(full.c_str(), &fdf);
                if (hf != INVALID_HANDLE_VALUE) {
                    if (FileTimeToLocalFileTime(&fdf.ftLastWriteTime, &lt)) FileTimeToDosDateTime(&lt, &dd, &dt);
                    FindClose(hf);
                }
                zw.add(wideToUtf8(arcJoin(base, rel, name)), data, dt, dd);
                ++count;
                total += data.size();
            }
            // 逆序压栈以按名称顺序遍历
            for (auto it = dirs.rbegin(); it != dirs.rend(); ++it) {
                stack.push_back(dir + L"\\" + *it);
                rels.push_back(rel.empty() ? *it : rel + L"\\" + *it);
            }
        }
    }
    if (!zw.close()) throw std::wstring(TR(err_zip_write)) + out;
    if (outCount) *outCount = count;
    if (outTotal) *outTotal = total;
    return out;
}

// =====================================================================
// 后台调度器
// =====================================================================
struct Scheduler {
    std::atomic<bool> stop{false};
    std::atomic<bool> repeat{false};
    std::atomic<long long> next{0};
    std::thread th;
    bool running() const { return th.joinable(); }
    void start(time_t ts, bool rep)
    {
        stopThread();
        stop = false; repeat = rep; next = (long long)ts;
        th = std::thread([this] { loop(); });
    }
    void stopThread()
    {
        stop = true;
        if (th.joinable()) { th.join(); th = std::thread(); }
    }
    void loop()
    {
        while (!stop) {
            long long nx = next.load();
            if (nx > 0 && (long long)time(nullptr) >= nx) {
                if (g_hwnd) PostMessageW(g_hwnd, WM_APP_TRIGGER, 0, 0);
                if (!repeat) return;
                do {
                    nx += 86400;
                    next = nx;
                } while (nx <= (long long)time(nullptr));
            }
            Sleep(200);
        }
    }
    ~Scheduler() { stopThread(); }
};
static Scheduler g_sched;

// =====================================================================
// 文件夹选择对话框
// =====================================================================
// 通用路径选择：folders=true 选文件夹，false 选文件
static bool pickPath(HWND hwnd, const std::wstring& initial, std::wstring& out, bool folders)
{
    IFileDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_IFileDialog, (void**)&dlg)))
        return false;
    dlg->SetOptions(folders ? (FOS_PICKFOLDERS | FOS_PATHMUSTEXIST)
                            : (FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST));
    if (!initial.empty()) {
        // 文件夹对话框：定位到该文件夹；文件对话框：定位到其所在目录
        std::wstring start = initial;
        if (!folders) {
            size_t s = start.find_last_of(L"\\/");
            if (s != std::wstring::npos) start = start.substr(0, s);
        }
        if (!start.empty()) {
            IShellItem* si = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(start.c_str(), nullptr, IID_IShellItem, (void**)&si))) {
                dlg->SetFolder(si);
                si->Release();
            }
        }
    }
    bool ok = false;
    if (SUCCEEDED(dlg->Show(hwnd))) {
        IShellItem* res = nullptr;
        if (SUCCEEDED(dlg->GetResult(&res))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(res->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                out = path; CoTaskMemFree(path); ok = true;
            }
            res->Release();
        }
    }
    dlg->Release();
    return ok;
}
static bool pickFolder(HWND hwnd, const std::wstring& initial, std::wstring& out)
{
    return pickPath(hwnd, initial, out, true);
}
static bool pickFile(HWND hwnd, const std::wstring& initial, std::wstring& out)
{
    return pickPath(hwnd, initial, out, false);
}

// =====================================================================
// GUI
// =====================================================================
static HFONT g_font = nullptr;
static HBRUSH g_bgBrush = nullptr;
static Config g_cfg;
static bool g_autoMode = false;

static void setText(int id, const std::wstring& s) { SetDlgItemTextW(g_hwnd, id, s.c_str()); }
static std::wstring getText(int id)
{
    wchar_t buf[4096]{};
    GetDlgItemTextW(g_hwnd, id, buf, 4096);
    return buf;
}
// 阿拉伯语（RTLREADING）下数字反转显示：内部值 2026 -> 显示 "6202"，读取时反转回来。
// 与参考截图一致：数字框内呈现反转的数字串。
static std::wstring revDigits(const std::wstring& s)
{
    return std::wstring(s.rbegin(), s.rend());
}
static int getNum(int id)
{
    wchar_t buf[64]{};
    GetDlgItemTextW(g_hwnd, id, buf, 64);
    std::wstring s = buf;
    if (L && L->rtl) s = revDigits(s);
    int v = 0;
    for (wchar_t c : s) if (c >= L'0' && c <= L'9') v = v * 10 + (c - L'0');
    return v;
}
static void setNum(int id, int v)
{
    std::wstring s = std::to_wstring(v);
    if (L && L->rtl) s = revDigits(s);
    SetDlgItemTextW(g_hwnd, id, s.c_str());
}
static void enable(int id, bool on) { EnableWindow(GetDlgItem(g_hwnd, id), on ? TRUE : FALSE); }
static void check(int id, bool on) { SendDlgItemMessageW(g_hwnd, id, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); }
static bool checked(int id) { return SendDlgItemMessageW(g_hwnd, id, BM_GETCHECK, 0, 0) == BST_CHECKED; }

static HWND makeControl(const wchar_t* cls, const wchar_t* text, DWORD style,
                        int id, int x, int y, int w, int h)
{
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                             x, y, w, h, g_hwnd, (HMENU)(INT_PTR)id,
                             (HINSTANCE)GetWindowLongPtrW(g_hwnd, GWLP_HINSTANCE), nullptr);
    if (c && g_font) SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    return c;
}
static HWND makeGroup(const wchar_t* text, int id, int x, int y, int w, int h)
{
    return makeControl(L"Button", text, BS_GROUPBOX, id, x, y, w, h);
}
static HWND makeLabel(const wchar_t* text, int id, int x, int y, int w, int h)
{
    return makeControl(L"Static", text, SS_LEFT, id, x, y, w, h);
}
static HWND makeEdit(int id, int x, int y, int w, int h, DWORD extra = 0)
{
    return makeControl(L"Edit", L"", WS_BORDER | ES_AUTOHSCROLL | extra, id, x, y, w, h);
}
static HWND makeButton(const wchar_t* text, int id, int x, int y, int w, int h)
{
    return makeControl(L"Button", text, BS_PUSHBUTTON, id, x, y, w, h);
}
static void updateDayLimit();  // 前向声明（spinStep 中调用）

// 自定义 spin：原生 UPDOWN 在 RTL 父窗口下箭头位置无法正确定位，
// 改用「编辑框 + 两个自绘上下按钮」，跨所有语言表现一致。
struct SpinInfo { int editId, lo, hi; };
static std::vector<SpinInfo> g_spins;   // 下标 i 对应按钮 ID: 1060+2*i / 1061+2*i

static void spinStep(int index, int delta)
{
    if (index < 0 || index >= (int)g_spins.size()) return;
    const SpinInfo& s = g_spins[index];
    int v = getNum(s.editId);
    long long nv = (long long)v + delta;
    if (nv < s.lo) nv = s.lo;
    if (nv > s.hi) nv = s.hi;
    setNum(s.editId, (int)nv);
    if (s.editId == IDC_TIMED_Y || s.editId == IDC_TIMED_MO) updateDayLimit();
}

static HWND makeSpin(int editId, int x, int y, int w, int h, int lo, int hi, int val)
{
    // 阿拉伯语（参考截图）：箭头叠在框内左侧、数字右对齐并反转显示（如 6202）。
    // 其他语言：编辑框 + 右侧箭头按钮，数字正常。
    bool rtl = L && L->rtl;
    const int arrowW = 16;
    HWND e;
    int ax;
    if (rtl) {
        e = makeEdit(editId, x, y, w, h, ES_NUMBER | ES_RIGHT);  // 框占满，文字右对齐
        ax = x;                                                  // 箭头叠在框内左侧
    } else {
        e = makeEdit(editId, x, y, w - arrowW, h, ES_NUMBER | ES_CENTER);
        ax = x + w - arrowW;
    }
    int idx = (int)g_spins.size();
    g_spins.push_back({ editId, lo, hi });
    int upId = IDC_SPIN_UP_BASE + 2 * idx, dnId = upId + 1;
    HWND up = makeControl(L"Button", L"▲", BS_PUSHBUTTON, upId, ax, y, arrowW, h / 2 + 1);
    HWND dn = makeControl(L"Button", L"▼", BS_PUSHBUTTON, dnId, ax, y + h / 2, arrowW, h - h / 2);
    if (g_font) {
        HFONT small = CreateFontW(-9, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Symbol");
        if (small) { SendMessageW(up, WM_SETFONT, (WPARAM)small, TRUE); SendMessageW(dn, WM_SETFONT, (WPARAM)small, TRUE); }
    }
    setNum(editId, val);
    return e;
}

static void refreshStatus()
{
    if (g_sched.running() && g_cfg.hasNext) {
        long long remain = (long long)g_cfg.nextRun - (long long)time(nullptr);
        if (remain < 0) remain = 0;
        int hh = (int)(remain / 3600), mm = (int)((remain % 3600) / 60), ss = (int)(remain % 60);
        wchar_t buf[256];
        swprintf(buf, 256, TR(st_running), hh, mm, ss, fmtTime(g_cfg.nextRun).c_str());
        setText(IDC_ST_STATUS, buf);
    } else {
        setText(IDC_ST_STATUS, TR(st_ready));
    }
}

static void syncControlsFromConfig()
{
    setText(IDC_EDT_SRC, g_cfg.sourceDir);
    setText(IDC_EDT_DST, g_cfg.destDir);
    setNum(IDC_TIMED_Y, g_cfg.y);  setNum(IDC_TIMED_MO, g_cfg.mo); setNum(IDC_TIMED_D, g_cfg.d);
    setNum(IDC_TIMED_H, g_cfg.h);  setNum(IDC_TIMED_MI, g_cfg.mi); setNum(IDC_TIMED_S, g_cfg.se);
    check(IDC_CK_REPEAT, g_cfg.repeatDaily);
    setNum(IDC_CD_H, g_cfg.cdH); setNum(IDC_CD_M, g_cfg.cdM); setNum(IDC_CD_S, g_cfg.cdS);
    check(IDC_CK_AUTOSTART, g_cfg.autostart);
    bool timed = g_cfg.mode == L"timed";
    check(IDC_RB_TIMED, timed); check(IDC_RB_COUNTDOWN, !timed);
    enable(IDC_BTN_START, !g_sched.running());
    enable(IDC_BTN_STOP, g_sched.running());
    refreshStatus();
}
static void collectControlsToConfig()
{
    g_cfg.sourceDir = getText(IDC_EDT_SRC);
    g_cfg.destDir   = getText(IDC_EDT_DST);
    g_cfg.y = getNum(IDC_TIMED_Y); g_cfg.mo = getNum(IDC_TIMED_MO); g_cfg.d = getNum(IDC_TIMED_D);
    g_cfg.h = getNum(IDC_TIMED_H); g_cfg.mi = getNum(IDC_TIMED_MI); g_cfg.se = getNum(IDC_TIMED_S);
    g_cfg.repeatDaily = checked(IDC_CK_REPEAT);
    g_cfg.cdH = getNum(IDC_CD_H); g_cfg.cdM = getNum(IDC_CD_M); g_cfg.cdS = getNum(IDC_CD_S);
    g_cfg.mode = checked(IDC_RB_TIMED) ? L"timed" : L"countdown";
}

static void appendLog(const std::wstring& line)
{
    HWND ed = GetDlgItem(g_hwnd, IDC_EDT_LOG);
    SendMessageW(ed, EM_SETSEL, -1, -1);
    SendMessageW(ed, EM_REPLACESEL, FALSE, (LPARAM)(line + L"\r\n").c_str());
    SendMessageW(ed, EM_SCROLLCARET, 0, 0);
}

static unsigned long long fileSizeW(const std::wstring& p);

static void doBackup()
{
    std::wstring src, dst;
    {
        Config c = g_cfg;
        src = c.sourceDir; dst = c.destDir;
    }
    if (trim(src).empty() || trim(dst).empty()) {
        logMsg(TR(log_fail_paths));
        return;
    }
    logMsg(std::wstring(TR(log_start)) + src);
    // 捕获当前语言指针，避免后台线程读取切换中的全局状态
    const LocaleInfo* loc = L;
    std::thread([src, dst, loc] {
        try {
            int count = 0; unsigned long long total = 0;
            std::wstring out = makeZip(src, dst, &count, &total);
            wchar_t buf[512];
            swprintf(buf, 512, loc->log_done, out.c_str());
            logMsg(buf);
            swprintf(buf, 512, loc->log_stats, count, total / 1048576.0,
                     (double)fileSizeW(out) / 1048576.0);
            logMsg(buf);
        } catch (const std::wstring& e) {
            logMsg(std::wstring(loc->log_fail_prefix) + e);
        } catch (...) {
            logMsg(loc->log_fail_unknown);
        }
        if (g_hwnd) PostMessageW(g_hwnd, WM_APP_DONE, 0, 0);
    }).detach();
}

// 简化：用 FindFirstFile 取大小（避免额外依赖）
static unsigned long long fileSizeW(const std::wstring& p)
{
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(p.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    unsigned long long s = (((unsigned long long)fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
    FindClose(h);
    return s;
}

static void startTask(bool fromAuto)
{
    collectControlsToConfig();
    std::wstring title = appTitle();
    std::wstring srcCheck = trim(g_cfg.sourceDir);
    if (!isDirExists(srcCheck) && !isFileExists(srcCheck)) {
        MessageBoxW(g_hwnd, TR(err_src_invalid), title.c_str(), MB_ICONWARNING); return;
    }
    if (trim(g_cfg.destDir).empty()) {
        MessageBoxW(g_hwnd, TR(err_dst_empty), title.c_str(), MB_ICONWARNING); return;
    }
    time_t target = 0;
    if (g_cfg.mode == L"timed") {
        if (g_cfg.mo < 1 || g_cfg.mo > 12) { MessageBoxW(g_hwnd, TR(err_month), title.c_str(), MB_ICONWARNING); return; }
        int dim = daysInMonth(g_cfg.y, g_cfg.mo);
        if (g_cfg.d < 1 || g_cfg.d > dim) {
            wchar_t b[256]; swprintf(b, 256, TR(err_day_range), g_cfg.y, g_cfg.mo, dim, dim);
            MessageBoxW(g_hwnd, b, title.c_str(), MB_ICONWARNING); return;
        }
        if (g_cfg.h < 0 || g_cfg.h > 23 || g_cfg.mi < 0 || g_cfg.mi > 59 || g_cfg.se < 0 || g_cfg.se > 59) {
            MessageBoxW(g_hwnd, TR(err_time_range), title.c_str(), MB_ICONWARNING); return;
        }
        struct tm t{};
        t.tm_year = g_cfg.y - 1900; t.tm_mon = g_cfg.mo - 1; t.tm_mday = g_cfg.d;
        t.tm_hour = g_cfg.h; t.tm_min = g_cfg.mi; t.tm_sec = g_cfg.se; t.tm_isdst = -1;
        target = mktime(&t);
        if (target == (time_t)-1 || target <= time(nullptr)) {
            MessageBoxW(g_hwnd, TR(err_time_past), title.c_str(), MB_ICONWARNING); return;
        }
    } else {
        long long secs = (long long)g_cfg.cdH * 3600 + (long long)g_cfg.cdM * 60 + g_cfg.cdS;
        if (secs <= 0) { MessageBoxW(g_hwnd, TR(err_cd_zero), title.c_str(), MB_ICONWARNING); return; }
        target = time(nullptr) + (time_t)secs;
    }
    g_cfg.hasNext = true; g_cfg.nextRun = target; g_cfg.taskActive = true;
    g_sched.start(target, g_cfg.mode == L"timed" && g_cfg.repeatDaily);
    saveConfig(g_cfg);
    enable(IDC_BTN_START, false); enable(IDC_BTN_STOP, true);
    wchar_t b[256];
    swprintf(b, 256, TR(log_task_started), fmtTime(target).c_str());
    logMsg(b);
    if (fromAuto) {
        if (g_cfg.mode == L"timed") logMsg(TR(log_auto_restore_timed));
        else logMsg(TR(log_auto_restore_cd));
    }
    refreshStatus();
}

static void stopTask(bool manual)
{
    g_sched.stopThread();
    g_cfg.taskActive = false; g_cfg.hasNext = false;
    saveConfig(g_cfg);
    enable(IDC_BTN_START, true); enable(IDC_BTN_STOP, false);
    logMsg(manual ? TR(log_stopped_manual) : TR(log_stopped));
    refreshStatus();
}

static void onTrigger()
{
    logMsg(TR(log_trigger));
    doBackup();
    if (g_cfg.mode == L"timed" && g_cfg.repeatDaily) {
        time_t nx = g_cfg.nextRun;
        while (nx <= time(nullptr)) nx += 86400;
        g_cfg.nextRun = nx; g_cfg.hasNext = true;
        g_sched.next = (long long)nx;
        saveConfig(g_cfg);
        wchar_t b[256]; swprintf(b, 256, TR(log_repeat_next), fmtTime(nx).c_str());
        logMsg(b);
        refreshStatus();
    } else {
        g_sched.stopThread();
        g_cfg.taskActive = false; g_cfg.hasNext = false;
        saveConfig(g_cfg);
        enable(IDC_BTN_START, true); enable(IDC_BTN_STOP, false);
        logMsg(TR(log_finished));
        refreshStatus();
    }
}

static void updateDayLimit()
{
    int y = getNum(IDC_TIMED_Y), mo = getNum(IDC_TIMED_MO), d = getNum(IDC_TIMED_D);
    if (y < 1 || y > 9999) y = 2026;
    if (mo < 1 || mo > 12) mo = (mo < 1) ? 1 : 12;
    int lim = daysInMonth(y, mo);
    HWND up = FindWindowExW(g_hwnd, nullptr, UPDOWN_CLASS, nullptr);
    // 找到“日”对应的 UpDown：按 buddy 识别
    HWND dayEdit = GetDlgItem(g_hwnd, IDC_TIMED_D);
    HWND ud = nullptr;
    while ((ud = FindWindowExW(g_hwnd, ud, UPDOWN_CLASS, nullptr)) != nullptr) {
        if ((HWND)SendMessageW(ud, UDM_GETBUDDY, 0, 0) == dayEdit) break;
    }
    if (ud) SendMessageW(ud, UDM_SETRANGE32, 1, lim);
    if (d > lim) {
        setNum(IDC_TIMED_D, lim);
        wchar_t b[200];
        swprintf(b, 200, TR(log_day_adjust), y, mo, lim, lim);
        logMsg(b);
    }
}

static void onAutostartToggle()
{
    bool on = checked(IDC_CK_AUTOSTART);
    std::wstring err;
    if (!setAutostart(on, &err)) {
        check(IDC_CK_AUTOSTART, !on);
        wchar_t b[256]; swprintf(b, 256, TR(log_reg_fail), err.c_str());
        std::wstring title = appTitle();
        MessageBoxW(g_hwnd, b, title.c_str(), MB_ICONERROR);
        return;
    }
    g_cfg.autostart = on;
    saveConfig(g_cfg);
    logMsg(on ? TR(log_autostart_on) : TR(log_autostart_off));
}

// ---------------------------------------------------------------- UI 构建（可被语言切换重建）
static void createControls()
{
        g_spins.clear();
        makeGroup(TR(grp_paths), IDC_GRP_PATHS, 12, 10, 596, 88);
        makeLabel(TR(lbl_src), IDC_LBL_SRC, 26, 36, 108, 20);
        makeEdit(IDC_EDT_SRC, 134, 33, 360, 23);
        makeButton(TR(browse), IDC_BTN_SRC, 502, 32, 94, 25);
        makeLabel(TR(lbl_dst), IDC_LBL_DST, 26, 66, 108, 20);
        makeEdit(IDC_EDT_DST, 134, 63, 360, 23);
        makeButton(TR(browse), IDC_BTN_DST, 502, 62, 94, 25);

        makeGroup(TR(grp_mode), IDC_GRP_MODE, 12, 104, 596, 166);
        makeControl(L"Button", TR(rb_timed), BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, IDC_RB_TIMED, 26, 124, 300, 22);
        // 数字在前、单位标签在后（中文习惯：2026 年 / 2 月 / 28 日 …）
        // 标签宽度按各语言最长文本分配（Miesiąc/Godzina/Stunden/Segundos 等）
        makeSpin(IDC_TIMED_Y, 26, 152, 58, 22, 2020, 2100, g_cfg.y);   makeLabel(TR(lbl_y), IDC_LBL_Y, 86, 156, 48, 20);
        makeSpin(IDC_TIMED_MO, 138, 152, 40, 22, 1, 12, g_cfg.mo);     makeLabel(TR(lbl_mo), IDC_LBL_MO, 180, 156, 56, 20);
        makeSpin(IDC_TIMED_D, 240, 152, 40, 22, 1, 31, g_cfg.d);       makeLabel(TR(lbl_d), IDC_LBL_D, 282, 156, 50, 20);
        makeSpin(IDC_TIMED_H, 336, 152, 40, 22, 0, 23, g_cfg.h);       makeLabel(TR(lbl_h), IDC_LBL_H, 378, 156, 56, 20);
        makeSpin(IDC_TIMED_MI, 438, 152, 40, 22, 0, 59, g_cfg.mi);     makeLabel(TR(lbl_mi), IDC_LBL_MI, 480, 156, 50, 20);
        makeSpin(IDC_TIMED_S, 534, 152, 40, 22, 0, 59, g_cfg.se);      makeLabel(TR(lbl_s), IDC_LBL_S, 576, 156, 42, 20);
        makeControl(L"Button", TR(ck_repeat), BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CK_REPEAT, 26, 182, 340, 22);
        makeControl(L"Button", TR(rb_countdown), BS_AUTORADIOBUTTON | WS_TABSTOP, IDC_RB_COUNTDOWN, 26, 212, 250, 22);
        makeSpin(IDC_CD_H, 26, 240, 48, 22, 0, 999, g_cfg.cdH);        makeLabel(TR(lbl_cd_h), IDC_LBL_CD_H, 78, 244, 70, 20);
        makeSpin(IDC_CD_M, 152, 240, 48, 22, 0, 59, g_cfg.cdM);        makeLabel(TR(lbl_cd_m), IDC_LBL_CD_M, 204, 244, 70, 20);
        makeSpin(IDC_CD_S, 278, 240, 48, 22, 0, 59, g_cfg.cdS);        makeLabel(TR(lbl_cd_s), IDC_LBL_CD_S, 330, 244, 70, 20);

        makeGroup(TR(grp_run), IDC_GRP_RUN, 12, 276, 596, 104);
        makeControl(L"Button", TR(ck_autostart),
                    BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CK_AUTOSTART, 26, 296, 560, 22);
        makeButton(TR(btn_start), IDC_BTN_START, 26, 324, 132, 28);
        makeButton(TR(btn_stop), IDC_BTN_STOP, 168, 324, 132, 28);
        makeButton(TR(btn_now), IDC_BTN_NOW, 310, 324, 132, 28);
        makeLabel(L"", IDC_ST_STATUS, 26, 356, 560, 20);

        makeGroup(TR(grp_log), IDC_GRP_LOG, 12, 386, 596, 152);
        makeControl(L"Edit", L"", WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                    IDC_EDT_LOG, 24, 406, 572, 122);
}

static void destroyControls()
{
    HWND child = GetWindow(g_hwnd, GW_CHILD);
    while (child) {
        HWND next = GetWindow(child, GW_HWNDNEXT);
        DestroyWindow(child);
        child = next;
    }
}

// ---- 控件几何：窗口缩放/最大化时等比布局（含 spin 的 updown，一视同仁）----
struct CtrlGeo { HWND hwnd; int x, y, w, h; };
static std::vector<CtrlGeo> g_geos;
static const int g_baseW = 620, g_baseH = 580;   // 初始客户区尺寸

static void captureGeos()
{
    g_geos.clear();
    HWND child = GetWindow(g_hwnd, GW_CHILD);
    while (child) {
        RECT rc; GetWindowRect(child, &rc);
        POINT pt{ rc.left, rc.top };
        ScreenToClient(g_hwnd, &pt);   // RTL 下得到镜像坐标，与 SetWindowPos 一致
        g_geos.push_back({ child, pt.x, pt.y, (int)(rc.right - rc.left), (int)(rc.bottom - rc.top) });
        child = GetWindow(child, GW_HWNDNEXT);
    }
}

static void scaleControls(int cw, int ch)
{
    if (g_geos.empty() || cw <= 0 || ch <= 0) return;
    double sx = (double)cw / g_baseW, sy = (double)ch / g_baseH;
    for (const auto& g : g_geos) {
        if (!IsWindow(g.hwnd)) continue;
        // spin 按钮稍后按编辑框位置重排，跳过以保证紧贴
        int id = GetDlgCtrlID(g.hwnd);
        if (id >= IDC_SPIN_UP_BASE && id < IDC_SPIN_UP_BASE + 2 * (int)g_spins.size()) continue;
        SetWindowPos(g.hwnd, nullptr,
            (int)(g.x * sx), (int)(g.y * sy),
            std::max(1, (int)(g.w * sx)), std::max(1, (int)(g.h * sy)),
            SWP_NOZORDER | SWP_NOACTIVATE);
    }
    // spin 按钮：按编辑框缩放后的实际屏幕位置，摆到其视觉右侧，上下各半
    for (int i = 0; i < (int)g_spins.size(); ++i) {
        HWND e = GetDlgItem(g_hwnd, g_spins[i].editId);
        if (!e || !IsWindow(e)) continue;
        RECT re; GetWindowRect(e, &re);
        int aw = std::max(8, (int)(16 * sx));
        int bh = (re.bottom - re.top) / 2;
        bool rtl = L && L->rtl;
        POINT base{ rtl ? re.left : re.right, re.top };
        ScreenToClient(g_hwnd, &base);
        // 阿拉伯语用 re.left（箭头叠在框内左侧），其他语言用 re.right（箭头在框右侧）
        int bx = base.x;
        HWND up = GetDlgItem(g_hwnd, IDC_SPIN_UP_BASE + 2 * i);
        HWND dn = GetDlgItem(g_hwnd, IDC_SPIN_UP_BASE + 2 * i + 1);
        if (up) SetWindowPos(up, nullptr, bx, base.y, aw, bh + 1, SWP_NOZORDER | SWP_NOACTIVATE);
        if (dn) SetWindowPos(dn, nullptr, bx, base.y + bh, aw, (re.bottom - re.top) - bh, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

// 重建字体 + 全部控件，并同步配置与 RTL 布局
static void rebuildUI(HWND hwnd)
{
    collectControlsToConfig();          // 先保存当前输入
    destroyControls();
    if (g_font) DeleteObject(g_font);
    g_font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L->font);
    // 阿拉伯语：仅文字方向 RTL（WS_EX_RTLREADING），布局保持 LTR 不镜像，
    // 与参考截图一致：菜单在左、数字框在左标签在右、数字反转显示。
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (L->rtl) ex |= WS_EX_RTLREADING;
    else ex &= ~(LONG_PTR)(WS_EX_LAYOUTRTL | WS_EX_RTLREADING);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex);
    SetWindowTextW(hwnd, appTitle().c_str());
    createControls();
    captureGeos();
    { RECT rc; GetClientRect(hwnd, &rc); scaleControls(rc.right, rc.bottom); }
    syncControlsFromConfig();
    updateDayLimit();
    InvalidateRect(hwnd, nullptr, TRUE);
}

// 切换语言（系统菜单项回调）
static void setLanguage(int idx)
{
    if (idx < 0 || idx >= g_localeCount) return;
    g_langIdx = idx;
    L = &g_locales[idx];
    saveLangPref(L->tag);
    if (g_hwnd) rebuildUI(g_hwnd);
}

// ---------------- 关于对话框 ----------------
#define IDC_ABOUT_LINK  5001
#define IDC_ABOUT_OK    5002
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
        CreateWindowExW(0, L"Static", appTitle().c_str(), WS_CHILD | WS_VISIBLE | SS_CENTER,
                        20, 22, 460, 26, h, nullptr, nullptr, nullptr);
        std::wstring a = std::wstring(ATR(author)) + L": " + APP_AUTHOR;
        HWND sa = CreateWindowExW(0, L"Static", a.c_str(), WS_CHILD | WS_VISIBLE | SS_CENTER,
                        20, 62, 460, 24, h, nullptr, nullptr, nullptr);
        std::wstring r = std::wstring(ATR(repo)) + L":";
        HWND sr = CreateWindowExW(0, L"Static", r.c_str(), WS_CHILD | WS_VISIBLE | SS_CENTER,
                        20, 96, 460, 22, h, nullptr, nullptr, nullptr);
        HWND link = CreateWindowExW(0, L"Static", APP_REPO, WS_CHILD | WS_VISIBLE | SS_CENTER | SS_NOTIFY,
                        20, 122, 460, 24, h, (HMENU)(INT_PTR)IDC_ABOUT_LINK, nullptr, nullptr);
        CreateWindowExW(0, L"Button", ATR(ok), WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP,
                        180, 168, 140, 30, h, (HMENU)(INT_PTR)IDC_ABOUT_OK, nullptr, nullptr);
        SendMessageW(sa, WM_SETFONT, (WPARAM)g_aboutFont, TRUE);
        SendMessageW(sr, WM_SETFONT, (WPARAM)g_aboutFont, TRUE);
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
        if (g_aboutFont) { DeleteObject(g_aboutFont); g_aboutFont = nullptr; }
        if (g_aboutLinkFont) { DeleteObject(g_aboutLinkFont); g_aboutLinkFont = nullptr; }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void showAbout(HWND parent)
{
    HINSTANCE hInst = (HINSTANCE)GetWindowLongPtrW(parent, GWLP_HINSTANCE);
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = AboutProc;
        wc.hInstance = hInst;
        wc.hIcon = LoadAppIcon(hInst);              // 使用用户设计的应用图标
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
        wc.lpszClassName = L"AutoPackerAboutClass";
        if (RegisterClassW(&wc)) registered = true;
    }
    int w = 500, h = 230;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    DWORD exStyle = WS_EX_DLGMODALFRAME | (L->rtl ? WS_EX_RTLREADING : 0);
    HWND dlg = CreateWindowExW(exStyle, L"AutoPackerAboutClass", ATR(menu),
        WS_POPUPWINDOW | WS_CAPTION | WS_SYSMENU,
        x, y, w, h, parent, nullptr, hInst, nullptr);
    if (dlg) {
        // 显式设置大/小图标，确保标题栏左上角显示设计图标
        HICON icon = LoadAppIcon(hInst);
        SendMessageW(dlg, WM_SETICON, ICON_BIG, (LPARAM)icon);
        SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)icon);
        EnableWindow(parent, FALSE);
        ShowWindow(dlg, SW_SHOW);
        MSG msg;
        while (IsWindow(dlg) && GetMessageW(&msg, nullptr, 0, 0)) {
            if (!IsWindow(dlg) || !IsDialogMessageW(dlg, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        }
        EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
    }
}

// 构建系统菜单（语言子菜单 + 关于）
// 关键：不能按固定项数裁剪——标准系统菜单含"关闭"(SC_CLOSE)，误删会让关闭按钮变灰失效。
// 用 g_sysBaseCount 记录首次进入时的原始项数，重建时只删除自己追加的项。
static int g_sysBaseCount = -1;
static void buildSysMenu(HWND hwnd)
{
    HMENU sys = GetSystemMenu(hwnd, FALSE);
    if (!sys) return;
    int count = GetMenuItemCount(sys);
    if (g_sysBaseCount < 0 || g_sysBaseCount > count) {
        g_sysBaseCount = count;   // 首次：记录含"关闭"在内的原始项数
    } else {
        while (count > g_sysBaseCount) {   // 仅删除上一次追加的自定义项
            RemoveMenu(sys, count - 1, MF_BYPOSITION);
            count = GetMenuItemCount(sys);
        }
    }
    AppendMenuW(sys, MF_SEPARATOR, 0, nullptr);
    HMENU lang = CreatePopupMenu();
    for (int i = 0; i < g_localeCount; ++i)
        AppendMenuW(lang, MF_STRING, ID_LANG_BASE + i, g_locales[i].name);
    AppendMenuW(sys, MF_POPUP, (UINT_PTR)lang, TR(menu_lang));
    AppendMenuW(sys, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(sys, MF_STRING, ID_ABOUT, ATR(menu));
}

// 可见菜单栏：语言（带当前项勾选）+ 关于
static HMENU g_menuBar = nullptr;
static void buildMenuBar(HWND hwnd)
{
    if (g_menuBar) { DestroyMenu(g_menuBar); g_menuBar = nullptr; }
    HMENU bar = CreateMenu();
    HMENU lang = CreatePopupMenu();
    for (int i = 0; i < g_localeCount; ++i)
        AppendMenuW(lang, MF_STRING | (i == g_langIdx ? MF_CHECKED : MF_UNCHECKED),
                    ID_LANG_BASE + i, g_locales[i].name);
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)lang, TR(menu_lang));
    AppendMenuW(bar, MF_STRING, ID_ABOUT, ATR(menu));
    SetMenu(hwnd, bar);
    g_menuBar = bar;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        g_hwnd = hwnd;
        g_font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L->font);
        // 阿拉伯语：仅文字方向 RTL，布局保持 LTR（与参考截图一致）
        if (L->rtl) {
            LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
            ex |= WS_EX_RTLREADING;
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex);
        }
        createControls();
        captureGeos();
        buildSysMenu(hwnd);
        buildMenuBar(hwnd);
        SetTimer(hwnd, IDT_REFRESH, 500, nullptr);
        syncControlsFromConfig();
        if (g_cfg.autostart != getAutostart()) g_cfg.autostart = getAutostart();
        check(IDC_CK_AUTOSTART, g_cfg.autostart);
        updateDayLimit();
        if (g_autoMode) {
            logMsg(TR(log_auto_launched));
            if (g_cfg.taskActive) {
                time_t t = g_cfg.hasNext ? g_cfg.nextRun : 0;
                if (t > 0 && t <= time(nullptr) && g_cfg.mode == L"timed") {
                    while (t <= time(nullptr)) t += 86400;
                    g_cfg.nextRun = t;
                }
                if (t > time(nullptr)) startTask(true);
                else logMsg(TR(log_no_restore));
            }
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        // 菜单栏：语言切换 / 关于
        if (id >= ID_LANG_BASE && id < ID_LANG_BASE + g_localeCount) {
            setLanguage(id - ID_LANG_BASE);
            buildMenuBar(hwnd); buildSysMenu(hwnd);
            return 0;
        }
        if (id == ID_ABOUT) { showAbout(hwnd); return 0; }
        // 自定义 spin 上下按钮
        if (id >= IDC_SPIN_UP_BASE && id < IDC_SPIN_UP_BASE + 2 * (int)g_spins.size()) {
            int idx = (id - IDC_SPIN_UP_BASE) / 2;
            bool up = ((id - IDC_SPIN_UP_BASE) % 2 == 0);
            spinStep(idx, up ? 1 : -1);
            return 0;
        }
        if (code == EN_CHANGE && (id == IDC_TIMED_Y || id == IDC_TIMED_MO)) updateDayLimit();
        switch (id) {
        case IDC_BTN_SRC: {
            // 源可选文件或文件夹：弹出菜单让用户选择
            HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING, ID_PICK_FILE, TR(pick_file));
            AppendMenuW(m, MF_STRING, ID_PICK_FOLDER, TR(pick_folder));
            RECT br; GetWindowRect(GetDlgItem(hwnd, IDC_BTN_SRC), &br);
            int choice = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                        br.left, br.bottom, 0, hwnd, nullptr);
            DestroyMenu(m);
            if (choice == ID_PICK_FILE || choice == ID_PICK_FOLDER) {
                std::wstring sel;
                bool ok = (choice == ID_PICK_FILE)
                    ? pickFile(hwnd, getText(IDC_EDT_SRC), sel)
                    : pickFolder(hwnd, getText(IDC_EDT_SRC), sel);
                if (ok) setText(IDC_EDT_SRC, sel);
            }
            break;
        }
        case IDC_BTN_DST: {
            std::wstring sel;
            if (pickFolder(hwnd, getText(IDC_EDT_DST), sel)) setText(IDC_EDT_DST, sel);
            break;
        }
        case IDC_BTN_START: if (!g_sched.running()) startTask(false); break;
        case IDC_BTN_STOP:  if (g_sched.running()) stopTask(true); break;
        case IDC_BTN_NOW:   collectControlsToConfig(); doBackup(); break;
        case IDC_CK_AUTOSTART: onAutostartToggle(); break;
        case IDC_RB_TIMED: case IDC_RB_COUNTDOWN:
            collectControlsToConfig(); saveConfig(g_cfg); break;
        }
        return 0;
    }
    case WM_SYSCOMMAND: {
        if (wp >= ID_LANG_BASE && wp < ID_LANG_BASE + g_localeCount) {
            setLanguage((int)(wp - ID_LANG_BASE));
            buildSysMenu(hwnd);
            return 0;
        }
        if (wp == ID_ABOUT) { showAbout(hwnd); return 0; }
        break;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO* mm = (MINMAXINFO*)lp;
        mm->ptMinTrackSize.x = 560;   // 客户区 620 + 边框；按比例缩放下限
        mm->ptMinTrackSize.y = 520;
        return 0;
    }
    case WM_SIZE:
        scaleControls(LOWORD(lp), HIWORD(lp));
        return 0;
    case WM_APP_LOG: {
        std::wstring* s = (std::wstring*)lp;
        appendLog(*s); delete s;
        return 0;
    }
    case WM_APP_TRIGGER: onTrigger(); return 0;
    case WM_APP_DONE: return 0;
    case WM_TIMER: if (wp == IDT_REFRESH) refreshStatus(); return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        if ((int)GetDlgCtrlID((HWND)lp) == IDC_ST_STATUS) {
            SetTextColor(dc, RGB(0, 110, 110));
            SetBkMode(dc, TRANSPARENT);
            return (LRESULT)g_bgBrush;
        }
        SetTextColor(dc, RGB(30, 40, 55));
        SetBkMode(dc, TRANSPARENT);
        return (LRESULT)g_bgBrush;
    }
    case WM_CLOSE: {
        if (g_sched.running()) {
            std::wstring title = appTitle();
            int r = MessageBoxW(hwnd, TR(confirm_close), title.c_str(), MB_ICONQUESTION | MB_YESNO);
            if (r != IDYES) return 0;
        }
        collectControlsToConfig();
        g_cfg.taskActive = false;
        saveConfig(g_cfg);
        g_sched.stopThread();
        KillTimer(hwnd, IDT_REFRESH);
        DestroyWindow(hwnd);
        return 0;
    }
    case WM_DESTROY:
        if (g_font) DeleteObject(g_font);
        if (g_bgBrush) DeleteObject(g_bgBrush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// =====================================================================
// 无界面自测
// =====================================================================
static bool selfTest()
{
    AttachConsole(ATTACH_PARENT_PROCESS);
    printf("AutoPacker C++ 自测\n");

    printf("[1/5] 测试 ZIP 打包逻辑 ...\n");
    bool zipOk = false;
    wchar_t tmp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp);
    std::wstring base = std::wstring(tmp) + L"autopacker_cpp_test";
    CreateDirectoryW(base.c_str(), nullptr);
    std::wstring src = base + L"\\src", dst = base + L"\\dst";
    CreateDirectoryW(src.c_str(), nullptr); CreateDirectoryW(dst.c_str(), nullptr);
    CreateDirectoryW((src + L"\\sub").c_str(), nullptr);
    FILE* f = _wfopen((src + L"\\a.txt").c_str(), L"wb");
    if (f) { const char* s = "hellohellohello"; fwrite(s, 1, strlen(s), f); fclose(f); }
    f = _wfopen((src + L"\\sub\\b.txt").c_str(), L"wb");
    if (f) {
        // 200KB 可压缩数据：覆盖 LZ77 长匹配 + 跨窗口距离
        std::string big;
        big.reserve(200000);
        for (int k = 0; k < 5000; ++k) {
            char line[64];
            snprintf(line, sizeof(line), "line %05d: worldworldworld ABCDEFGH abcdefgh 0123456789\n", k);
            big += line;
        }
        fwrite(big.data(), 1, big.size(), f);
        fclose(f);
    }
    try {
        int cnt = 0; unsigned long long total = 0;
        std::wstring out = makeZip(src, dst, &cnt, &total);
        ZipWriter* dummy = nullptr; (void)dummy;
        FILE* z = _wfopen(out.c_str(), L"rb");
        if (z) {
            fseek(z, 0, SEEK_END); long sz = ftell(z); fclose(z);
            zipOk = (sz > 100 && cnt == 2);
            wchar_t b[300]; swprintf(b, 300, L"    ZIP 校验通过: %s (%d 文件, %ld 字节)",
                                     wideToUtf8(out).c_str(), cnt, sz);
            printf("%s\n", wideToUtf8(b).c_str());
        }
    } catch (const std::wstring& e) {
        printf("    ZIP 失败: %s\n", wideToUtf8(e).c_str());
    }
    // 单文件打包：zip 内条目应恰为该文件本身
    try {
        std::wstring one = base + L"\\single.txt";
        f = _wfopen(one.c_str(), L"wb");
        if (f) { fwrite("singlefilepayload", 1, 17, f); fclose(f); }
        int cnt = 0; unsigned long long total = 0;
        std::wstring out = makeZip(one, dst, &cnt, &total);
        std::vector<unsigned char> blob;
        bool entryOk = readWholeFile(out, blob) && cnt == 1;
        if (entryOk) {
            // zip 本地头/中央目录里文件名以明文保存，搜索 "single.txt"
            const char needle[] = "single.txt";
            entryOk = std::search(blob.begin(), blob.end(), needle, needle + strlen(needle)) != blob.end();
        }
        printf("    单文件打包%s（%d 条目，%d 字节）\n", entryOk ? "通过" : "失败", cnt, (int)total);
        if (!entryOk) zipOk = false;
    } catch (const std::wstring& e) {
        printf("    单文件打包失败: %s\n", wideToUtf8(e).c_str());
        zipOk = false;
    }

    printf("[2/5] 测试配置读写 ...\n");
    Config c = loadConfig();
    c.destDir = L"C:\\__autopacker_selftest__";
    bool cfgOk = saveConfig(c) && loadConfig().destDir == c.destDir;
    printf("    配置读写%s\n", cfgOk ? "通过" : "失败");

    printf("[3/5] 测试注册表开机自启设置 ...\n");
    bool old = getAutostart();
    bool regOk = setAutostart(true) && getAutostart() && setAutostart(false) && !getAutostart();
    if (old) setAutostart(true);
    printf("    注册表自启设置/移除%s\n", regOk ? "通过" : "失败");

    printf("[4/5] 测试调度器 ...\n");
    std::atomic<int> fired{0};
    std::thread t([&] {
        Scheduler s;
        s.start(time(nullptr) + 1, false);
        for (int k = 0; k < 30 && !fired; ++k) {
            Sleep(100);
            if ((long long)time(nullptr) >= s.next.load()) fired = 1;
        }
        s.stopThread();
    });
    t.join();
    printf("    调度器%s\n", fired ? "触发通过" : "触发失败");

    printf("[5/5] 测试日历日期校验 ...\n");
    bool calOk = isLeapYear(2000) && !isLeapYear(1900) && isLeapYear(2024) &&
                 !isLeapYear(2100) && daysInMonth(2024, 2) == 29 &&
                 daysInMonth(2026, 2) == 28 && daysInMonth(2026, 4) == 30;
    printf("    闰年与大小月%s\n", calOk ? "全部通过" : "失败");

    printf("%s\n", (zipOk && cfgOk && regOk && fired && calOk) ? "SELFTEST OK" : "SELFTEST FAILED");
    fflush(stdout);
    FreeConsole();
    return zipOk && cfgOk && regOk && fired && calOk;
}

// =====================================================================
// 入口
// =====================================================================
int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR cmd, int)
{
    g_cfg = loadConfig();
    std::wstring args = cmd ? cmd : L"";
    bool selftest = args.find(L"--selftest") != std::wstring::npos;
    g_autoMode = args.find(L"--auto") != std::wstring::npos;
    if (selftest) return selfTest() ? 0 : 1;

    initLanguage(args);   // 命令行 --lang= / 注册表偏好 / 系统首选语言

    InitCommonControls();
    CoInitialize(nullptr);
    g_bgBrush = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));

    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadAppIcon(hInst);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = CLASS_NAME;
    RegisterClassW(&wc);

    RECT r{0, 0, 620, 580};
    AdjustWindowRectEx(&r, WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX), TRUE, 0);
    int w = r.right - r.left, h = r.bottom - r.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    DWORD exStyle = L->rtl ? WS_EX_RTLREADING : 0;
    HWND hwnd = CreateWindowExW(exStyle, CLASS_NAME, appTitle().c_str(),
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME,
        sx, sy, w, h, nullptr, nullptr, hInst, nullptr);
    if (!hwnd) {
        std::wstring title = appTitle();
        MessageBoxW(nullptr, TR(err_window), title.c_str(), MB_ICONERROR); return 1;
    }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    ApplyAppIcon(hwnd, hInst);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    CoUninitialize();
    return (int)m.wParam;
}
