// 闹钟 AlarmClock —— C++ 原生重写版
// 与 Python 版（alarm_app.py / 闹钟_v2.exe）功能逐项对应：
//   1. 倒计时：天/时/分/秒 + 自定义标题，实时剩余时间，到时响铃弹窗并自动删除
//   2. 闹钟：年/月/日/时/分/秒 精确本地时间 + 自定义标题，到时自动删除
//   3. 任务列表：类型/标题/目标时间·时长/剩余时间/状态，可选中删除
//   4. 开机自启动：HKCU\Software\Microsoft\Windows\CurrentVersion\Run
//   5. 提示音：880/660Hz 双音循环 WAV（内存播放），关窗即停
//   6. 持久化：alarm_tasks.json（EXE 同目录，UTF-8），重启不丢失
// 单文件静态链接、无运行时依赖、内嵌图标资源。
#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cwctype>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "ole32.lib")

// ---------------- 常量 ----------------
static const wchar_t *APP_NAME      = L"闹钟";
static const wchar_t *RUN_KEY       = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t *REG_VALUE     = L"MyAlarmClock";
static const wchar_t *TASKS_FILE    = L"alarm_tasks.json";

// ---------------- 控件 ID ----------------
enum {
    IDC_TAB = 100,
    // 倒计时面板
    IDC_CD_TITLE, IDC_CD_D, IDC_CD_H, IDC_CD_M, IDC_CD_S, IDC_BTN_CD,
    // 闹钟面板
    IDC_AL_TITLE, IDC_AL_Y, IDC_AL_MO, IDC_AL_D, IDC_AL_H, IDC_AL_MI, IDC_AL_SE, IDC_BTN_AL,
    // 任务列表 / 底部
    IDC_LIST = 130, IDC_BTN_DEL, IDC_AUTO,
    IDC_TIMER = 1
};

// ---------------- 任务数据 ----------------
struct Task {
    std::wstring id;
    std::wstring type;        // "countdown" / "alarm"
    std::wstring title;
    long long total = 0;      // 倒计时总秒数
    long long target = 0;     // 触发的 Unix 时间戳（秒）
    std::wstring target_str;  // 闹钟目标时间显示串
};

// ---------------- 全局状态 ----------------
static HINSTANCE g_hInst = nullptr;
static HWND g_hwnd = nullptr;
static HWND g_tab = nullptr, g_hList = nullptr, g_hAuto = nullptr;
static HWND g_cdCtls[6] = {}, g_alCtls[9] = {};
static HWND g_cdLbls[5] = {}, g_alLbls[7] = {};
static HWND g_cdHint = nullptr, g_alHint = nullptr;
static HFONT g_font9 = nullptr, g_font9b = nullptr, g_font10 = nullptr;
static HBRUSH g_bgBrush = nullptr;
static std::vector<Task> g_tasks;
static std::vector<unsigned char> g_soundWav;
static bool g_soundPlaying = false;
static HWND g_alertHwnd = nullptr;
static HFONT g_alertFont = nullptr;

// ---------------- 通用工具 ----------------
static std::wstring appDir() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(g_hInst, path, MAX_PATH);
    std::wstring p(path);
    size_t slash = p.find_last_of(L"\\/");
    if (slash != std::wstring::npos) p = p.substr(0, slash + 1);
    return p;
}
static std::wstring tasksPath() { return appDir() + TASKS_FILE; }

static bool isIntString(const std::wstring &s) {
    if (s.empty()) return false;
    size_t i = (s[0] == L'-' || s[0] == L'+') ? 1 : 0;
    if (i >= s.size()) return false;
    for (; i < s.size(); ++i) if (!iswdigit(s[i])) return false;
    return true;
}
static bool getIntCtl(HWND h, long long &out) {
    wchar_t buf[64]{};
    GetWindowTextW(h, buf, 64);
    std::wstring s(buf);
    if (!isIntString(s)) return false;
    out = _wcstoi64(s.c_str(), nullptr, 10);
    return true;
}
static void setIntCtl(HWND h, long long v) {
    wchar_t buf[32]; swprintf(buf, 32, L"%lld", v);
    SetWindowTextW(h, buf);
}
static std::wstring ctlText(HWND h) {
    wchar_t buf[512]{};
    GetWindowTextW(h, buf, 512);
    std::wstring s(buf);
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

static bool isLeap(int y) { return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0); }
static int daysInMonth(int y, int m) {
    static const int dm[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (m < 1 || m > 12) return 0;
    if (m == 2 && isLeap(y)) return 29;
    return dm[m - 1];
}
static long long nowSec() { return (long long)time(nullptr); }

// 本地 SYSTEMTIME -> Unix 时间戳（秒），正确处理系统时区
// 注意：SystemTimeToFileTime 把输入当作 UTC，不会做本地时区换算，
// 必须再经 LocalFileTimeToFileTime 转成真正的 UTC FILETIME，否则目标时间会偏移 8 小时。
static long long systemTimeToUnix(int y, int mo, int d, int h, int mi, int se) {
    SYSTEMTIME st{};
    st.wYear = (WORD)y; st.wMonth = (WORD)mo; st.wDay = (WORD)d;
    st.wHour = (WORD)h; st.wMinute = (WORD)mi; st.wSecond = (WORD)se;
    FILETIME ftLocal{}, ftUtc{};
    if (!SystemTimeToFileTime(&st, &ftLocal)) return 0;
    if (!LocalFileTimeToFileTime(&ftLocal, &ftUtc)) return 0;
    ULARGE_INTEGER u;
    u.LowPart = ftUtc.dwLowDateTime; u.HighPart = ftUtc.dwHighDateTime;
    return (long long)((u.QuadPart - 116444736000000000ULL) / 10000000ULL);
}
static std::wstring fmtRemaining(long long sec) {
    if (sec < 0) sec = 0;
    long long d = sec / 86400; sec -= d * 86400;
    long long h = sec / 3600;  sec -= h * 3600;
    long long m = sec / 60;    long long s = sec - m * 60;
    wchar_t buf[64];
    if (d) swprintf(buf, 64, L"%lld天 %02lld:%02lld:%02lld", d, h, m, s);
    else   swprintf(buf, 64, L"%02lld:%02lld:%02lld", h, m, s);
    return buf;
}
static std::wstring fmtDateTime(long long unixSec) {
    FILETIME ft{}; SYSTEMTIME st{};
    ULARGE_INTEGER u;
    u.QuadPart = (ULONGLONG)unixSec * 10000000ULL + 116444736000000000ULL;
    ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart;
    FileTimeToLocalFileTime(&ft, &ft);
    FileTimeToSystemTime(&ft, &st);
    wchar_t buf[64];
    swprintf(buf, 64, L"%04d-%02d-%02d %02d:%02d:%02d",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}
static std::wstring newId() {
    GUID g{};
    if (SUCCEEDED(CoCreateGuid(&g))) {
        wchar_t buf[64];
        swprintf(buf, 64, L"%08x%04x%04x%02x%02x%02x%02x%02x%02x%02x%02x",
                 g.Data1, g.Data2, g.Data3,
                 g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3],
                 g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
        return buf;
    }
    wchar_t buf[48];
    swprintf(buf, 48, L"%016llx%016llx", (unsigned long long)nowSec(),
             (unsigned long long)(UINT_PTR)&g + (unsigned long long)rand());
    return buf;
}
static void infoBox(const wchar_t *title, const wchar_t *text) {
    MessageBoxW(g_hwnd, text, title, MB_ICONINFORMATION | MB_OK);
}
static void warnBox(const wchar_t *title, const wchar_t *text) {
    MessageBoxW(g_hwnd, text, title, MB_ICONWARNING | MB_OK);
}

// ---------------- 迷你 JSON 解析器（对象数组 -> Task 列表）----------------
struct JV {
    int t = 0;  // 0 null 1 bool 2 num 3 str 4 arr 5 obj
    double num = 0; bool b = false;
    std::wstring s;
    std::vector<JV> a;
    std::map<std::wstring, JV> o;
};
struct JP {
    const std::wstring &s; size_t i = 0;
    explicit JP(const std::wstring &src) : s(src) {}
    void ws() { while (i < s.size() && iswspace(s[i])) ++i; }
    bool lit(const wchar_t *x) {
        size_t n = wcslen(x);
        if (s.compare(i, n, x) == 0) { i += n; return true; }
        return false;
    }
    std::wstring str() {
        std::wstring r; ++i;
        while (i < s.size() && s[i] != L'"') {
            if (s[i] == L'\\') {
                ++i; if (i >= s.size()) break;
                wchar_t c = s[i++];
                switch (c) {
                case L'n': r += L'\n'; break;
                case L'r': r += L'\r'; break;
                case L't': r += L'\t'; break;
                case L'b': r += L'\b'; break;
                case L'f': r += L'\f'; break;
                case L'u':
                    if (i + 4 <= s.size()) {
                        r += (wchar_t)wcstoul(s.substr(i, 4).c_str(), nullptr, 16);
                        i += 4;
                    }
                    break;
                default: r += c;
                }
            } else r += s[i++];
        }
        if (i < s.size()) ++i;
        return r;
    }
    JV val() {
        ws();
        if (i >= s.size()) return JV();
        if (s[i] == L'{') return obj();
        if (s[i] == L'[') return arr();
        if (s[i] == L'"') { JV v; v.t = 3; v.s = str(); return v; }
        if (lit(L"true"))  { JV v; v.t = 1; v.b = true;  return v; }
        if (lit(L"false")) { JV v; v.t = 1; v.b = false; return v; }
        if (lit(L"null"))  return JV();
        size_t st = i;
        while (i < s.size() && (iswdigit(s[i]) || s[i]==L'-' || s[i]==L'+' ||
               s[i]==L'.' || s[i]==L'e' || s[i]==L'E')) ++i;
        JV v; v.t = 2;
        v.num = _wtof(s.substr(st, i - st).c_str());
        return v;
    }
    JV arr() {
        JV v; v.t = 4; ++i; ws();
        if (i < s.size() && s[i] == L']') { ++i; return v; }
        while (i < s.size()) {
            v.a.push_back(val()); ws();
            if (i < s.size() && s[i] == L',') { ++i; continue; }
            if (i < s.size() && s[i] == L']') ++i;
            break;
        }
        return v;
    }
    JV obj() {
        JV v; v.t = 5; ++i; ws();
        if (i < s.size() && s[i] == L'}') { ++i; return v; }
        while (i < s.size()) {
            ws();
            if (i >= s.size() || s[i] != L'"') break;
            std::wstring k = str(); ws();
            if (i < s.size() && s[i] == L':') ++i;
            v.o[k] = val(); ws();
            if (i < s.size() && s[i] == L',') { ++i; continue; }
            if (i < s.size() && s[i] == L'}') ++i;
            break;
        }
        return v;
    }
};

static bool g_needResave = false;  // 旧数据被校正后需要写回磁盘

static bool loadTasks() {
    g_tasks.clear();
    g_needResave = false;
    FILE *f = _wfopen(tasksPath().c_str(), L"rb");
    if (!f) return true;
    char buf[1 << 20];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    int need = MultiByteToWideChar(CP_UTF8, 0, buf, (int)n, nullptr, 0);
    if (need <= 0) return true;
    std::wstring js((size_t)need, 0);
    MultiByteToWideChar(CP_UTF8, 0, buf, (int)n, &js[0], need);
    JP p(js);
    JV root = p.val();
    if (root.t != 4) return true;
    for (const JV &it : root.a) {
        if (it.t != 5) continue;
        Task t;
        auto gi = [&](const wchar_t *k, std::wstring &dst) {
            auto f2 = it.o.find(k);
            if (f2 != it.o.end() && f2->second.t == 3) dst = f2->second.s;
        };
        auto gn = [&](const wchar_t *k, long long &dst) {
            auto f2 = it.o.find(k);
            if (f2 != it.o.end() && f2->second.t == 2) dst = (long long)f2->second.num;
        };
        gi(L"id", t.id); gi(L"type", t.type); gi(L"title", t.title);
        gi(L"target_str", t.target_str);
        gn(L"total", t.total); gn(L"target", t.target);
        // 兼容旧数据：旧版闹钟的 target 因时区 BUG 多了 8 小时，
        // 这里按保存的本地时间字符串重新计算，避免已添加的任务继续错下去。
        if (t.type == L"alarm" && !t.target_str.empty()) {
            int y = 0, mo = 0, d = 0, h = 0, mi = 0, se = 0;
            if (swscanf(t.target_str.c_str(), L"%d-%d-%d %d:%d:%d",
                        &y, &mo, &d, &h, &mi, &se) == 6) {
                long long fixed = systemTimeToUnix(y, mo, d, h, mi, se);
                if (fixed > 0 && fixed != t.target) {
                    t.target = fixed;
                    g_needResave = true;
                }
            }
        }
        if (t.id.empty()) t.id = newId();
        if (t.title.empty()) t.title = (t.type == L"countdown") ? L"倒计时" : L"闹钟";
        g_tasks.push_back(t);
    }
    return true;
}

static std::wstring jsonEscape(const std::wstring &s) {
    std::wstring r;
    for (wchar_t c : s) {
        switch (c) {
        case L'\\': r += L"\\\\"; break;
        case L'"':  r += L"\\\""; break;
        case L'\n': r += L"\\n"; break;
        case L'\r': r += L"\\r"; break;
        case L'\t': r += L"\\t"; break;
        default: r += c;
        }
    }
    return r;
}
static void saveTasks() {
    FILE *f = _wfopen(tasksPath().c_str(), L"wb");
    if (!f) return;
    std::wstring out = L"[\n";
    for (size_t i = 0; i < g_tasks.size(); ++i) {
        const Task &t = g_tasks[i];
        out += L"  {\"id\": \"" + jsonEscape(t.id) + L"\", \"type\": \"" + jsonEscape(t.type) +
               L"\", \"title\": \"" + jsonEscape(t.title) + L"\"";
        if (t.type == L"countdown")
            out += L", \"total\": " + std::to_wstring(t.total);
        else
            out += L", \"target_str\": \"" + jsonEscape(t.target_str) + L"\"";
        out += L", \"target\": " + std::to_wstring(t.target) + L"}";
        if (i + 1 < g_tasks.size()) out += L",";
        out += L"\n";
    }
    out += L"]\n";
    int need = WideCharToMultiByte(CP_UTF8, 0, out.c_str(), (int)out.size(), nullptr, 0, nullptr, nullptr);
    if (need > 0) {
        std::string mb((size_t)need, 0);
        WideCharToMultiByte(CP_UTF8, 0, out.c_str(), (int)out.size(), &mb[0], need, nullptr, nullptr);
        fwrite(mb.data(), 1, mb.size(), f);
    }
    fclose(f);
}

// ---------------- 自启动注册表 ----------------
static bool getAutostart() {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_QUERY_VALUE, &hk) != ERROR_SUCCESS)
        return false;
    wchar_t buf[1024]{}; DWORD sz = sizeof(buf);
    bool ok = RegQueryValueExW(hk, REG_VALUE, nullptr, nullptr, (LPBYTE)buf, &sz) == ERROR_SUCCESS;
    RegCloseKey(hk);
    return ok;
}
static bool setAutostart(bool enable) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_SET_VALUE, &hk) != ERROR_SUCCESS)
        return false;
    bool ok = true;
    if (enable) {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring cmd = std::wstring(L"\"") + path + L"\"";
        ok = RegSetValueExW(hk, REG_VALUE, 0, REG_SZ, (const BYTE*)cmd.c_str(),
                            (DWORD)((cmd.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    } else {
        ok = RegDeleteValueW(hk, REG_VALUE) == ERROR_SUCCESS;
    }
    RegCloseKey(hk);
    return ok;
}

// ---------------- 提示音（880/660Hz 双音循环 WAV）----------------
static void put16(std::vector<unsigned char> &v, size_t off, int val) {
    v[off] = (unsigned char)(val & 0xFF);
    v[off + 1] = (unsigned char)((val >> 8) & 0xFF);
}
static void put32(std::vector<unsigned char> &v, size_t off, int val) {
    for (int i = 0; i < 4; ++i) v[off + i] = (unsigned char)((val >> (8 * i)) & 0xFF);
}
static void buildAlarmWav() {
    const int rate = 22050;
    const double PI = 3.141592653589793;
    int n = (int)(0.18 * rate);   // 单音采样数
    int g = (int)(0.08 * rate);   // 间隔静音
    int frame = 2 * n + 2 * g;    // 880 + gap + 660 + gap
    int total = 2 * frame;        // 循环两轮组成一段，再交由 SND_LOOP
    int dataBytes = total * 2;
    g_soundWav.assign(44 + dataBytes, 0);
    memcpy(&g_soundWav[0], "RIFF", 4); put32(g_soundWav, 4, 36 + dataBytes);
    memcpy(&g_soundWav[8], "WAVE", 4); memcpy(&g_soundWav[12], "fmt ", 4);
    put32(g_soundWav, 16, 16); put16(g_soundWav, 20, 1); put16(g_soundWav, 22, 1);
    put32(g_soundWav, 24, rate); put32(g_soundWav, 28, rate * 2);
    put16(g_soundWav, 32, 2); put16(g_soundWav, 34, 16);
    memcpy(&g_soundWav[36], "data", 4); put32(g_soundWav, 40, dataBytes);
    const int atk = (int)(0.012 * rate), rel = (int)(0.03 * rate);
    size_t pos = 44;
    for (int r = 0; r < 2; ++r) {
        const double freqs[2] = {880.0, 660.0};
        for (int k = 0; k < 2; ++k) {
            for (int i = 0; i < n; ++i) {
                double env = 1.0;
                if (i < atk) env = (double)i / atk;
                else if (i > n - rel) env = (double)(n - i) / rel;
                double v = std::sin(2 * PI * freqs[k] * i / rate) * env * 0.32;
                put16(g_soundWav, pos, (int)(v * 32767)); pos += 2;
            }
            for (int i = 0; i < g; ++i) { put16(g_soundWav, pos, 0); pos += 2; }
        }
    }
}
static void playSound() {
    if (g_soundWav.empty()) buildAlarmWav();
    PlaySoundW((LPCWSTR)g_soundWav.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_LOOP | SND_NODEFAULT);
    g_soundPlaying = true;
}
static void stopSound() {
    PlaySoundW(nullptr, nullptr, SND_PURGE);
    g_soundPlaying = false;
}

// ---------------- 到时提醒窗口 ----------------
static LRESULT CALLBACK alertProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        HFONT f = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        HDC dc = GetDC(h);
        g_alertFont = CreateFontW(-MulDiv(12, GetDeviceCaps(dc, LOGPIXELSY), 72), 0,0,0, FW_BOLD,
            0,0,0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
            DEFAULT_PITCH, L"Microsoft YaHei");
        ReleaseDC(h, dc);
        const wchar_t *text = (const wchar_t *)((CREATESTRUCTW*)lp)->lpCreateParams;
        HWND st = CreateWindowExW(0, L"Static", text,
            WS_CHILD | WS_VISIBLE | SS_CENTER, 16, 20, 348, 84, h, nullptr, g_hInst, nullptr);
        SendMessageW(st, WM_SETFONT, (WPARAM)g_alertFont, TRUE);
        HWND btn = CreateWindowExW(0, L"Button", L"停止提示音",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 118, 112, 144, 30, h, (HMENU)(INT_PTR)1, g_hInst, nullptr);
        SendMessageW(btn, WM_SETFONT, (WPARAM)f, TRUE);
        HICON ic = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTCOLOR);
        if (ic) { SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)ic); SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)ic); }
        SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        return 0;
    }
    case WM_COMMAND:
        stopSound(); g_alertHwnd = nullptr; DestroyWindow(h); return 0;
    case WM_CLOSE:
        stopSound(); g_alertHwnd = nullptr; DestroyWindow(h); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static void fireAlerts(const std::vector<Task*> &fired) {
    if (fired.empty()) return;
    playSound();
    std::wstring msg;
    for (const Task *t : fired) {
        const wchar_t *kind = (t->type == L"countdown") ? L"倒计时" : L"闹钟";
        if (!msg.empty()) msg += L"\n";
        msg += std::wstring(L"【") + kind + L"】" + t->title + L"\n时间到！";
    }
    if (g_alertHwnd && IsWindow(g_alertHwnd)) DestroyWindow(g_alertHwnd);
    RECT rc; GetWindowRect(g_hwnd, &rc);
    int x = (rc.left + rc.right) / 2 - 190;
    int y = (rc.top + rc.bottom) / 2 - 90;
    g_alertHwnd = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        L"AlarmAlertClass", L"时间到", WS_POPUPWINDOW | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, 380, 168, g_hwnd, nullptr, g_hInst, (LPVOID)msg.c_str());
}

// ---------------- 控件辅助 ----------------
static HWND mkCtl(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD ex, DWORD style,
                  int x, int y, int w, int h, int id, HFONT font) {
    HWND c = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style,
                             x, y, w, h, parent, (HMENU)(INT_PTR)id, g_hInst, nullptr);
    if (font && c) SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
    return c;
}
static HWND mkLabel(HWND p, const wchar_t *t, int x, int y, int w, int h, bool right = false) {
    return mkCtl(p, L"Static", t, 0, right ? SS_RIGHT : SS_LEFT, x, y, w, h, 0, g_font9);
}
static HWND mkEdit(HWND p, int id, const wchar_t *t, int x, int y, int w, int h, bool numeric = false) {
    return mkCtl(p, L"Edit", t, WS_EX_CLIENTEDGE,
        ES_AUTOHSCROLL | (numeric ? ES_NUMBER : 0), x, y, w, h, id, g_font9);
}
static HWND mkButton(HWND p, int id, const wchar_t *t, int x, int y, int w, int h) {
    return mkCtl(p, L"Button", t, 0, BS_PUSHBUTTON, x, y, w, h, id, g_font9);
}

// ---------------- 列表刷新 ----------------
static void setRow(HWND list, int row, int col, const std::wstring &s) {
    LVITEMW it{};
    it.iItem = row; it.iSubItem = col; it.pszText = (LPWSTR)s.c_str();
    ListView_SetItemText(list, row, col, (LPWSTR)s.c_str());
}
static void refreshList(bool rebuild) {
    if (!g_hList) return;
    long long now = nowSec();
    if (!rebuild) {
        int n = ListView_GetItemCount(g_hList);
        for (int i = 0; i < n && i < (int)g_tasks.size(); ++i) {
            long long remain = g_tasks[i].target - now;
            setRow(g_hList, i, 3, fmtRemaining(remain));
            setRow(g_hList, i, 4, remain > 0 ? L"进行中" : L"已触发");
        }
        return;
    }
    ListView_DeleteAllItems(g_hList);
    for (size_t i = 0; i < g_tasks.size(); ++i) {
        const Task &t = g_tasks[i];
        LVITEMW it{};
        it.mask = LVIF_TEXT; it.iItem = (int)i; it.iSubItem = 0;
        it.pszText = (LPWSTR)(t.type == L"countdown" ? L"倒计时" : L"闹钟");
        ListView_InsertItem(g_hList, &it);
        std::wstring target = (t.type == L"countdown")
            ? (L"时长 " + fmtRemaining(t.total))
            : (t.target_str.empty() ? fmtDateTime(t.target) : t.target_str);
        setRow(g_hList, (int)i, 1, t.title);
        setRow(g_hList, (int)i, 2, target);
        setRow(g_hList, (int)i, 3, fmtRemaining(t.target - now));
        setRow(g_hList, (int)i, 4, (t.target - now) > 0 ? L"进行中" : L"已触发");
    }
}

// ---------------- 添加任务 ----------------
static void addCountdown() {
    long long d, h, m, s;
    if (!getIntCtl(g_cdCtls[1], d) || !getIntCtl(g_cdCtls[2], h) ||
        !getIntCtl(g_cdCtls[3], m) || !getIntCtl(g_cdCtls[4], s)) {
        warnBox(L"输入错误", L"倒计时时长必须是整数。"); return;
    }
    long long total = d * 86400 + h * 3600 + m * 60 + s;
    if (total <= 0) { warnBox(L"输入错误", L"倒计时时长必须大于 0 秒。"); return; }
    std::wstring title = ctlText(g_cdCtls[0]);
    if (title.empty()) title = L"倒计时";
    Task t;
    t.id = newId(); t.type = L"countdown"; t.title = title;
    t.total = total; t.target = nowSec() + total;
    g_tasks.push_back(t);
    saveTasks(); refreshList(true);
}
static void syncDayRange() {
    long long y, mo;
    if (!getIntCtl(g_alCtls[1], y) || !getIntCtl(g_alCtls[2], mo)) return;
    if (y < 1 || y > 9999 || mo < 1 || mo > 12) return;
    int maxD = daysInMonth((int)y, (int)mo);
    long long d;
    if (getIntCtl(g_alCtls[3], d) && d > maxD) setIntCtl(g_alCtls[3], maxD);
}
static void addAlarm() {
    long long y, mo, d, h, mi, se;
    if (!getIntCtl(g_alCtls[1], y) || !getIntCtl(g_alCtls[2], mo) ||
        !getIntCtl(g_alCtls[3], d) || !getIntCtl(g_alCtls[4], h) ||
        !getIntCtl(g_alCtls[5], mi) || !getIntCtl(g_alCtls[6], se)) {
        warnBox(L"输入错误", L"日期时间必须是整数。"); return;
    }
    if (y < 1 || y > 9999 || mo < 1 || mo > 12 || d < 1 || d > daysInMonth((int)y, (int)mo) ||
        h < 0 || h > 23 || mi < 0 || mi > 59 || se < 0 || se > 59) {
        wchar_t msg[128];
        swprintf(msg, 128, L"无效的日期：%lld年%lld月%lld日", y, mo, d);
        warnBox(L"日期错误", msg); return;
    }
    long long target = systemTimeToUnix((int)y, (int)mo, (int)d, (int)h, (int)mi, (int)se);
    if (target <= nowSec()) {
        warnBox(L"时间错误", L"目标时间已经过去，请设置将来的时间。"); return;
    }
    std::wstring title = ctlText(g_alCtls[0]);
    if (title.empty()) title = L"闹钟";
    wchar_t tbuf[64];
    swprintf(tbuf, 64, L"%04lld-%02lld-%02lld %02lld:%02lld:%02lld", y, mo, d, h, mi, se);
    Task t;
    t.id = newId(); t.type = L"alarm"; t.title = title;
    t.target = target; t.target_str = tbuf;
    g_tasks.push_back(t);
    saveTasks(); refreshList(true);
}
static void deleteSelected() {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    if (sel < 0) { infoBox(L"提示", L"请先在列表中选择要删除的任务。"); return; }
    if (sel < (int)g_tasks.size()) g_tasks.erase(g_tasks.begin() + sel);
    saveTasks(); refreshList(true);
}

// ---------------- 定时检查 ----------------
static void tick() {
    long long now = nowSec();
    std::vector<Task*> fired;
    std::vector<int> keep;
    for (size_t i = 0; i < g_tasks.size(); ++i) {
        if (g_tasks[i].target <= now) fired.push_back(&g_tasks[i]);
        else keep.push_back((int)i);
    }
    if (!fired.empty()) {
        std::vector<Task> survivors;
        for (int idx : keep) survivors.push_back(g_tasks[idx]);
        g_tasks = survivors;
        saveTasks(); refreshList(true);
        fireAlerts(fired);
    } else {
        refreshList(false);
    }
}

// ---------------- 主窗口过程 ----------------
static LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_hwnd = h;
        HDC dc = GetDC(h);
        int lpy = GetDeviceCaps(dc, LOGPIXELSY);
        g_font9  = CreateFontW(-MulDiv(9, lpy, 72), 0,0,0, FW_NORMAL, 0,0,0,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");
        g_font9b = CreateFontW(-MulDiv(9, lpy, 72), 0,0,0, FW_BOLD, 0,0,0,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");
        g_font10 = CreateFontW(-MulDiv(10, lpy, 72), 0,0,0, FW_NORMAL, 0,0,0,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei");
        ReleaseDC(h, dc);
        g_bgBrush = CreateSolidBrush(RGB(240, 240, 240));

        // Tab：只显示标签头行（高度约 28），面板内容放在其下方
        g_tab = mkCtl(h, WC_TABCONTROLW, L"", 0, TCS_TABS, 20, 12, 636, 30, IDC_TAB, g_font9);
        TCITEMW ti{};
        ti.mask = TCIF_TEXT;
        ti.pszText = (LPWSTR)L"  添加倒计时  ";
        TabCtrl_InsertItem(g_tab, 0, &ti);
        ti.pszText = (LPWSTR)L"  添加闹钟  ";
        TabCtrl_InsertItem(g_tab, 1, &ti);

        // 倒计时面板控件（y≈52，位于标签头下方）
        g_cdLbls[0] = mkLabel(h, L"标题:", 28, 60, 40, 20);
        g_cdCtls[0] = mkEdit(h, IDC_CD_TITLE, L"倒计时", 70, 56, 110, 24);
        struct { int id; const wchar_t *u; const wchar_t *v; int x; } cds[] = {
            {IDC_CD_D, L"天", L"0",  190}, {IDC_CD_H, L"时", L"0",  280},
            {IDC_CD_M, L"分", L"10", 370}, {IDC_CD_S, L"秒", L"0",  460},
        };
        for (int i = 0; i < 4; ++i) {
            g_cdCtls[i+1] = mkEdit(h, cds[i].id, cds[i].v, cds[i].x, 56, 42, 24, true);
            g_cdLbls[i+1] = mkLabel(h, cds[i].u, cds[i].x + 44, 60, 16, 20);
        }
        g_cdCtls[5] = mkButton(h, IDC_BTN_CD, L"开始倒计时", 500, 55, 140, 26);
        g_cdHint = mkLabel(h, L"设置天 / 时 / 分 / 秒后点击「开始倒计时」，任务会加入下方列表。", 28, 96, 600, 20);

        // 闹钟面板控件（初始隐藏）
        g_alLbls[0] = mkLabel(h, L"标题:", 28, 60, 40, 20);
        g_alCtls[0] = mkEdit(h, IDC_AL_TITLE, L"闹钟", 70, 56, 90, 24);
        struct { int id; const wchar_t *u; int x, w; } als[] = {
            {IDC_AL_Y,  L"年", 172, 52}, {IDC_AL_MO, L"月", 242, 36},
            {IDC_AL_D,  L"日", 298, 36}, {IDC_AL_H,  L"时", 354, 36},
            {IDC_AL_MI, L"分", 410, 36}, {IDC_AL_SE, L"秒", 466, 36},
        };
        SYSTEMTIME st{}; GetLocalTime(&st);
        long long init[] = {st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, 0};
        for (int i = 0; i < 6; ++i) {
            wchar_t b[16]; swprintf(b, 16, L"%d", (int)init[i]);
            g_alCtls[i+1] = mkEdit(h, als[i].id, b, als[i].x, 56, als[i].w, 24, true);
            g_alLbls[i+1] = mkLabel(h, als[i].u, als[i].x + als[i].w + 2, 60, 16, 20);
        }
        g_alCtls[8] = mkButton(h, IDC_BTN_AL, L"添加闹钟", 500, 55, 140, 26);
        g_alHint = mkLabel(h, L"年 / 月变化会自动校正当月天数；目标时间必须晚于当前时间。", 28, 96, 600, 20);
        for (int i = 0; i < 9; ++i) ShowWindow(g_alCtls[i], SW_HIDE);
        for (int i = 0; i < 7; ++i) ShowWindow(g_alLbls[i], SW_HIDE);
        ShowWindow(g_alHint, SW_HIDE);

        // 任务列表 + 分组框标题
        mkLabel(h, L"任务列表", 20, 146, 70, 20);
        g_hList = mkCtl(h, WC_LISTVIEWW, L"", WS_EX_CLIENTEDGE,
            LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER,
            20, 168, 636, 322, IDC_LIST, g_font9);
        ListView_SetExtendedListViewStyle(g_hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
        const wchar_t *heads[] = {L"类型", L"标题", L"目标时间 / 时长", L"剩余时间", L"状态"};
        int widths[] = {72, 150, 196, 120, 70};
        for (int i = 0; i < 5; ++i) {
            LVCOLUMNW col{};
            col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            col.pszText = (LPWSTR)heads[i]; col.cx = widths[i]; col.iSubItem = i;
            ListView_InsertColumn(g_hList, i, &col);
        }

        // 底部
        mkButton(h, IDC_BTN_DEL, L"删除选中任务", 20, 506, 120, 28);
        g_hAuto = mkCtl(h, L"Button", L"开机自启动", 0, BS_AUTOCHECKBOX,
            160, 510, 110, 22, IDC_AUTO, g_font9);
        if (getAutostart()) SendMessageW(g_hAuto, BM_SETCHECK, BST_CHECKED, 0);
        mkLabel(h, L"到时自动播放提示音并弹窗，任务触发后自动移除。", 300, 512, 356, 20);

        // 图标
        HICON ic = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTCOLOR);
        if (ic) { SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)ic); SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)ic); }

        loadTasks();
        if (g_needResave) saveTasks();  // 写回旧数据校正后的正确时间戳
        refreshList(true);
        SetTimer(h, IDC_TIMER, 200, nullptr);
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR*)lp;
        if (nm->idFrom == IDC_TAB && nm->code == TCN_SELCHANGE) {
            int sel = TabCtrl_GetCurSel(g_tab);
            for (int i = 0; i < 6; ++i) ShowWindow(g_cdCtls[i], sel == 0 ? SW_SHOW : SW_HIDE);
            for (int i = 0; i < 5; ++i) ShowWindow(g_cdLbls[i], sel == 0 ? SW_SHOW : SW_HIDE);
            ShowWindow(g_cdHint, sel == 0 ? SW_SHOW : SW_HIDE);
            for (int i = 0; i < 9; ++i) ShowWindow(g_alCtls[i], sel == 1 ? SW_SHOW : SW_HIDE);
            for (int i = 0; i < 7; ++i) ShowWindow(g_alLbls[i], sel == 1 ? SW_SHOW : SW_HIDE);
            ShowWindow(g_alHint, sel == 1 ? SW_SHOW : SW_HIDE);
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        switch (id) {
        case IDC_BTN_CD:  addCountdown(); break;
        case IDC_BTN_AL:  addAlarm(); break;
        case IDC_BTN_DEL: deleteSelected(); break;
        case IDC_AUTO: {
            bool want = SendMessageW(g_hAuto, BM_GETCHECK, 0, 0) == BST_CHECKED;
            if (!setAutostart(want)) {
                SendMessageW(g_hAuto, BM_SETCHECK, want ? BST_UNCHECKED : BST_CHECKED, 0);
                warnBox(L"失败", L"写入注册表失败，无法设置开机自启动。");
            }
            break;
        }
        case IDC_AL_Y: case IDC_AL_MO:
            if (HIWORD(wp) == EN_KILLFOCUS) syncDayRange();
            break;
        }
        return 0;
    }
    case WM_TIMER:
        if (wp == IDC_TIMER) tick();
        return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, RGB(0, 0, 0));
        SetBkColor(dc, RGB(240, 240, 240));
        return (LRESULT)g_bgBrush;
    }
    case WM_ERASEBKGND: {
        HDC dc = (HDC)wp;
        RECT rc; GetClientRect(h, &rc);
        FillRect(dc, &rc, g_bgBrush);
        // 任务列表分组框边框
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(188, 188, 188));
        HPEN op = (HPEN)SelectObject(dc, pen);
        Rectangle(dc, 16, 156, 660, 494);
        DeleteObject(SelectObject(dc, op));
        return 1;
    }
    case WM_CLOSE:
        KillTimer(h, IDC_TIMER);
        stopSound();
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if (g_font9) DeleteObject(g_font9);
        if (g_font9b) DeleteObject(g_font9b);
        if (g_font10) DeleteObject(g_font10);
        if (g_bgBrush) DeleteObject(g_bgBrush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int cmdShow) {
    g_hInst = hInst;
    // DPI 感知
    HMODULE u32 = LoadLibraryW(L"user32.dll");
    if (u32) {
        typedef BOOL (WINAPI *PFN)(DPI_AWARENESS_CONTEXT);
        PFN f = (PFN)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
        if (f) f((DPI_AWARENESS_CONTEXT)-4);
        else {
            typedef BOOL (WINAPI *PFN2)();
            PFN2 f2 = (PFN2)GetProcAddress(u32, "SetProcessDpiAware");
            if (f2) f2();
        }
        FreeLibrary(u32);
    }
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icc);
    CoInitialize(nullptr);

    WNDCLASSW wc{};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"AlarmClockCppClass";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTCOLOR);
    RegisterClassW(&wc);

    WNDCLASSW ac{};
    ac.lpfnWndProc = alertProc;
    ac.hInstance = hInst;
    ac.lpszClassName = L"AlarmAlertClass";
    ac.hCursor = LoadCursor(nullptr, IDC_ARROW);
    ac.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassW(&ac);

    RECT cr = {0, 0, 680, 560};
    AdjustWindowRectEx(&cr, WS_OVERLAPPEDWINDOW, FALSE, 0);
    int ww = cr.right - cr.left, wh = cr.bottom - cr.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;
    HWND h = CreateWindowExW(0, L"AlarmClockCppClass", L"闹钟",
        WS_OVERLAPPEDWINDOW, sx, sy, ww, wh, nullptr, nullptr, hInst, nullptr);
    if (!h) return 1;
    ShowWindow(h, cmdShow);
    UpdateWindow(h);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CoUninitialize();
    return 0;
}
