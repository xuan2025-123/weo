#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

// 右键菜单管理工具 - C++ native Win32 重写版
// 对应原 Python (tkinter + winreg + ctypes) 版本的功能：
//   · 扫描 8 类右键菜单注册表位置
//   · 删除前自动备份（JSON，存于 %APPDATA%\ContextMenuManager\backup.json）
//   · 已删除列表可恢复 / 彻底删除 / 导入导出备份
//   · 解析菜单项友好显示名（MUIVerb / 字符串资源 / 文件版本信息）
// 零外部运行时依赖：静态链接 Win32 API。
// Build: g++ -std=c++17 -O2 -mwindows -static 右键菜单管理.cpp -o 右键菜单管理_cpp.exe
//         -lcomctl32 -lshell32 -lshlwapi -lole32 -lversion

#include <windows.h>
#include "appicon.h"
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <objbase.h>
#include <versionhelpers.h>

#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cwchar>

#ifndef LVS_EX_DOUBLEBUFFER
#define LVS_EX_DOUBLEBUFFER 0x00010000
#endif

// ---------------------------------------------------------------- 控件 ID
#define ID_CAT_FILE      1001   // 文件
#define ID_CAT_DIR       1002   // 文件夹
#define ID_CAT_BG        1003   // 文件夹背景
#define ID_CAT_ALL       1004   // 所有对象
#define ID_CAT_DRIVE     1005   // 驱动器
#define ID_CAT_MENUEXT   1006   // IE 菜单扩展
#define ID_BTN_SCAN      1010
#define ID_BTN_DEL       1011
#define ID_BTN_DELALL    1012
#define ID_BTN_RESTORE   1013
#define ID_BTN_PURGE     1014
#define ID_BTN_CLEAR     1015
#define ID_BTN_EXPORT    1016
#define ID_BTN_IMPORT    1017
#define ID_LIST_CURRENT  1020
#define ID_LIST_DELETED  1021
#define ID_STATUS        1022
#define ID_SEARCH        1025
#define ID_SEARCH_LABEL  1026
#define ID_PRIV_LABEL    1023
#define ID_TAB           1024
#define WM_RELOAD_LIST   (WM_APP + 1)
#define WM_APPEND_ITEM   (WM_APP + 2)

static const wchar_t* CLASS_NAME = L"ContextMenuMgrCppClass";

// ---------------------------------------------------------------- 数据结构

// 一个注册表值
struct RegValue {
    std::wstring name;
    DWORD type = 0;
    std::wstring strData;     // REG_SZ / REG_EXPAND_SZ
    std::vector<BYTE> binData; // REG_BINARY
    DWORD dwordData = 0;
    bool operator==(const RegValue& o) const {
        return name == o.name && type == o.type && strData == o.strData &&
               binData == o.binData && dwordData == o.dwordData;
    }
};

// 备份中保存的子树
struct RegSubKey {
    std::wstring name;
    std::vector<RegValue> values;
    std::vector<RegSubKey> children;
};

// 一个右键菜单项
struct MenuItem {
    std::wstring id;          // 唯一标识
    std::wstring display;     // 友好显示名
    std::wstring regRoot;     // 根键名，如 HKEY_CLASSES_ROOT
    std::wstring regPath;     // 完整路径（不含子键名）
    std::wstring subKeyName;  // 子键名（菜单项本身）
    std::wstring clsid;       // ContextMenuHandlers 里的 CLSID
    std::wstring deletedAt;   // 删除时间
    RegSubKey backup;         // 删除前的完整子树备份
    bool fromHandler = false; // 来自 shellex\ContextMenuHandlers
};

static std::vector<MenuItem> g_current;   // 当前扫描到的菜单项
static std::vector<MenuItem> g_deleted;   // 已删除（可恢复）
static HINSTANCE g_hInst = nullptr;
static HWND g_hwnd = nullptr;
static HWND g_hListCur = nullptr;
static HWND g_hListDel = nullptr;
static HWND g_hStatus = nullptr;
static HWND g_hSearch = nullptr;
static HWND g_hTab = nullptr;
static HFONT g_font = nullptr;
static HFONT g_fontBold = nullptr;
static int g_dpi = 96;
static bool g_isAdmin = false;

// ---------------------------------------------------------------- 工具函数

static std::wstring Utf8ToWide(const char* s)
{
    if (!s) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 1) return L"";
    std::wstring w(n - 1, 0);
    MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n);
    return w;
}

static std::wstring FormatTimeNow()
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t buf[64];
    swprintf_s(buf, L"%04d-%02d-%02d %02d:%02d:%02d",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

static void SetStatus(const std::wstring& text)
{
    SetWindowTextW(g_hStatus, text.c_str());
}

// 去掉显示名里的 & 加速键标记与不可见字符
static std::wstring CleanDisplayName(const std::wstring& in)
{
    std::wstring out;
    for (size_t i = 0; i < in.size(); ++i) {
        wchar_t ch = in[i];
        if (ch == L'&') continue;
        if (ch < 0x20 || ch == 0x7F) continue;
        out += ch;
    }
    // 去掉首尾空白
    size_t a = out.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = out.find_last_not_of(L" \t\r\n");
    return out.substr(a, b - a + 1);
}

// 读取文件版本信息中的 FileDescription
static std::wstring GetFileDescription(const std::wstring& path)
{
    std::wstring result;
    DWORD handle = 0;
    DWORD size = GetFileVersionInfoSizeW(path.c_str(), &handle);
    if (!size) return result;
    std::vector<BYTE> buf(size);
    if (!GetFileVersionInfoW(path.c_str(), handle, size, buf.data()))
        return result;
    VS_FIXEDFILEINFO* ffi = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(buf.data(), L"\\", (LPVOID*)&ffi, &len) || !ffi)
        return result;
    LPWSTR value = nullptr;
    UINT vlen = 0;
    // 优先简体中文(0804/04B0)，再退回英文，最后遍历所有语言
    if (VerQueryValueW(buf.data(), L"\\StringFileInfo\\080404b0\\FileDescription",
                       (LPVOID*)&value, &vlen) && value) {
        result = value;
    } else if (VerQueryValueW(buf.data(), L"\\StringFileInfo\\040904b0\\FileDescription",
                              (LPVOID*)&value, &vlen) && value) {
        result = value;
    } else {
        struct LANGANDCODEPAGE {
            WORD wLanguage;
            WORD wCodePage;
        }* p = nullptr;
        vlen = 0;
        if (VerQueryValueW(buf.data(), L"\\StringFileInfo", (LPVOID*)&p, &vlen) && p) {
            for (UINT i = 0; i < vlen / sizeof(LANGANDCODEPAGE); ++i) {
                wchar_t key[64];
                swprintf_s(key, L"\\StringFileInfo\\%04x%04x\\FileDescription",
                           p[i].wLanguage, p[i].wCodePage);
                if (VerQueryValueW(buf.data(), key, (LPVOID*)&value, &vlen) && value) {
                    result = value;
                    break;
                }
            }
        }
    }
    return CleanDisplayName(result);
}

// 从 DLL 的字符串资源中读取（用于 CLSID / 扩展名友好名）
static std::wstring LoadResourceString(const std::wstring& dllPath, int id)
{
    std::wstring result;
    HMODULE h = LoadLibraryExW(dllPath.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
    if (!h) return result;
    wchar_t buf[1024];
    int n = LoadStringW(h, id, buf, 1024);
    if (n > 0) result = buf;
    FreeLibrary(h);
    return result;
}

// 展开环境变量
static std::wstring ExpandEnv(const std::wstring& s)
{
    if (s.empty()) return s;
    DWORD need = ExpandEnvironmentStringsW(s.c_str(), nullptr, 0);
    if (!need) return s;
    std::wstring out(need, 0);
    ExpandEnvironmentStringsW(s.c_str(), &out[0], need);
    if (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

// ---------------------------------------------------------------- 注册表操作

static std::wstring RootName(HKEY hk)
{
    if (hk == HKEY_CLASSES_ROOT) return L"HKEY_CLASSES_ROOT";
    if (hk == HKEY_CURRENT_USER)  return L"HKEY_CURRENT_USER";
    if (hk == HKEY_LOCAL_MACHINE) return L"HKEY_LOCAL_MACHINE";
    if (hk == HKEY_USERS)         return L"HKEY_USERS";
    return L"HKEY_UNKNOWN";
}

// 根键的数值表示（与 Python 版一致：HKEY 常量被当作无符号 64 位整数写出）
static LONGLONG HiveValue(const std::wstring& name)
{
    if (name == L"HKEY_CLASSES_ROOT") return (LONGLONG)(LONG_PTR)HKEY_CLASSES_ROOT;
    if (name == L"HKEY_CURRENT_USER")  return (LONGLONG)(LONG_PTR)HKEY_CURRENT_USER;
    if (name == L"HKEY_LOCAL_MACHINE") return (LONGLONG)(LONG_PTR)HKEY_LOCAL_MACHINE;
    if (name == L"HKEY_USERS")         return (LONGLONG)(LONG_PTR)HKEY_USERS;
    return 0;
}

static HKEY RootFromValue(LONGLONG v)
{
    LONG_PTR p = (LONG_PTR)v;
    if (p == (LONG_PTR)HKEY_CLASSES_ROOT) return HKEY_CLASSES_ROOT;
    if (p == (LONG_PTR)HKEY_CURRENT_USER)  return HKEY_CURRENT_USER;
    if (p == (LONG_PTR)HKEY_LOCAL_MACHINE) return HKEY_LOCAL_MACHINE;
    if (p == (LONG_PTR)HKEY_USERS)         return HKEY_USERS;
    return nullptr;
}

static HKEY RootFromName(const std::wstring& name)
{
    if (name == L"HKEY_CLASSES_ROOT") return HKEY_CLASSES_ROOT;
    if (name == L"HKEY_CURRENT_USER")  return HKEY_CURRENT_USER;
    if (name == L"HKEY_LOCAL_MACHINE") return HKEY_LOCAL_MACHINE;
    if (name == L"HKEY_USERS")         return HKEY_USERS;
    return nullptr;
}

// 递归导出注册表键及其子键和值
static bool ExportKeyTree(HKEY hKey, RegSubKey& out)
{
    // 值
    for (DWORD i = 0;; ++i) {
        wchar_t name[512];
        DWORD nameLen = 512;
        DWORD type = 0;
        DWORD cb = 0;
        LONG r = RegEnumValueW(hKey, i, name, &nameLen, nullptr, &type, nullptr, &cb);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r != ERROR_SUCCESS) continue;
        RegValue v;
        v.name = nameLen ? name : L"";
        v.type = type;
        std::vector<BYTE> data(cb ? cb : 1);
        r = RegEnumValueW(hKey, i, name, &nameLen, nullptr, &type, data.data(), &cb);
        if (r != ERROR_SUCCESS) continue;
        if (type == REG_SZ || type == REG_EXPAND_SZ || type == REG_MULTI_SZ) {
            std::wstring s((LPCWSTR)data.data());
            if (type == REG_MULTI_SZ) {
                // 多字符串按 \0 分隔，去掉尾部空串
                while (!s.empty() && s.back() == L'\0') s.pop_back();
            }
            v.strData = s;
        } else if (type == REG_DWORD) {
            v.dwordData = *(DWORD*)data.data();
        } else {
            v.binData.assign(data.begin(), data.end());
        }
        out.values.push_back(v);
    }
    // 子键
    for (DWORD i = 0;; ++i) {
        wchar_t name[512];
        DWORD nameLen = 512;
        LONG r = RegEnumKeyExW(hKey, i, name, &nameLen, nullptr, nullptr,
                               nullptr, nullptr);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r != ERROR_SUCCESS) continue;
        RegSubKey sub;
        sub.name = name;
        HKEY hSub = nullptr;
        if (RegOpenKeyExW(hKey, name, 0, KEY_READ, &hSub) == ERROR_SUCCESS) {
            ExportKeyTree(hSub, sub);
            RegCloseKey(hSub);
        }
        out.children.push_back(sub);
    }
    return true;
}

// 递归删除注册表键（含所有子键）
static bool DeleteKeyTree(HKEY hParent, const std::wstring& subKey)
{
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(hParent, subKey.c_str(), 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return false;
    std::vector<std::wstring> subs;
    for (DWORD i = 0;; ++i) {
        wchar_t name[512];
        DWORD nameLen = 512;
        LONG r = RegEnumKeyExW(hKey, i, name, &nameLen, nullptr, nullptr, nullptr, nullptr);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r != ERROR_SUCCESS) continue;
        subs.push_back(name);
    }
    RegCloseKey(hKey);
    for (const auto& s : subs) DeleteKeyTree(hParent, subKey + L"\\" + s);
    LONG r = RegDeleteTreeW(hParent, subKey.c_str());
    if (r == ERROR_SUCCESS) return true;
    return RegDeleteKeyW(hParent, subKey.c_str()) == ERROR_SUCCESS;
}

// 从备份数据恢复注册表键
static bool RestoreKeyTree(HKEY hRoot, const std::wstring& path, const RegSubKey& node)
{
    HKEY hKey = nullptr;
    DWORD disp = 0;
    LONG r = RegCreateKeyExW(hRoot, path.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE,
                             KEY_WRITE, nullptr, &hKey, &disp);
    if (r != ERROR_SUCCESS) return false;
    for (const auto& v : node.values) {
        if (v.type == REG_SZ || v.type == REG_EXPAND_SZ) {
            RegSetValueExW(hKey, v.name.c_str(), 0, v.type,
                           (const BYTE*)v.strData.c_str(),
                           (DWORD)((v.strData.size() + 1) * sizeof(wchar_t)));
        } else if (v.type == REG_DWORD) {
            RegSetValueExW(hKey, v.name.c_str(), 0, v.type, (const BYTE*)&v.dwordData, 4);
        } else if (v.type == REG_MULTI_SZ) {
            std::wstring s = v.strData;
            if (s.empty() || s.back() != L'\0') s.push_back(L'\0');
            RegSetValueExW(hKey, v.name.c_str(), 0, v.type, (const BYTE*)s.c_str(),
                           (DWORD)(s.size() * sizeof(wchar_t)));
        } else if (!v.binData.empty()) {
            RegSetValueExW(hKey, v.name.c_str(), 0, v.type, v.binData.data(),
                           (DWORD)v.binData.size());
        }
    }
    RegCloseKey(hKey);
    for (const auto& child : node.children) {
        RestoreKeyTree(hRoot, path + L"\\" + child.name, child);
    }
    return true;
}

// ---------------------------------------------------------------- 极简 JSON
// 备份文件格式：
// { "version":1, "items":[ { "id":..., "display":..., "root":..., "path":...,
//                           "subkey":..., "clsid":..., "deleted_at":...,
//                           "handler":bool, "backup":{ "name":..., "values":[...],
//                                                     "children":[...] } } ] }

static std::wstring JsonEscape(const std::wstring& s)
{
    std::wstring out;
    for (wchar_t ch : s) {
        switch (ch) {
        case L'"':  out += L"\\\""; break;
        case L'\\': out += L"\\\\"; break;
        case L'\n': out += L"\\n";  break;
        case L'\r': out += L"\\r";  break;
        case L'\t': out += L"\\t";  break;
        default:
            if (ch < 0x20) {
                wchar_t buf[8];
                swprintf_s(buf, L"\\u%04x", (unsigned)ch);
                out += buf;
            } else {
                out += ch;
            }
        }
    }
    return out;
}

static std::wstring Base64Encode(const std::vector<BYTE>& data)
{
    static const char* tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::wstring out;
    size_t i = 0;
    while (i + 2 < data.size()) {
        DWORD v = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
        out += (wchar_t)tbl[(v >> 18) & 63];
        out += (wchar_t)tbl[(v >> 12) & 63];
        out += (wchar_t)tbl[(v >> 6) & 63];
        out += (wchar_t)tbl[v & 63];
        i += 3;
    }
    if (i + 1 == data.size()) {
        DWORD v = data[i] << 16;
        out += (wchar_t)tbl[(v >> 18) & 63];
        out += (wchar_t)tbl[(v >> 12) & 63];
        out += L"==";
    } else if (i + 2 == data.size()) {
        DWORD v = (data[i] << 16) | (data[i + 1] << 8);
        out += (wchar_t)tbl[(v >> 18) & 63];
        out += (wchar_t)tbl[(v >> 12) & 63];
        out += (wchar_t)tbl[(v >> 6) & 63];
        out += L'=';
    }
    return out;
}

static bool Base64Decode(const std::wstring& in, std::vector<BYTE>& out)
{
    int T[256];
    for (int i = 0; i < 256; ++i) T[i] = -1;
    const char* tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (int i = 0; i < 64; ++i) T[(unsigned char)tbl[i]] = i;
    DWORD buf = 0;
    int bits = 0;
    for (wchar_t ch : in) {
        if (ch == L'=' || ch == L'\n' || ch == L'\r' || ch == L' ') continue;
        int v = T[(unsigned char)ch];
        if (v < 0) continue;
        buf = (buf << 6) | (DWORD)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back((BYTE)((buf >> bits) & 0xFF));
        }
    }
    return true;
}

// ---- 极简 JSON 解析器（只支持我们需要的结构）----
namespace json {

struct Parser {
    const wchar_t* p;
    const wchar_t* end;

    void skipWs() { while (p < end && (*p == L' ' || *p == L'\t' || *p == L'\n' || *p == L'\r')) ++p; }
    bool match(wchar_t c) { skipWs(); if (p < end && *p == c) { ++p; return true; } return false; }
    bool parseString(std::wstring& out) {
        skipWs();
        if (p >= end || *p != L'"') return false;
        ++p;
        out.clear();
        while (p < end && *p != L'"') {
            if (*p == L'\\' && p + 1 < end) {
                ++p;
                switch (*p) {
                case L'n': out += L'\n'; break;
                case L'r': out += L'\r'; break;
                case L't': out += L'\t'; break;
                case L'b': out += L'\b'; break;
                case L'f': out += L'\f'; break;
                case L'u': {
                    if (p + 4 < end) {
                        wchar_t hex[5] = { p[1], p[2], p[3], p[4], 0 };
                        DWORD cp = (DWORD)wcstoul(hex, nullptr, 16);
                        p += 4;
                        // 代理对
                        if (cp >= 0xD800 && cp <= 0xDBFF && p + 6 < end &&
                            p[1] == L'\\' && p[2] == L'u') {
                            wchar_t hex2[5] = { p[3], p[4], p[5], p[6], 0 };
                            DWORD lo = (DWORD)wcstoul(hex2, nullptr, 16);
                            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                                p += 6;
                            }
                        }
                        // UTF-16 -> UTF-8
                        if (cp < 0x80) out += (wchar_t)cp;
                        else if (cp < 0x800) {
                            out += (wchar_t)(0xC0 | (cp >> 6));
                            out += (wchar_t)(0x80 | (cp & 0x3F));
                        } else if (cp < 0x10000) {
                            out += (wchar_t)(0xE0 | (cp >> 12));
                            out += (wchar_t)(0x80 | ((cp >> 6) & 0x3F));
                            out += (wchar_t)(0x80 | (cp & 0x3F));
                        } else {
                            out += (wchar_t)(0xF0 | (cp >> 18));
                            out += (wchar_t)(0x80 | ((cp >> 12) & 0x3F));
                            out += (wchar_t)(0x80 | ((cp >> 6) & 0x3F));
                            out += (wchar_t)(0x80 | (cp & 0x3F));
                        }
                        break;
                    }
                    break;
                }
                default: out += *p; break;
                }
                ++p;
            } else {
                out += *p++;
            }
        }
        if (p < end && *p == L'"') ++p;
        return true;
    }
    bool parseNumber(long long& out) {
        skipWs();
        bool neg = false;
        if (p < end && (*p == L'-' || *p == L'+')) { neg = (*p == L'-'); ++p; }
        long long v = 0;
        bool any = false;
        while (p < end && *p >= L'0' && *p <= L'9') { v = v * 10 + (*p - L'0'); ++p; any = true; }
        out = neg ? -v : v;
        return any;
    }
};

static bool ParseValue(Parser& ps, RegValue& v);
static bool ParseSubKey(Parser& ps, RegSubKey& node);

static bool ParseValue(Parser& ps, RegValue& v)
{
    ps.skipWs();
    if (ps.p >= ps.end) return false;
    if (*ps.p == L'{') {
        // 对象：{ "name":..., "type":..., "data":..., "dword":... }
        ++ps.p;
        std::wstring kind;
        while (true) {
            ps.skipWs();
            if (ps.p < ps.end && *ps.p == L'}') { ++ps.p; break; }
            std::wstring key;
            if (!ps.parseString(key)) return false;
            if (!ps.match(L':')) return false;
            if (key == L"name") { ps.parseString(v.name); }
            else if (key == L"type") { long long t = 0; ps.parseNumber(t); v.type = (DWORD)t; }
            else if (key == L"data") {
                std::wstring b64;
                ps.parseString(b64);
                Base64Decode(b64, v.binData);
            }
            else if (key == L"str") { ps.parseString(v.strData); }
            else if (key == L"dword") { long long d = 0; ps.parseNumber(d); v.dwordData = (DWORD)d; }
            else {
                // 跳过未知值
                RegValue tmp;
                if (!ParseValue(ps, tmp)) return false;
            }
            ps.skipWs();
            if (ps.p < ps.end && *ps.p == L',') { ++ps.p; continue; }
            if (ps.p < ps.end && *ps.p == L'}') { ++ps.p; break; }
            if (ps.p >= ps.end) return false;
        }
        return true;
    }
    if (*ps.p == L'"') { ps.parseString(v.strData); v.type = REG_SZ; return true; }
    long long n = 0;
    if (ps.parseNumber(n)) { v.dwordData = (DWORD)n; v.type = REG_DWORD; return true; }
    return false;
}

static bool ParseSubKey(Parser& ps, RegSubKey& node)
{
    ps.skipWs();
    if (ps.p >= ps.end || *ps.p != L'{') return false;
    ++ps.p;
    while (true) {
        ps.skipWs();
        if (ps.p < ps.end && *ps.p == L'}') { ++ps.p; break; }
        std::wstring key;
        if (!ps.parseString(key)) return false;
        if (!ps.match(L':')) return false;
        if (key == L"name") { ps.parseString(node.name); }
        else if (key == L"values") {
            if (!ps.match(L'[')) return false;
            while (true) {
                ps.skipWs();
                if (ps.p < ps.end && *ps.p == L']') { ++ps.p; break; }
                RegValue v;
                if (!ParseValue(ps, v)) return false;
                node.values.push_back(v);
                ps.skipWs();
                if (ps.p < ps.end && *ps.p == L',') { ++ps.p; continue; }
            }
        }
        else if (key == L"children") {
            if (!ps.match(L'[')) return false;
            while (true) {
                ps.skipWs();
                if (ps.p < ps.end && *ps.p == L']') { ++ps.p; break; }
                RegSubKey c;
                if (!ParseSubKey(ps, c)) return false;
                node.children.push_back(c);
                ps.skipWs();
                if (ps.p < ps.end && *ps.p == L',') { ++ps.p; continue; }
            }
        }
        else if (key == L"subkeys") {
            // Python 版格式：subkeys 是对象 { "名称": { ... } }
            if (!ps.match(L'{')) return false;
            while (true) {
                ps.skipWs();
                if (ps.p < ps.end && *ps.p == L'}') { ++ps.p; break; }
                std::wstring childName;
                if (!ps.parseString(childName)) return false;
                if (!ps.match(L':')) return false;
                RegSubKey c;
                if (!ParseSubKey(ps, c)) return false;
                c.name = childName;
                node.children.push_back(c);
                ps.skipWs();
                if (ps.p < ps.end && *ps.p == L',') { ++ps.p; continue; }
            }
        }
        else {
            RegValue tmp;
            if (!ParseValue(ps, tmp)) return false;
        }
        ps.skipWs();
        if (ps.p < ps.end && *ps.p == L',') { ++ps.p; continue; }
        if (ps.p < ps.end && *ps.p == L'}') { ++ps.p; break; }
        if (ps.p >= ps.end) return false;
    }
    return true;
}

} // namespace json

// ---------------------------------------------------------------- 备份存取

static std::wstring GetConfigDir()
{
    wchar_t* appdata = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appdata)))
        return L".";
    std::wstring dir = appdata;
    CoTaskMemFree(appdata);
    return dir;
}

static std::wstring GetBackupFile()
{
    std::wstring dir = GetConfigDir() + L"\\ContextMenuManager";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\backup.json";
}

// 把 UTF-16 字符串按 JSON 规范转义（\uXXXX），保证任何工具都能读
static std::wstring JsonEscapeUnicode(const std::wstring& s)
{
    std::wstring out;
    for (wchar_t ch : s) {
        if (ch == L'"') { out += L"\\\""; continue; }
        if (ch == L'\\') { out += L"\\\\"; continue; }
        if (ch >= 0x20 && ch < 0x7F) { out += ch; continue; }
        wchar_t buf[16];
        if (ch < 0x10000) {
            swprintf_s(buf, L"\\u%04x", (unsigned)ch);
        } else {
            DWORD cp = (DWORD)ch - 0x10000;
            swprintf_s(buf, L"\\u%04x\\u%04x",
                       0xD800 + (cp >> 10), 0xDC00 + (cp & 0x3FF));
        }
        out += buf;
    }
    return out;
}

static void DumpSubKey(const RegSubKey& node, std::wstring& out, int indent)
{
    std::wstring pad(indent * 2, L' ');
    out += pad + L"{\"name\":\"" + JsonEscapeUnicode(node.name) + L"\",\"values\":[";
    for (size_t i = 0; i < node.values.size(); ++i) {
        const RegValue& v = node.values[i];
        if (i) out += L",";
        out += L"{\"name\":\"" + JsonEscapeUnicode(v.name) + L"\",\"type\":" +
               std::to_wstring((long long)v.type) + L",\"data\":\"";
        if (v.type == REG_SZ || v.type == REG_EXPAND_SZ || v.type == REG_MULTI_SZ)
            out += JsonEscapeUnicode(v.strData);
        else if (v.type == REG_DWORD)
            out += std::to_wstring((long long)v.dwordData);
        else
            out += Base64Encode(v.binData);
        out += L"\"}";
    }
    out += L"],\"subkeys\":{";
    for (size_t i = 0; i < node.children.size(); ++i) {
        if (i) out += L",";
        out += L"\"" + JsonEscapeUnicode(node.children[i].name) + L"\":";
        DumpSubKey(node.children[i], out, indent + 1);
    }
    out += L"}}";
}

static bool SaveBackup(const std::wstring& path)
{
    std::wstring out = L"{\"version\":1,\"items\":[";
    for (size_t i = 0; i < g_deleted.size(); ++i) {
        const MenuItem& it = g_deleted[i];
        if (i) out += L",";
        // 字段命名与 Python 版保持一致，两个版本可互换备份文件
        out += L"{\"id\":\"" + JsonEscapeUnicode(it.id) + L"\",";
        out += L"\"name\":\"" + JsonEscapeUnicode(it.display) + L"\",";
        out += L"\"hive\":" + std::to_wstring((long long)(LONG_PTR)HiveValue(it.regRoot)) + L",";
        out += L"\"path\":\"" +
               JsonEscapeUnicode(it.regPath + L"\\" + it.subKeyName) + L"\",";
        out += L"\"kind\":\"" + std::wstring(it.fromHandler ? L"handler" : L"shell") + L"\",";
        out += L"\"deleted_at\":\"" + JsonEscapeUnicode(it.deletedAt) + L"\",";
        out += L"\"data\":";
        DumpSubKey(it.backup, out, 0);
        out += L"}";
    }
    out += L"]}";

    // UTF-8 写出
    int n = WideCharToMultiByte(CP_UTF8, 0, out.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string utf8(n ? n - 1 : 0, 0);
    if (n > 1) WideCharToMultiByte(CP_UTF8, 0, out.c_str(), -1, &utf8[0], n, nullptr, nullptr);
    utf8.resize(n ? n - 1 : 0);

    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    WriteFile(h, utf8.data(), (DWORD)utf8.size(), &written, nullptr);
    CloseHandle(h);
    return true;
}

static bool LoadBackup(const std::wstring& path)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD size = GetFileSize(h, nullptr);
    std::string data(size ? size : 1, 0);
    DWORD read = 0;
    ReadFile(h, &data[0], size, &read, nullptr);
    CloseHandle(h);
    data.resize(read);
    if (data.empty()) return false;

    int n = MultiByteToWideChar(CP_UTF8, 0, data.c_str(), -1, nullptr, 0);
    std::wstring w(n > 1 ? n - 1 : 0, 0);
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, data.c_str(), -1, &w[0], n);
    w.resize(n > 1 ? n - 1 : 0);

    json::Parser ps{ w.c_str(), w.c_str() + w.size() };
    ps.skipWs();
    if (!ps.match(L'{')) return false;

    g_deleted.clear();
    while (true) {
        ps.skipWs();
        if (ps.p < ps.end && *ps.p == L'}') { ++ps.p; break; }
        std::wstring key;
        if (!ps.parseString(key)) break;
        if (!ps.match(L':')) break;
        if (key == L"items") {
            if (!ps.match(L'[')) break;
            while (true) {
                ps.skipWs();
                if (ps.p < ps.end && *ps.p == L']') { ++ps.p; break; }
                // 单个 item
                ps.skipWs();
                if (ps.p >= ps.end || *ps.p != L'{') break;
                ++ps.p;
                MenuItem it;
                while (true) {
                    ps.skipWs();
                    if (ps.p < ps.end && *ps.p == L'}') { ++ps.p; break; }
                    std::wstring k2;
                    if (!ps.parseString(k2)) { break; }
                    if (!ps.match(L':')) break;
                    if (k2 == L"id") ps.parseString(it.id);
                    else if (k2 == L"display") ps.parseString(it.display);
                    else if (k2 == L"name") ps.parseString(it.display);
                    else if (k2 == L"root") ps.parseString(it.regRoot);
                    else if (k2 == L"hive") {
                        long long hv = 0;
                        ps.parseNumber(hv);
                        it.regRoot = RootName(RootFromValue((LONGLONG)hv));
                    }
                    else if (k2 == L"path") ps.parseString(it.regPath);
                    else if (k2 == L"subkey") ps.parseString(it.subKeyName);
                    else if (k2 == L"clsid") ps.parseString(it.clsid);
                    else if (k2 == L"deleted_at") ps.parseString(it.deletedAt);
                    else if (k2 == L"handler") {
                        std::wstring b;
                        ps.parseString(b);
                        it.fromHandler = (b == L"true");
                    }
                    else if (k2 == L"kind") {
                        std::wstring b;
                        ps.parseString(b);
                        it.fromHandler = (b == L"handler");
                    }
                    else if (k2 == L"backup" || k2 == L"data") {
                        if (!json::ParseSubKey(ps, it.backup)) break;
                    }
                    else {
                        RegValue tmp;
                        if (!json::ParseValue(ps, tmp)) break;
                    }
                    ps.skipWs();
                    if (ps.p < ps.end && *ps.p == L',') { ++ps.p; continue; }
                }
                // path 统一为「含子键名的完整路径」，拆分出父路径与子键名
                {
                    size_t pos = it.regPath.find_last_of(L'\\');
                    if (pos != std::wstring::npos && it.subKeyName.empty()) {
                        it.subKeyName = it.regPath.substr(pos + 1);
                        it.regPath = it.regPath.substr(0, pos);
                    }
                }
                g_deleted.push_back(it);
                ps.skipWs();
                if (ps.p < ps.end && *ps.p == L',') { ++ps.p; continue; }
            }
        }
        else {
            RegValue tmp;
            if (!json::ParseValue(ps, tmp)) break;
        }
        ps.skipWs();
        if (ps.p < ps.end && *ps.p == L',') { ++ps.p; continue; }
    }
    return true;
}

// ---------------------------------------------------------------- 扫描

struct ScanTarget {
    int id;
    HKEY root;
    const wchar_t* path;
};

// 各类右键菜单在注册表中的位置
static const ScanTarget kTargets[] = {
    { ID_CAT_FILE,    HKEY_CLASSES_ROOT, L"*\\shell" },
    { ID_CAT_FILE,    HKEY_CLASSES_ROOT, L"*\\shellex\\ContextMenuHandlers" },
    { ID_CAT_DIR,     HKEY_CLASSES_ROOT, L"Directory\\shell" },
    { ID_CAT_DIR,     HKEY_CLASSES_ROOT, L"Directory\\shellex\\ContextMenuHandlers" },
    { ID_CAT_BG,      HKEY_CLASSES_ROOT, L"Directory\\Background\\shell" },
    { ID_CAT_BG,      HKEY_CLASSES_ROOT, L"Directory\\Background\\shellex\\ContextMenuHandlers" },
    { ID_CAT_ALL,     HKEY_CLASSES_ROOT, L"AllFilesystemObjects\\shell" },
    { ID_CAT_ALL,     HKEY_CLASSES_ROOT, L"AllFilesystemObjects\\shellex\\ContextMenuHandlers" },
    { ID_CAT_DRIVE,   HKEY_CLASSES_ROOT, L"Drive\\shell" },
    { ID_CAT_MENUEXT, HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Internet Explorer\\MenuExt" },
};
static const int kTargetCount = sizeof(kTargets) / sizeof(kTargets[0]);

// 通过 CLSID 查找友好名称
static std::wstring GetClsidName(const std::wstring& clsid)
{
    if (clsid.empty()) return L"";
    std::wstring key = L"SOFTWARE\\Classes\\CLSID\\" + clsid;
    HKEY h = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, KEY_READ, &h) != ERROR_SUCCESS)
        return L"";
    RegCloseKey(h);

    // 读 InprocServer32 的 DLL 路径，再取文件描述
    std::wstring dll;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, (key + L"\\InprocServer32").c_str(),
                      0, KEY_READ, &h) == ERROR_SUCCESS) {
        wchar_t buf[MAX_PATH * 2] = { 0 };
        DWORD cb = sizeof(buf);
        if (RegQueryValueExW(h, nullptr, nullptr, nullptr, (BYTE*)buf, &cb) == ERROR_SUCCESS)
            dll = buf;
        RegCloseKey(h);
    }
    if (!dll.empty()) {
        std::wstring desc = GetFileDescription(ExpandEnv(dll));
        if (!desc.empty()) return desc;
    }
    // 退回到 CLSID 自身的 (默认) 值
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key.c_str(), 0, KEY_READ, &h) == ERROR_SUCCESS) {
        wchar_t buf[512] = { 0 };
        DWORD cb = sizeof(buf);
        if (RegQueryValueExW(h, nullptr, nullptr, nullptr, (BYTE*)buf, &cb) == ERROR_SUCCESS) {
            std::wstring name = CleanDisplayName(buf);
            RegCloseKey(h);
            if (!name.empty()) return name;
        } else {
            RegCloseKey(h);
        }
    }
    return L"";
}

// 解析菜单项的友好显示名
static std::wstring GetDisplayName(HKEY hParent, const std::wstring& subKey,
                                   const std::wstring& clsid)
{
    if (!clsid.empty()) {
        std::wstring cn = GetClsidName(clsid);
        if (!cn.empty()) return cn;
    }
    HKEY h = nullptr;
    if (RegOpenKeyExW(hParent, subKey.c_str(), 0, KEY_READ, &h) == ERROR_SUCCESS) {
        // 优先 MUIVerb（本地化显示名）
        wchar_t buf[1024] = { 0 };
        DWORD cb = sizeof(buf);
        if (RegQueryValueExW(h, L"MUIVerb", nullptr, nullptr, (BYTE*)buf, &cb) == ERROR_SUCCESS) {
            std::wstring v = CleanDisplayName(buf);
            RegCloseKey(h);
            if (!v.empty()) return v;
        }
        // 默认值
        cb = sizeof(buf);
        if (RegQueryValueExW(h, nullptr, nullptr, nullptr, (BYTE*)buf, &cb) == ERROR_SUCCESS) {
            std::wstring v = CleanDisplayName(buf);
            RegCloseKey(h);
            if (!v.empty()) return v;
        }
        RegCloseKey(h);
    }
    return subKey;
}

static void RefreshLists();   // 前置声明
static bool IsCategoryEnabled(int catId);

static void ScanMenuItems()
{
    g_current.clear();
    int count = 0;

    for (int t = 0; t < kTargetCount; ++t) {
        const ScanTarget& tg = kTargets[t];
        // 分类复选框未勾选则跳过
        if (!IsCategoryEnabled(tg.id)) continue;
        HKEY hRoot = nullptr;
        if (RegOpenKeyExW(tg.root, tg.path, 0, KEY_READ, &hRoot) != ERROR_SUCCESS)
            continue;
        bool isHandler = wcsstr(tg.path, L"ContextMenuHandlers") != nullptr;

        for (DWORD i = 0;; ++i) {
            wchar_t name[512];
            DWORD nameLen = 512;
            LONG r = RegEnumKeyExW(hRoot, i, name, &nameLen, nullptr, nullptr, nullptr, nullptr);
            if (r == ERROR_NO_MORE_ITEMS) break;
            if (r != ERROR_SUCCESS) continue;

            MenuItem it;
            it.regRoot = RootName(tg.root);
            it.regPath = tg.path;
            it.subKeyName = name;
            it.fromHandler = isHandler;

            if (isHandler) {
                // 值里是 CLSID
                wchar_t buf[512] = { 0 };
                DWORD cb = sizeof(buf);
                if (RegQueryValueExW(hRoot, name, nullptr, nullptr, (BYTE*)buf, &cb) == ERROR_SUCCESS)
                    it.clsid = buf;
                it.display = GetDisplayName(hRoot, name, it.clsid);
            } else {
                it.display = GetDisplayName(hRoot, name, L"");
            }
            it.id = it.regPath + L"\\" + it.subKeyName;
            g_current.push_back(it);
            ++count;
        }
        RegCloseKey(hRoot);
    }
    SetStatus(L"扫描完成，共 " + std::to_wstring(count) + L" 个菜单项");
    RefreshLists();
}

// ---------------------------------------------------------------- 列表刷新

static void AddListColumn(HWND hList, int idx, const wchar_t* text, int width)
{
    LVCOLUMNW col = { 0 };
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    col.pszText = const_cast<LPWSTR>(text);
    col.cx = width;
    col.iSubItem = idx;
    ListView_InsertColumn(hList, idx, &col);
}

// 分类复选框是否勾选
static bool IsCategoryEnabled(int catId)
{
    static const int ids[] = { ID_CAT_FILE, ID_CAT_DIR, ID_CAT_BG,
                               ID_CAT_ALL, ID_CAT_DRIVE, ID_CAT_MENUEXT };
    HWND chk = GetDlgItem(g_hwnd, catId);
    if (!chk) return true;
    return SendMessageW(chk, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

// 当前搜索关键字（小写）
static std::wstring g_searchKey;

static bool MatchSearch(const MenuItem& it)
{
    if (g_searchKey.empty()) return true;
    std::wstring hay = it.display + L" " + it.regPath + L" " + it.subKeyName + L" " + it.clsid;
    std::wstring low = hay, key = g_searchKey;
    for (auto& c : low) if (c >= L'A' && c <= L'Z') c += 32;
    for (auto& c : key) if (c >= L'A' && c <= L'Z') c += 32;
    return low.find(key) != std::wstring::npos;
}

static void RefreshLists()
{
    ListView_DeleteAllItems(g_hListCur);
    for (size_t i = 0; i < g_current.size(); ++i) {
        const MenuItem& it = g_current[i];
        if (!MatchSearch(it)) continue;
        LVITEMW lvi = { 0 };
        lvi.mask = LVIF_TEXT;
        lvi.iItem = (int)i;
        lvi.pszText = const_cast<LPWSTR>(it.display.c_str());
        int idx = ListView_InsertItem(g_hListCur, &lvi);

        wchar_t buf[1024];
        swprintf_s(buf, L"%s\\%s", it.regRoot.c_str(), it.regPath.c_str());
        ListView_SetItemText(g_hListCur, idx, 1, const_cast<LPWSTR>(buf));
        if (!it.clsid.empty()) {
            ListView_SetItemText(g_hListCur, idx, 2, const_cast<LPWSTR>(it.clsid.c_str()));
        } else {
            ListView_SetItemText(g_hListCur, idx, 2, const_cast<LPWSTR>(L""));
        }
    }

    ListView_DeleteAllItems(g_hListDel);
    for (size_t i = 0; i < g_deleted.size(); ++i) {
        const MenuItem& it = g_deleted[i];
        LVITEMW lvi = { 0 };
        lvi.mask = LVIF_TEXT;
        lvi.iItem = (int)i;
        lvi.pszText = const_cast<LPWSTR>(it.display.c_str());
        int idx = ListView_InsertItem(g_hListDel, &lvi);

        wchar_t buf[1024];
        swprintf_s(buf, L"%s\\%s\\%s", it.regRoot.c_str(), it.regPath.c_str(),
                   it.subKeyName.c_str());
        ListView_SetItemText(g_hListDel, idx, 1, const_cast<LPWSTR>(buf));
        ListView_SetItemText(g_hListDel, idx, 2, const_cast<LPWSTR>(it.deletedAt.c_str()));
    }
}

// ---------------------------------------------------------------- 操作

static void MsgBox(HWND h, const std::wstring& text, UINT flags = MB_OK | MB_ICONINFORMATION)
{
    MessageBoxW(h, text.c_str(), L"右键菜单管理工具", flags);
}

// 删除选中的菜单项（先备份）
static void DeleteSelected()
{
    if (g_hListCur == nullptr) return;
    std::vector<int> sel;
    for (;;) {
        int i = ListView_GetNextItem(g_hListCur, -1, LVNI_SELECTED);
        if (i < 0) break;
        sel.push_back(i);
        if (sel.size() > 4096) break;
    }
    if (sel.empty()) {
        MsgBox(g_hwnd, L"没有可删除的菜单项。");
        return;
    }
    std::wstring msg = L"确定要删除菜单项“";
    msg += (sel.size() == 1) ? g_current[sel[0]].display : L"（多选）";
    msg += L"”吗？\n\n删除后会备份，可在“已删除菜单”中恢复。";
    if (MessageBoxW(g_hwnd, msg.c_str(), L"确认删除", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
        return;

    int okCount = 0, failCount = 0;
    // 从后往前删，避免索引错位
    std::sort(sel.begin(), sel.end(), std::greater<int>());
    for (int i : sel) {
        MenuItem it = g_current[i];
        HKEY hRoot = RootFromName(it.regRoot);
        if (!hRoot) { ++failCount; continue; }

        // 备份整棵子树
        HKEY hSub = nullptr;
        if (RegOpenKeyExW(hRoot, (it.regPath + L"\\" + it.subKeyName).c_str(),
                          0, KEY_READ, &hSub) == ERROR_SUCCESS) {
            ExportKeyTree(hSub, it.backup);
            RegCloseKey(hSub);
        }
        it.deletedAt = FormatTimeNow();
        it.fromHandler = it.fromHandler;

        if (DeleteKeyTree(hRoot, it.regPath + L"\\" + it.subKeyName)) {
            g_deleted.push_back(it);
            ++okCount;
        } else {
            ++failCount;
        }
    }
    g_current.erase(std::remove_if(g_current.begin(), g_current.end(),
        [&](const MenuItem& m) {
            for (size_t k = 0; k < sel.size(); ++k) {
                if (m.id == g_current[sel[k]].id) return true;
            }
            return false;
        }), g_current.end());

    SaveBackup(GetBackupFile());
    RefreshLists();

    std::wstring msg2 = L"已删除 " + std::to_wstring(okCount) + L" 个菜单项。";
    if (failCount) {
        msg2 += L"\n\n有 " + std::to_wstring(failCount) +
                L" 个删除失败，可能是权限不足。\n请以管理员身份重新运行本程序。";
        MsgBox(g_hwnd, msg2, MB_OK | MB_ICONWARNING);
    } else {
        MsgBox(g_hwnd, msg2);
    }
}

// 恢复全部
static void RestoreAll()
{
    if (g_deleted.empty()) {
        MsgBox(g_hwnd, L"已删除列表为空。");
        return;
    }
    std::wstring msg = L"确定要恢复全部 " + std::to_wstring((int)g_deleted.size()) +
                       L" 个菜单项吗？";
    if (MessageBoxW(g_hwnd, msg.c_str(), L"恢复", MB_OKCANCEL | MB_ICONQUESTION) != IDOK)
        return;

    int ok = 0, fail = 0;
    for (const MenuItem& it : g_deleted) {
        HKEY hRoot = RootFromName(it.regRoot);
        if (!hRoot) { ++fail; continue; }
        std::wstring full = it.regPath + L"\\" + it.subKeyName;
        if (RestoreKeyTree(hRoot, full, it.backup)) ++ok;
        else ++fail;
    }
    g_deleted.clear();
    SaveBackup(GetBackupFile());
    RefreshLists();

    std::wstring msg2 = L"已恢复 " + std::to_wstring(ok) + L" 个菜单项。";
    if (fail) {
        msg2 += L"\n\n有 " + std::to_wstring(fail) +
                L" 个恢复失败，可能是权限不足。\n请以管理员身份重新运行本程序。";
        MsgBox(g_hwnd, msg2, MB_OK | MB_ICONWARNING);
    } else {
        MsgBox(g_hwnd, msg2);
    }
}

// 彻底删除备份（不可恢复）
static void PurgeDeleted()
{
    if (g_deleted.empty()) {
        MsgBox(g_hwnd, L"没有已删除的菜单项。");
        return;
    }
    std::wstring msg = L"确定要彻底删除 " + std::to_wstring((int)g_deleted.size()) +
                       L" 个菜单项的备份吗？\n\n此操作不可恢复。";
    if (MessageBoxW(g_hwnd, msg.c_str(), L"彻底删除", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
        return;
    g_deleted.clear();
    SaveBackup(GetBackupFile());
    RefreshLists();
    MsgBox(g_hwnd, L"已彻底删除备份。");
}

// 清空已删除列表
static void ClearDeleted()
{
    if (g_deleted.empty()) {
        MsgBox(g_hwnd, L"已删除列表为空。");
        return;
    }
    std::wstring msg = L"确定要清空全部备份吗？\n\n清空后将无法恢复已删除的菜单项。";
    if (MessageBoxW(g_hwnd, msg.c_str(), L"清空备份", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
        return;
    g_deleted.clear();
    SaveBackup(GetBackupFile());
    RefreshLists();
    MsgBox(g_hwnd, L"已清空备份列表。");
}

// 导出备份
static void ExportBackup()
{
    wchar_t fileName[MAX_PATH] = L"右键菜单备份.json";
    OPENFILENAMEW ofn = { 0 };
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"JSON 文件 (*.json)\0*.json\0所有文件 (*.*)\0*.*\0\0";
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"导出备份";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;
    if (!SaveBackup(fileName)) {
        MsgBox(g_hwnd, L"导出失败。", MB_OK | MB_ICONERROR);
        return;
    }
    MsgBox(g_hwnd, L"备份已导出到\n" + std::wstring(fileName));
}

// 导入备份
static void ImportBackup()
{
    wchar_t fileName[MAX_PATH] = { 0 };
    OPENFILENAMEW ofn = { 0 };
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = L"JSON 文件 (*.json)\0*.json\0所有文件 (*.*)\0*.*\0\0";
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"导入备份";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;
    if (!LoadBackup(fileName)) {
        MsgBox(g_hwnd, L"导入失败。", MB_OK | MB_ICONERROR);
        return;
    }
    SaveBackup(GetBackupFile());
    RefreshLists();
    MsgBox(g_hwnd, L"导入完成，共 " + std::to_wstring((int)g_deleted.size()) + L" 个菜单项。");
}

// ---------------------------------------------------------------- 界面

static HWND MakeControl(HWND parent, const wchar_t* cls, const wchar_t* text,
                        DWORD style, int x, int y, int w, int h, int id)
{
    HWND ctrl = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                                x, y, w, h, parent, (HMENU)(INT_PTR)id,
                                g_hInst, nullptr);
    if (ctrl) SendMessageW(ctrl, WM_SETFONT, (WPARAM)g_font, TRUE);
    return ctrl;
}

static HWND MakeButton(HWND parent, const wchar_t* text, int x, int y, int w, int h, int id)
{
    HWND b = MakeControl(parent, L"BUTTON", text, BS_PUSHBUTTON, x, y, w, h, id);
    SendMessageW(b, BM_SETCHECK, BST_UNCHECKED, 0);
    return b;
}

static void DoLayout(int width, int height)
{
    int pad = 8;
    int catW = 150;
    int btnH = 30;
    int btnW = 96;
    int listH = height - btnH - pad * 4 - 24;

    // 工具栏第一行
    int x = pad;
    MakeButton(g_hwnd, L"扫描", x, pad, btnW, btnH, ID_BTN_SCAN); x += btnW + 6;
    MakeButton(g_hwnd, L"删除选中", x, pad, btnW, btnH, ID_BTN_DEL); x += btnW + 6;
    MakeButton(g_hwnd, L"批量删除", x, pad, btnW, btnH, ID_BTN_DELALL); x += btnW + 12;
    MakeButton(g_hwnd, L"恢复全部", x, pad, btnW, btnH, ID_BTN_RESTORE); x += btnW + 6;
    MakeButton(g_hwnd, L"彻底删除", x, pad, btnW, btnH, ID_BTN_PURGE); x += btnW + 6;
    MakeButton(g_hwnd, L"清空已删除", x, pad, btnW, btnH, ID_BTN_CLEAR); x += btnW + 12;
    MakeButton(g_hwnd, L"导出备份", x, pad, btnW, btnH, ID_BTN_EXPORT); x += btnW + 6;
    MakeButton(g_hwnd, L"导入备份", x, pad, btnW, btnH, ID_BTN_IMPORT);

    // 搜索框（左侧上方）
    HWND lbl = MakeControl(g_hwnd, L"STATIC", L"搜索：", SS_LEFT,
                           pad, pad * 2 + btnH + 2, 40, 22, ID_SEARCH_LABEL);
    SendMessageW(lbl, WM_SETFONT, (WPARAM)g_fontBold, TRUE);
    HWND edt = MakeControl(g_hwnd, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                           pad + 40, pad * 2 + btnH, catW - 40, 24, ID_SEARCH);
    g_hSearch = edt;

    // 分类复选框（左侧）
    int cy = pad * 2 + btnH + 32;
    const struct { int id; const wchar_t* text; } cats[] = {
        { ID_CAT_FILE,    L"文件右键菜单" },
        { ID_CAT_DIR,     L"文件夹右键菜单" },
        { ID_CAT_BG,      L"文件夹背景菜单" },
        { ID_CAT_ALL,     L"所有对象菜单" },
        { ID_CAT_DRIVE,   L"驱动器右键菜单" },
        { ID_CAT_MENUEXT, L"IE 菜单扩展" },
    };
    for (auto& c : cats) {
        HWND chk = MakeControl(g_hwnd, L"BUTTON", c.text,
                               BS_AUTOCHECKBOX | WS_TABSTOP, pad, cy, catW, 24, c.id);
        SendMessageW(chk, BM_SETCHECK, BST_CHECKED, 0);
        cy += 26;
    }

    // 权限提示
    HWND priv = MakeControl(g_hwnd, L"STATIC",
                            g_isAdmin ? L"管理员权限" : L"普通权限（部分项需管理员）",
                            SS_LEFT, pad, cy + 6, catW, 20, ID_PRIV_LABEL);
    SendMessageW(priv, WM_SETFONT, (WPARAM)g_fontBold, TRUE);

    // Tab 控件（右侧）
    int listX = pad * 2 + catW;
    int listW = width - listX - pad;
    g_hTab = MakeControl(g_hwnd, WC_TABCONTROLW, L"", WS_TABSTOP | WS_CLIPSIBLINGS,
                         listX, pad * 2 + btnH, listW, listH + 26, ID_TAB);

    // 两个列表
    RECT rc;
    GetClientRect(g_hTab, &rc);
    int tw = rc.right - rc.left - 24;
    int th = rc.bottom - rc.top - 34;

    g_hListCur = MakeControl(g_hTab, WC_LISTVIEWW, L"",
                             LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL |
                             LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | WS_TABSTOP,
                             12, 24, tw, th, ID_LIST_CURRENT);
    g_hListDel = MakeControl(g_hTab, WC_LISTVIEWW, L"",
                             LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL |
                             LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | WS_TABSTOP,
                             12, 24, tw, th, ID_LIST_DELETED);

    AddListColumn(g_hListCur, 0, L"菜单项名称", 240);
    AddListColumn(g_hListCur, 1, L"注册表位置", 420);
    AddListColumn(g_hListCur, 2, L"CLSID", 260);

    AddListColumn(g_hListDel, 0, L"菜单项名称", 240);
    AddListColumn(g_hListDel, 1, L"原位置", 420);
    AddListColumn(g_hListDel, 2, L"删除时间", 180);

    // Tab 标签与初始可见性（必须在此设置：WM_SIZE 会重建全部子控件）
    if (g_hTab) {
        TCITEMW item = { 0 };
        item.mask = TCIF_TEXT;
        item.pszText = const_cast<LPWSTR>(L"当前右键菜单");
        TabCtrl_InsertItem(g_hTab, 0, &item);
        item.pszText = const_cast<LPWSTR>(L"已删除菜单");
        TabCtrl_InsertItem(g_hTab, 1, &item);
        TabCtrl_SetCurSel(g_hTab, 0);
        ShowWindow(g_hListCur, SW_SHOW);
        ShowWindow(g_hListDel, SW_HIDE);
    }

    // 状态栏
    g_hStatus = MakeControl(g_hwnd, L"STATIC", L"就绪", SS_LEFT | SS_NOPREFIX,
                            pad, height - pad - 20, width - pad * 2, 20, ID_STATUS);
}

static void ApplyFont(HWND h)
{
    if (h) SendMessageW(h, WM_SETFONT, (WPARAM)g_font, TRUE);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE: {
        g_hwnd = hwnd;
        // 显式设置窗口图标（窗口类图标之外再 WM_SETICON 一次，确保可靠生效）
        ApplyAppIcon(hwnd, g_hInst);
        RECT rc;
        GetClientRect(hwnd, &rc);
        DoLayout(rc.right, rc.bottom);
        LoadBackup(GetBackupFile());
        RefreshLists();
        return 0;
    }
    case WM_SIZE: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        // 简单重排：销毁并重建控件
        for (HWND c = GetWindow(hwnd, GW_CHILD); c;) {
            HWND n = GetWindow(c, GW_HWNDNEXT);
            DestroyWindow(c);
            c = n;
        }
        DoLayout(rc.right, rc.bottom);
        RefreshLists();
        return 0;
    }
    case WM_COMMAND: {
        // 搜索框内容变化 -> 实时过滤
        if (LOWORD(wParam) == ID_SEARCH && HIWORD(wParam) == EN_CHANGE) {
            wchar_t buf[256] = { 0 };
            GetWindowTextW(g_hSearch, buf, 256);
            g_searchKey = buf;
            RefreshLists();
            return 0;
        }
        // 分类勾选变化 -> 重新扫描
        if (HIWORD(wParam) == BN_CLICKED) {
            int id = LOWORD(wParam);
            if (id == ID_CAT_FILE || id == ID_CAT_DIR || id == ID_CAT_BG ||
                id == ID_CAT_ALL || id == ID_CAT_DRIVE || id == ID_CAT_MENUEXT) {
                ScanMenuItems();
                return 0;
            }
        }
        switch (LOWORD(wParam)) {
        case ID_BTN_SCAN:   ScanMenuItems(); return 0;
        case ID_BTN_DEL:    DeleteSelected(); return 0;
        case ID_BTN_DELALL: {
            // 选中全部后批量删除
            if (g_hListCur) {
                ListView_SetItemState(g_hListCur, -1, LVIS_SELECTED, LVIS_SELECTED);
                DeleteSelected();
            }
            return 0;
        }
        case ID_BTN_RESTORE: RestoreAll(); return 0;
        case ID_BTN_PURGE:   PurgeDeleted(); return 0;
        case ID_BTN_CLEAR:   ClearDeleted(); return 0;
        case ID_BTN_EXPORT:  ExportBackup(); return 0;
        case ID_BTN_IMPORT:  ImportBackup(); return 0;
        }
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR* hdr = (NMHDR*)lParam;
        if (hdr->idFrom == ID_TAB && hdr->code == TCN_SELCHANGE) {
            int idx = TabCtrl_GetCurSel(g_hTab);
            if (g_hListCur && g_hListDel) {
                ShowWindow(g_hListCur, idx == 0 ? SW_SHOW : SW_HIDE);
                ShowWindow(g_hListDel, idx == 1 ? SW_SHOW : SW_HIDE);
            }
            return 0;
        }
        if (hdr->idFrom == ID_LIST_CURRENT && hdr->code == NM_DBLCLK) {
            NMITEMACTIVATE* a = (NMITEMACTIVATE*)lParam;
            if (a->iItem >= 0 && a->iItem < (int)g_current.size()) {
                std::wstring d = g_current[a->iItem].display;
                std::wstring p = g_current[a->iItem].regRoot + L"\\" +
                                 g_current[a->iItem].regPath + L"\\" +
                                 g_current[a->iItem].subKeyName;
                MsgBox(hwnd, d + L"\n\n" + p);
            }
            return 0;
        }
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int);

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int)
{
    g_hInst = hInst;
    g_dpi = GetDeviceCaps(GetDC(nullptr), LOGPIXELSY) ? 96 : 96;

    INITCOMMONCONTROLSEX icc = { 0 };
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_BAR_CLASSES |
                ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_isAdmin = FALSE;
    if (HMODULE sh = LoadLibraryW(L"shell32.dll")) {
        typedef BOOL(WINAPI* IsUserAnAdminFn)();
        auto fn = (IsUserAnAdminFn)GetProcAddress(sh, "IsUserAnAdmin");
        if (fn) g_isAdmin = fn();
        FreeLibrary(sh);
    }

    g_font = CreateFontW(-MulDiv(9, g_dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE,
                         FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    g_fontBold = CreateFontW(-MulDiv(9, g_dpi, 72), 0, 0, 0, FW_BOLD, FALSE, FALSE,
                              FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");

    WNDCLASSEXW wc = { 0 };
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadAppIcon(hInst);
    wc.hIconSm = LoadAppIcon(hInst);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = CLASS_NAME;
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, CLASS_NAME, L"右键菜单管理工具",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                CW_USEDEFAULT, CW_USEDEFAULT, 1080, 640,
                                nullptr, nullptr, hInst, nullptr);
    if (!hwnd) {
        MessageBoxW(nullptr, L"程序启动失败", L"右键菜单管理工具", MB_OK | MB_ICONERROR);
        return 1;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_font) DeleteObject(g_font);
    if (g_fontBold) DeleteObject(g_fontBold);
    CoUninitialize();
    return 0;
}
