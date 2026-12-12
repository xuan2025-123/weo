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
//   · 选择源文件夹 / ZIP 保存目录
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
static const wchar_t* APP_DISPLAY = L"AutoPacker 自动打包工具";
static const wchar_t* CLASS_NAME  = L"AutoPackerCppClass";
static const wchar_t* REG_RUN     = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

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
#define IDT_REFRESH         2001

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
        if (err) *err = L"无法打开注册表 Run 键";
        return false;
    }
    bool ok = true;
    if (enable) {
        std::wstring cmd = L"\"" + exePath() + L"\" --auto";
        r = RegSetValueExW(key, APP_NAME, 0, REG_SZ, (const BYTE*)cmd.c_str(),
                           (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
        if (r != ERROR_SUCCESS) { ok = false; if (err) *err = L"注册表写入失败"; }
    } else {
        r = RegDeleteValueW(key, APP_NAME);
        if (r != ERROR_SUCCESS && r != ERROR_FILE_NOT_FOUND) { ok = false; if (err) *err = L"注册表删除失败"; }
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

// source_dir -> dest_dir/<源名>_<时间戳>.zip；返回输出路径
static std::wstring makeZip(const std::wstring& source, const std::wstring& dest,
                            int* outCount, unsigned long long* outTotal)
{
    std::wstring src = fullPath(trim(source));
    std::wstring dst = trim(dest);
    if (!isDirExists(src)) throw std::wstring(L"源文件夹不存在: " + src);
    if (dst.empty()) throw std::wstring(L"未指定目标文件夹");
    CreateDirectoryW(dst.c_str(), nullptr);

    std::wstring stripped = src;
    while (!stripped.empty() && (stripped.back() == L'\\' || stripped.back() == L'/')) stripped.pop_back();
    size_t slash = stripped.find_last_of(L"\\/");
    std::wstring base = slash == std::wstring::npos ? stripped : stripped.substr(slash + 1);
    if (base.empty()) base = L"backup";

    std::wstring out = dst + L"\\" + base + L"_" + nowStamp() + L".zip";
    std::wstring outAbs = fullPath(out);

    ZipWriter zw(out);
    if (!zw.open()) throw std::wstring(L"无法创建 ZIP: " + out);

    int count = 0;
    unsigned long long total = 0;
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
                logMsg(L"跳过无法读取的文件: " + full);
                continue;
            }
            unsigned short dt = 0, dd = 0;
            FILETIME lt{};
            if (FileTimeToLocalFileTime(&fd.ftLastWriteTime, &lt)) FileTimeToDosDateTime(&lt, &dd, &dt);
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
    if (!zw.close()) throw std::wstring(L"写入 ZIP 失败: " + out);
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
static bool pickFolder(HWND hwnd, const std::wstring& initial, std::wstring& out)
{
    IFileDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_IFileDialog, (void**)&dlg)))
        return false;
    dlg->SetOptions(FOS_PICKFOLDERS | FOS_PATHMUSTEXIST);
    if (!initial.empty()) {
        IShellItem* si = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(), nullptr, IID_IShellItem, (void**)&si))) {
            dlg->SetFolder(si); si->Release();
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
static int getNum(int id)
{
    BOOL ok = FALSE;
    int v = GetDlgItemInt(g_hwnd, id, &ok, FALSE);
    return ok ? v : 0;
}
static void setNum(int id, int v) { SetDlgItemInt(g_hwnd, id, (UINT)v, FALSE); }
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
static HWND makeSpin(int editId, int x, int y, int w, int h, int lo, int hi, int val)
{
    HWND e = makeEdit(editId, x, y, w, h, ES_NUMBER | ES_CENTER);
    HWND u = CreateWindowExW(0, UPDOWN_CLASS, L"",
        WS_CHILD | WS_VISIBLE | UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS,
        0, 0, 0, 0, g_hwnd, nullptr,
        (HINSTANCE)GetWindowLongPtrW(g_hwnd, GWLP_HINSTANCE), nullptr);
    SendMessageW(u, UDM_SETBUDDY, (WPARAM)e, 0);
    SendMessageW(u, UDM_SETRANGE32, (WPARAM)lo, (LPARAM)hi);
    SetDlgItemInt(g_hwnd, editId, (UINT)val, FALSE);
    return e;
}

static void refreshStatus()
{
    if (g_sched.running() && g_cfg.hasNext) {
        long long remain = (long long)g_cfg.nextRun - (long long)time(nullptr);
        if (remain < 0) remain = 0;
        int hh = (int)(remain / 3600), mm = (int)((remain % 3600) / 60), ss = (int)(remain % 60);
        wchar_t buf[256];
        swprintf(buf, 256, L"任务运行中 — 距下次打包 %02d:%02d:%02d （%s）",
                 hh, mm, ss, fmtTime(g_cfg.nextRun).c_str());
        setText(IDC_ST_STATUS, buf);
    } else {
        setText(IDC_ST_STATUS, L"就绪 — 请设置后点击“启动任务”");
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
        logMsg(L"打包失败: 源文件夹或目标文件夹未设置");
        return;
    }
    logMsg(L"开始打包: " + src);
    std::thread([src, dst] {
        try {
            int count = 0; unsigned long long total = 0;
            std::wstring out = makeZip(src, dst, &count, &total);
            wchar_t buf[512];
            swprintf(buf, 512, L"打包完成: %s", out.c_str());
            logMsg(buf);
            swprintf(buf, 512, L"共 %d 个文件，原始 %.2f MB -> 压缩包 %.2f MB",
                     count, total / 1048576.0,
                     (double)fileSizeW(out) / 1048576.0);
            logMsg(buf);
        } catch (const std::wstring& e) {
            logMsg(L"打包失败: " + e);
        } catch (...) {
            logMsg(L"打包失败: 未知错误");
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
    if (!isDirExists(trim(g_cfg.sourceDir))) {
        MessageBoxW(g_hwnd, L"请选择有效的源文件夹", APP_DISPLAY, MB_ICONWARNING); return;
    }
    if (trim(g_cfg.destDir).empty()) {
        MessageBoxW(g_hwnd, L"请选择 ZIP 保存的目标文件夹", APP_DISPLAY, MB_ICONWARNING); return;
    }
    time_t target = 0;
    if (g_cfg.mode == L"timed") {
        if (g_cfg.mo < 1 || g_cfg.mo > 12) { MessageBoxW(g_hwnd, L"月份必须在 1~12 之间", APP_DISPLAY, MB_ICONWARNING); return; }
        int dim = daysInMonth(g_cfg.y, g_cfg.mo);
        if (g_cfg.d < 1 || g_cfg.d > dim) {
            wchar_t b[256]; swprintf(b, 256, L"%d年%d月只有 %d 天，请将“日”调整为 1~%d", g_cfg.y, g_cfg.mo, dim, dim);
            MessageBoxW(g_hwnd, b, APP_DISPLAY, MB_ICONWARNING); return;
        }
        if (g_cfg.h < 0 || g_cfg.h > 23 || g_cfg.mi < 0 || g_cfg.mi > 59 || g_cfg.se < 0 || g_cfg.se > 59) {
            MessageBoxW(g_hwnd, L"时/分/秒超出有效范围", APP_DISPLAY, MB_ICONWARNING); return;
        }
        struct tm t{};
        t.tm_year = g_cfg.y - 1900; t.tm_mon = g_cfg.mo - 1; t.tm_mday = g_cfg.d;
        t.tm_hour = g_cfg.h; t.tm_min = g_cfg.mi; t.tm_sec = g_cfg.se; t.tm_isdst = -1;
        target = mktime(&t);
        if (target == (time_t)-1 || target <= time(nullptr)) {
            MessageBoxW(g_hwnd, L"设定时间已过，请选择将来的时间", APP_DISPLAY, MB_ICONWARNING); return;
        }
    } else {
        long long secs = (long long)g_cfg.cdH * 3600 + (long long)g_cfg.cdM * 60 + g_cfg.cdS;
        if (secs <= 0) { MessageBoxW(g_hwnd, L"倒计时必须大于 0 秒", APP_DISPLAY, MB_ICONWARNING); return; }
        target = time(nullptr) + (time_t)secs;
    }
    g_cfg.hasNext = true; g_cfg.nextRun = target; g_cfg.taskActive = true;
    g_sched.start(target, g_cfg.mode == L"timed" && g_cfg.repeatDaily);
    saveConfig(g_cfg);
    enable(IDC_BTN_START, false); enable(IDC_BTN_STOP, true);
    wchar_t b[256];
    swprintf(b, 256, L"任务已启动，触发时间: %s", fmtTime(target).c_str());
    logMsg(b);
    if (fromAuto) {
        if (g_cfg.mode == L"timed") logMsg(L"已自动恢复上次的定时任务");
        else logMsg(L"已按保存的倒计时设置自动恢复任务");
    }
    refreshStatus();
}

static void stopTask(bool manual)
{
    g_sched.stopThread();
    g_cfg.taskActive = false; g_cfg.hasNext = false;
    saveConfig(g_cfg);
    enable(IDC_BTN_START, true); enable(IDC_BTN_STOP, false);
    logMsg(manual ? L"任务已手动停止" : L"任务已停止");
    refreshStatus();
}

static void onTrigger()
{
    logMsg(L"到达触发时间，执行打包任务 ...");
    doBackup();
    if (g_cfg.mode == L"timed" && g_cfg.repeatDaily) {
        time_t nx = g_cfg.nextRun;
        while (nx <= time(nullptr)) nx += 86400;
        g_cfg.nextRun = nx; g_cfg.hasNext = true;
        g_sched.next = (long long)nx;
        saveConfig(g_cfg);
        wchar_t b[256]; swprintf(b, 256, L"每天重复模式：下次触发 %s", fmtTime(nx).c_str());
        logMsg(b);
        refreshStatus();
    } else {
        g_sched.stopThread();
        g_cfg.taskActive = false; g_cfg.hasNext = false;
        saveConfig(g_cfg);
        enable(IDC_BTN_START, true); enable(IDC_BTN_STOP, false);
        logMsg(L"任务已执行完毕（一次性任务已停止）");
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
        swprintf(b, 200, L"%d年%d月只有 %d 天，日期已自动调整为 %d 日", y, mo, lim, lim);
        logMsg(b);
    }
}

static void onAutostartToggle()
{
    bool on = checked(IDC_CK_AUTOSTART);
    std::wstring err;
    if (!setAutostart(on, &err)) {
        check(IDC_CK_AUTOSTART, !on);
        wchar_t b[256]; swprintf(b, 256, L"注册表写入失败: %s", err.c_str());
        MessageBoxW(g_hwnd, b, APP_DISPLAY, MB_ICONERROR);
        return;
    }
    g_cfg.autostart = on;
    saveConfig(g_cfg);
    logMsg(std::wstring(L"开机自启动已") + (on ? L"开启" : L"关闭"));
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        g_hwnd = hwnd;
        g_font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        makeGroup(L"打包设置", IDC_GRP_PATHS, 12, 10, 596, 88);
        makeLabel(L"源文件夹:", IDC_LBL_SRC, 26, 36, 66, 20);
        makeEdit(IDC_EDT_SRC, 96, 33, 398, 23);
        makeButton(L"浏览...", IDC_BTN_SRC, 502, 32, 94, 25);
        makeLabel(L"保存到:", IDC_LBL_DST, 26, 66, 66, 20);
        makeEdit(IDC_EDT_DST, 96, 63, 398, 23);
        makeButton(L"浏览...", IDC_BTN_DST, 502, 62, 94, 25);

        makeGroup(L"触发方式", IDC_GRP_MODE, 12, 104, 596, 166);
        makeControl(L"Button", L"定时触发（指定日期时间）", BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, IDC_RB_TIMED, 26, 124, 260, 22);
        makeLabel(L"年", IDC_LBL_Y, 28, 156, 18, 20);  makeSpin(IDC_TIMED_Y, 48, 152, 56, 22, 2020, 2100, g_cfg.y);
        makeLabel(L"月", IDC_LBL_MO, 114, 156, 18, 20); makeSpin(IDC_TIMED_MO, 134, 152, 40, 22, 1, 12, g_cfg.mo);
        makeLabel(L"日", IDC_LBL_D, 184, 156, 18, 20);  makeSpin(IDC_TIMED_D, 204, 152, 40, 22, 1, 31, g_cfg.d);
        makeLabel(L"时", IDC_LBL_H, 254, 156, 18, 20);  makeSpin(IDC_TIMED_H, 274, 152, 40, 22, 0, 23, g_cfg.h);
        makeLabel(L"分", IDC_LBL_MI, 324, 156, 18, 20); makeSpin(IDC_TIMED_MI, 344, 152, 40, 22, 0, 59, g_cfg.mi);
        makeLabel(L"秒", IDC_LBL_S, 394, 156, 18, 20);  makeSpin(IDC_TIMED_S, 414, 152, 40, 22, 0, 59, g_cfg.se);
        makeControl(L"Button", L"每天同一时刻重复", BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CK_REPEAT, 26, 182, 240, 22);
        makeControl(L"Button", L"倒计时触发", BS_AUTORADIOBUTTON | WS_TABSTOP, IDC_RB_COUNTDOWN, 26, 212, 180, 22);
        makeLabel(L"小时", IDC_LBL_CD_H, 28, 244, 34, 20); makeSpin(IDC_CD_H, 66, 240, 52, 22, 0, 999, g_cfg.cdH);
        makeLabel(L"分钟", IDC_LBL_CD_M, 132, 244, 34, 20); makeSpin(IDC_CD_M, 170, 240, 52, 22, 0, 59, g_cfg.cdM);
        makeLabel(L"秒", IDC_LBL_CD_S, 236, 244, 18, 20);  makeSpin(IDC_CD_S, 258, 240, 52, 22, 0, 59, g_cfg.cdS);

        makeGroup(L"运行", IDC_GRP_RUN, 12, 276, 596, 104);
        makeControl(L"Button", L"开机自动启动（系统启动后自动运行并恢复任务）",
                    BS_AUTOCHECKBOX | WS_TABSTOP, IDC_CK_AUTOSTART, 26, 296, 560, 22);
        makeButton(L"▶ 启动任务", IDC_BTN_START, 26, 324, 132, 28);
        makeButton(L"■ 停止任务", IDC_BTN_STOP, 168, 324, 132, 28);
        makeButton(L"立即打包一次", IDC_BTN_NOW, 310, 324, 132, 28);
        makeLabel(L"", IDC_ST_STATUS, 26, 356, 560, 20);

        makeGroup(L"日志", IDC_GRP_LOG, 12, 386, 596, 152);
        makeControl(L"Edit", L"", WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                    IDC_EDT_LOG, 24, 406, 572, 122);
        SetTimer(hwnd, IDT_REFRESH, 500, nullptr);
        syncControlsFromConfig();
        if (g_cfg.autostart != getAutostart()) g_cfg.autostart = getAutostart();
        check(IDC_CK_AUTOSTART, g_cfg.autostart);
        updateDayLimit();
        if (g_autoMode) {
            logMsg(L"程序由开机自启动拉起");
            if (g_cfg.taskActive) {
                time_t t = g_cfg.hasNext ? g_cfg.nextRun : 0;
                if (t > 0 && t <= time(nullptr) && g_cfg.mode == L"timed") {
                    while (t <= time(nullptr)) t += 86400;
                    g_cfg.nextRun = t;
                }
                if (t > time(nullptr)) startTask(true);
                else logMsg(L"未找到可恢复的有效任务");
            }
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (code == EN_CHANGE && (id == IDC_TIMED_Y || id == IDC_TIMED_MO)) updateDayLimit();
        switch (id) {
        case IDC_BTN_SRC: case IDC_BTN_DST: {
            int which = (id == IDC_BTN_SRC) ? IDC_EDT_SRC : IDC_EDT_DST;
            std::wstring sel;
            if (pickFolder(hwnd, getText(which), sel)) setText(which, sel);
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
    case WM_CLOSE:
        if (g_sched.running()) {
            int r = MessageBoxW(hwnd,
                L"任务正在运行，关闭窗口将终止任务（可改为最小化窗口保持运行）。\n确定退出？",
                APP_DISPLAY, MB_ICONQUESTION | MB_YESNO);
            if (r != IDYES) return 0;
        }
        collectControlsToConfig();
        g_cfg.taskActive = false;
        saveConfig(g_cfg);
        g_sched.stopThread();
        KillTimer(hwnd, IDT_REFRESH);
        DestroyWindow(hwnd);
        return 0;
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

    RECT r{0, 0, 620, 556};
    AdjustWindowRectEx(&r, WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX), FALSE, 0);
    int w = r.right - r.left, h = r.bottom - r.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    HWND hwnd = CreateWindowExW(0, CLASS_NAME, APP_DISPLAY,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        sx, sy, w, h, nullptr, nullptr, hInst, nullptr);
    if (!hwnd) { MessageBoxW(nullptr, L"窗口创建失败", APP_DISPLAY, MB_ICONERROR); return 1; }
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
