// 生辰钟 AgeClock —— C++ 原生重写版
// 功能与 Python 版一致：实时年龄（整数.12 位小数）、已度过天数、距下个生日、
// 出生日期设置与校验、生日祝福旋律、INI 持久化。单文件静态链接，无运行时依赖。
#include <windows.h>
#include <commctrl.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "winmm.lib")

// ---------------- 控件 ID ----------------
enum {
    IDC_AGE = 100, IDC_DAYS, IDC_NEXT,
    IDC_EDT_Y, IDC_EDT_M, IDC_EDT_D,
    IDC_BTN_SAVE, IDC_BTN_TEST,
    IDC_STATUS, IDC_TIMER = 1
};

// ---------------- 全局状态 ----------------
static HINSTANCE g_hInst = nullptr;
static HWND g_hwnd = nullptr;
static HBRUSH g_bgBrush = nullptr, g_blackBrush = nullptr;
static HFONT g_fYaHei11 = nullptr, g_fYaHei12 = nullptr, g_fYaHei13 = nullptr;
static HFONT g_fYaHei14 = nullptr, g_fConsolas16 = nullptr, g_fConsolas28 = nullptr;

static bool  g_hasBirth = false;
static int   g_by = 2000, g_bm = 1, g_bd = 1;
static long long g_birthDay = 0;
static int   g_lastIntAge = 0;
static bool  g_soundArmed = false;
static bool  g_statusError = false;
static std::wstring g_statusText;

// ---------------- 日期算法（与 Python 版逐行对应） ----------------
static bool isLeap(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}
static int daysInMonth(int y, int m) {
    static const int dm[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (m < 1 || m > 12) return 0;
    if (m == 2 && isLeap(y)) return 29;
    return dm[m - 1];
}
// Howard Hinnant: 公历 -> 序列日（1970-01-01 = 0）
static long long daysFromCivil(int y, int m, int d) {
    y -= (m <= 2) ? 1 : 0;
    long long era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - static_cast<int>(era * 400);
    int mp = m + (m > 2 ? -3 : 9);
    int doy = (153 * mp + 2) / 5 + d - 1;
    long long doe = (long long)yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static long long annivDay(int y, int m, int d) {
    if (m == 2 && d == 29 && !isLeap(y)) { m = 3; d = 1; }
    return daysFromCivil(y, m, d);
}
static double serialNow() {
    SYSTEMTIME st; GetLocalTime(&st);
    long long d = daysFromCivil(st.wYear, st.wMonth, st.wDay);
    double frac = (st.wHour * 3600.0 + st.wMinute * 60.0 + st.wSecond +
                   st.wMilliseconds / 1000.0) / 86400.0;
    return (double)d + frac;
}
static std::wstring fmtAge(double age) {
    if (age < 0) return L"--.------------";
    long long ip = (long long)std::floor(age);
    long long fp = (long long)std::floor((age - ip) * 1000000000000.0 + 0.5);
    if (fp >= 1000000000000LL) { fp -= 1000000000000LL; ip += 1; }
    wchar_t buf[64];
    swprintf(buf, 64, L"%lld.%012lld", ip, fp);
    return buf;
}

// ---------------- INI 读写（兼容 Python configparser 格式） ----------------
static std::wstring iniPath() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(g_hInst, path, MAX_PATH);
    std::wstring p(path);
    size_t slash = p.find_last_of(L"\\/");
    if (slash != std::wstring::npos) p = p.substr(0, slash + 1);
    return p + L"age_clock.ini";
}
static bool loadIni(int &y, int &m, int &d) {
    std::string raw;
    FILE *f = _wfopen(iniPath().c_str(), L"rb");
    if (!f) return false;
    char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    raw = buf;
    int vy = -1, vm = -1, vd = -1;
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t eol = raw.find('\n', pos);
        if (eol == std::string::npos) eol = raw.size();
        std::string line = raw.substr(pos, eol - pos);
        pos = eol + 1;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq), val = line.substr(eq + 1);
        key.erase(0, key.find_first_not_of(" \t\r"));
        key.erase(key.find_last_not_of(" \t\r") + 1);
        val.erase(0, val.find_first_not_of(" \t\r"));
        val.erase(val.find_last_not_of(" \t\r") + 1);
        if (key == "year")  vy = atoi(val.c_str());
        else if (key == "month") vm = atoi(val.c_str());
        else if (key == "day")   vd = atoi(val.c_str());
    }
    if (vy < 1900 || vm < 1 || vm > 12 || vd < 1) return false;
    y = vy; m = vm; d = vd;
    return true;
}
static void saveIni(int y, int m, int d) {
    FILE *f = _wfopen(iniPath().c_str(), L"wb");
    if (!f) return;
    fprintf(f, "[birthday]\r\nyear = %d\r\nmonth = %d\r\nday = %d\r\n", y, m, d);
    fclose(f);
}

// ---------------- 生日祝福旋律（与 Python 版 25 音符完全一致） ----------------
struct Note { double freq; double beats; };
static const Note MELODY[] = {
    {392.0,0.75},{392.0,0.25},{440.0,1},{392.0,1},{523.25,1},{493.88,2},
    {392.0,0.75},{392.0,0.25},{440.0,1},{392.0,1},{587.33,1},{523.25,2},
    {392.0,0.75},{392.0,0.25},{783.99,1},{659.25,1},{523.25,1},{493.88,1},{440.0,2},
    {698.46,0.75},{698.46,0.25},{659.25,1},{523.25,1},{587.33,1},{523.25,2.5}
};
static const int NOTE_COUNT = sizeof(MELODY) / sizeof(MELODY[0]);
static const int SAMPLE_RATE = 22050;
static const double BEAT_SEC = 0.36;

static void put16(std::vector<unsigned char> &v, size_t off, int val) {
    v[off]     = (unsigned char)(val & 0xFF);
    v[off + 1] = (unsigned char)((val >> 8) & 0xFF);
}
static void put32(std::vector<unsigned char> &v, size_t off, int val) {
    for (int i = 0; i < 4; ++i) v[off + i] = (unsigned char)((val >> (8 * i)) & 0xFF);
}
static std::vector<unsigned char> buildWav() {
    int totalSamples = 0;
    for (int i = 0; i < NOTE_COUNT; ++i)
        totalSamples += (int)(MELODY[i].beats * BEAT_SEC * SAMPLE_RATE);
    int dataBytes = totalSamples * 2;
    std::vector<unsigned char> buf(44 + dataBytes, 0);
    const char *riff = "RIFF", *wave = "WAVE", *fmt = "fmt ", *data = "data";
    memcpy(&buf[0], riff, 4);  put32(buf, 4, 36 + dataBytes);
    memcpy(&buf[8], wave, 4);  memcpy(&buf[12], fmt, 4);
    put32(buf, 16, 16); put16(buf, 20, 1); put16(buf, 22, 1);
    put32(buf, 24, SAMPLE_RATE); put32(buf, 28, SAMPLE_RATE * 2);
    put16(buf, 32, 2); put16(buf, 34, 16);
    memcpy(&buf[36], data, 4); put32(buf, 40, dataBytes);

    size_t pos = 44;
    const int atk = (int)(0.02 * SAMPLE_RATE);
    const int rel = (int)(0.08 * SAMPLE_RATE);
    for (int n = 0; n < NOTE_COUNT; ++n) {
        double freq = MELODY[n].freq;
        int L = (int)(MELODY[n].beats * BEAT_SEC * SAMPLE_RATE);
        int aud = (int)(L * 0.92);
        for (int i = 0; i < L; ++i) {
            double v = 0.0;
            if (i < aud) {
                double t = (double)i / SAMPLE_RATE;
                double env = 1.0;
                if (i < atk) env = (double)i / atk;
                else if (i > aud - rel) env = (double)(aud - i) / rel;
                v = (std::sin(2 * 3.141592653589793 * freq * t)
                     + 0.18 * std::sin(4 * 3.141592653589793 * freq * t)
                     + 0.06 * std::sin(6 * 3.141592653589793 * freq * t)) * env * 0.5;
            }
            int val = (int)(v * 32767);
            if (val < -32768) val = -32768;
            if (val > 32767) val = 32767;
            put16(buf, pos, val);
            pos += 2;
        }
    }
    return buf;
}
static DWORD WINAPI playThread(LPVOID) {
    std::vector<unsigned char> *wav = new std::vector<unsigned char>(buildWav());
    PlaySoundW((LPCWSTR)wav->data(), nullptr, SND_MEMORY | SND_NODEFAULT);
    delete wav;
    return 0;
}
static void playBlessing() {
    HANDLE h = CreateThread(nullptr, 0, playThread, nullptr, 0, nullptr);
    if (h) CloseHandle(h);
}

// ---------------- 控件辅助 ----------------
static HWND mkStatic(HWND parent, int id, const wchar_t *text, int x, int y, int w, int ht, HFONT f, DWORD style = SS_LEFT) {
    HWND h = CreateWindowExW(0, L"Static", text, WS_CHILD | WS_VISIBLE | style,
                             x, y, w, ht, parent, (HMENU)(INT_PTR)id, g_hInst, nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)f, TRUE);
    return h;
}
static HWND mkEdit(HWND parent, int id, int x, int y, int w, int ht, int maxLen) {
    HWND h = CreateWindowExW(WS_EX_CLIENTEDGE, L"Edit", L"",
                             WS_CHILD | WS_VISIBLE | ES_CENTER | ES_AUTOHSCROLL | ES_NUMBER,
                             x, y, w, ht, parent, (HMENU)(INT_PTR)id, g_hInst, nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)g_fYaHei14, TRUE);
    SendMessageW(h, EM_LIMITTEXT, maxLen, 0);
    return h;
}
static HWND mkButton(HWND parent, int id, const wchar_t *text, int x, int y, int w, int ht) {
    HWND h = CreateWindowExW(0, L"Button", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                             x, y, w, ht, parent, (HMENU)(INT_PTR)id, g_hInst, nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)g_fYaHei12, TRUE);
    return h;
}
static int getInt(HWND parent, int id) {
    wchar_t buf[32];
    GetWindowTextW(GetDlgItem(parent, id), buf, 32);
    return _wtoi(buf);
}
static void setStatus(const wchar_t *msg, bool err) {
    g_statusText = msg;
    g_statusError = err;
    InvalidateRect(g_hwnd, nullptr, TRUE);
}

// ---------------- 显示更新 ----------------
static void updateDisplay(bool allowSound) {
    if (!g_hasBirth) {
        SetWindowTextW(GetDlgItem(g_hwnd, IDC_AGE), L"--.------------");
        SetWindowTextW(GetDlgItem(g_hwnd, IDC_DAYS), L"-- 天");
        SetWindowTextW(GetDlgItem(g_hwnd, IDC_NEXT), L"-- 天");
        return;
    }
    SYSTEMTIME st; GetLocalTime(&st);
    double nowD = serialNow();
    int y = st.wYear;
    long long lastA = annivDay(y, g_bm, g_bd);
    if (lastA > nowD) { y -= 1; lastA = annivDay(y, g_bm, g_bd); }
    long long nextA = annivDay(y + 1, g_bm, g_bd);

    int intAge = y - g_by;
    double frac = (nextA != lastA) ? (nowD - lastA) / (double)(nextA - lastA) : 0.0;
    if (frac < 0) frac = 0;
    if (frac >= 1) frac = 0.999999999999999;
    std::wstring age = fmtAge(intAge + frac);
    SetWindowTextW(GetDlgItem(g_hwnd, IDC_AGE), age.c_str());

    wchar_t buf[64];
    swprintf(buf, 64, L"%.1f 天", nowD - (double)g_birthDay);
    SetWindowTextW(GetDlgItem(g_hwnd, IDC_DAYS), buf);
    swprintf(buf, 64, L"%.1f 天", (double)nextA - nowD);
    SetWindowTextW(GetDlgItem(g_hwnd, IDC_NEXT), buf);

    if (g_soundArmed && allowSound && intAge > g_lastIntAge) {
        playBlessing();
        setStatus(L"生日快乐！Happy Birthday！又长大了一岁～", false);
    }
    g_lastIntAge = intAge;
    g_soundArmed = true;
}

static void onSave() {
    int y = getInt(g_hwnd, IDC_EDT_Y);
    int m = getInt(g_hwnd, IDC_EDT_M);
    int d = getInt(g_hwnd, IDC_EDT_D);
    if (y < 1900 || y > 2100 || m < 1 || m > 12 || d < 1) {
        setStatus(L"输入有误：年/月/日都必须是数字", true); return;
    }
    SYSTEMTIME st; GetLocalTime(&st);
    if (y > st.wYear) {
        wchar_t msg[128];
        swprintf(msg, 128, L"年份无效：请输入 1900 ~ %d 之间的年份", st.wYear);
        setStatus(msg, true); return;
    }
    int maxD = daysInMonth(y, m);
    if (d > maxD) {
        wchar_t msg[160];
        const wchar_t *extra = (m == 2) ? (isLeap(y) ? L"（闰年）" : L"（平年）") : L"";
        swprintf(msg, 160, L"日期无效：%d年%d月只有 %d 天%s", y, m, maxD, extra);
        setStatus(msg, true); return;
    }
    long long sd0 = daysFromCivil(y, m, d);
    long long today = daysFromCivil(st.wYear, st.wMonth, st.wDay);
    if (sd0 > today) { setStatus(L"出生日期不能晚于今天", true); return; }

    g_by = y; g_bm = m; g_bd = d; g_birthDay = sd0;
    g_hasBirth = true; g_soundArmed = false;
    saveIni(y, m, d);
    updateDisplay(false);
    setStatus(L"出生日期已保存，计时开始", false);
}

// ---------------- 窗口过程 ----------------
static LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_hwnd = h;
        HDC dc = GetDC(h);
        g_fYaHei11 = CreateFontW(-MulDiv(11, GetDeviceCaps(dc, LOGPIXELSY), 72), 0,0,0, FW_NORMAL,
            0,0,0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
            DEFAULT_PITCH, L"Microsoft YaHei");
        g_fYaHei12 = CreateFontW(-MulDiv(12, GetDeviceCaps(dc, LOGPIXELSY), 72), 0,0,0, FW_NORMAL,
            0,0,0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
            DEFAULT_PITCH, L"Microsoft YaHei");
        g_fYaHei13 = CreateFontW(-MulDiv(13, GetDeviceCaps(dc, LOGPIXELSY), 72), 0,0,0, FW_BOLD,
            0,0,0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
            DEFAULT_PITCH, L"Microsoft YaHei");
        g_fYaHei14 = CreateFontW(-MulDiv(14, GetDeviceCaps(dc, LOGPIXELSY), 72), 0,0,0, FW_NORMAL,
            0,0,0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
            DEFAULT_PITCH, L"Microsoft YaHei");
        g_fConsolas16 = CreateFontW(-MulDiv(16, GetDeviceCaps(dc, LOGPIXELSY), 72), 0,0,0, FW_NORMAL,
            0,0,0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
            DEFAULT_PITCH, L"Consolas");
        g_fConsolas28 = CreateFontW(-MulDiv(28, GetDeviceCaps(dc, LOGPIXELSY), 72), 0,0,0, FW_BOLD,
            0,0,0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
            DEFAULT_PITCH, L"Consolas");
        ReleaseDC(h, dc);
        g_bgBrush = CreateSolidBrush(RGB(245,245,245));
        g_blackBrush = CreateSolidBrush(RGB(26,26,26));

        mkStatic(h, 0, L"当前年龄（岁）", 20, 10, 200, 20, g_fYaHei13);
        mkStatic(h, IDC_AGE, L"--.------------", 24, 36, 552, 48, g_fConsolas28, SS_CENTER);
        mkStatic(h, 0, L"已度过天数（含今天已过时间）", 20, 98, 280, 20, g_fYaHei13);
        mkStatic(h, 0, L"距下一个生日", 320, 98, 200, 20, g_fYaHei13);
        mkStatic(h, IDC_DAYS, L"-- 天", 24, 124, 272, 26, g_fConsolas16, SS_CENTER);
        mkStatic(h, IDC_NEXT, L"-- 天", 324, 124, 252, 26, g_fConsolas16, SS_CENTER);

        mkStatic(h, 0, L"出生日期", 41, 189, 60, 22, g_fYaHei13);
        mkEdit(h, IDC_EDT_Y, 102, 187, 70, 26, 4);
        mkStatic(h, 0, L"年", 178, 189, 20, 22, g_fYaHei13);
        mkEdit(h, IDC_EDT_M, 200, 187, 44, 26, 2);
        mkStatic(h, 0, L"月", 250, 189, 20, 22, g_fYaHei13);
        mkEdit(h, IDC_EDT_D, 272, 187, 44, 26, 2);
        mkStatic(h, 0, L"日", 322, 189, 20, 22, g_fYaHei13);
        mkButton(h, IDC_BTN_SAVE, L"保存", 360, 185, 62, 28);
        mkButton(h, IDC_BTN_TEST, L"试听祝福", 434, 185, 74, 28);
        mkStatic(h, 0,
            L"闰年规则：能被 4 整除但不能被 100 整除，或能被 400 整除。\n"
            L"2 月 29 日生日在非闰年按 3 月 1 日计算；生日当天 0 点自动播放祝福旋律。",
            41, 228, 518, 40, g_fYaHei11);

        HWND edits[] = { GetDlgItem(h, IDC_EDT_Y), GetDlgItem(h, IDC_EDT_M), GetDlgItem(h, IDC_EDT_D) };

        int iy, im, id;
        if (loadIni(iy, im, id)) {
            g_by = iy; g_bm = im; g_bd = id;
            g_birthDay = daysFromCivil(iy, im, id);
            g_hasBirth = true;
            wchar_t b[16];
            swprintf(b, 16, L"%d", iy); SetWindowTextW(edits[0], b);
            swprintf(b, 16, L"%d", im); SetWindowTextW(edits[1], b);
            swprintf(b, 16, L"%d", id); SetWindowTextW(edits[2], b);
            setStatus(L"已加载上次保存的出生日期", false);
        }
        HICON hIcon = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTCOLOR);
        if (hIcon) {
            SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
            SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
        }
        SetTimer(h, IDC_TIMER, 1000, nullptr);
        updateDisplay(false);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        // 分组框（与 Python LabelFrame 对齐）
        RECT grp = {20, 168, 580, 310};
        HPEN oldPen = (HPEN)SelectObject(dc, CreatePen(PS_SOLID, 1, RGB(154,154,154)));
        Rectangle(dc, grp.left, grp.top, grp.right, grp.bottom);
        DeleteObject(SelectObject(dc, oldPen));
        RECT legend = {28, 159, 190, 178};
        SetBkColor(dc, RGB(245,245,245));
        SetTextColor(dc, RGB(51,51,51));
        HFONT oldFont = (HFONT)SelectObject(dc, g_fYaHei13);
        DrawTextW(dc, L"出生日期设置（公历）", -1, &legend, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, oldFont);

        // 三个黑色数码显示框的 2px 立体边框
        RECT boxes[] = {
            {20,34,580,86}, {20,122,300,154}, {320,122,580,154}
        };
        for (int i = 0; i < 3; ++i) {
            RECT r = boxes[i];
            for (int k = 0; k < 2; ++k) {
                HPEN p = CreatePen(PS_SOLID, 1, RGB(122,122,122));
                HPEN op = (HPEN)SelectObject(dc, p);
                MoveToEx(dc, r.left + k, r.bottom - 1 - k, nullptr);
                LineTo(dc, r.left + k, r.top + k);
                LineTo(dc, r.right - 1 - k, r.top + k);
                DeleteObject(SelectObject(dc, op));
                p = CreatePen(PS_SOLID, 1, RGB(255,255,255));
                op = (HPEN)SelectObject(dc, p);
                MoveToEx(dc, r.right - 1 - k, r.top + k, nullptr);
                LineTo(dc, r.right - 1 - k, r.bottom - 1 - k);
                LineTo(dc, r.left + k, r.bottom - 1 - k);
                DeleteObject(SelectObject(dc, op));
            }
        }
        // 状态栏
        RECT sr = {20, 318, 580, 340};
        SetBkColor(dc, RGB(245,245,245));
        SetTextColor(dc, g_statusError ? RGB(200,30,30) : RGB(0,130,60));
        oldFont = (HFONT)SelectObject(dc, g_fYaHei12);
        DrawTextW(dc, g_statusText.c_str(), -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(dc, oldFont);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        HWND ctl = (HWND)lp;
        int id = GetDlgCtrlID(ctl);
        if (id == IDC_AGE || id == IDC_DAYS || id == IDC_NEXT) {
            SetTextColor(dc, RGB(255,255,255));
            SetBkColor(dc, RGB(26,26,26));
            return (LRESULT)g_blackBrush;
        }
        SetTextColor(dc, RGB(0,0,0));
        SetBkColor(dc, RGB(245,245,245));
        return (LRESULT)g_bgBrush;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_BTN_SAVE) onSave();
        else if (id == IDC_BTN_TEST) {
            playBlessing();
            setStatus(L"正在试听祝福旋律……", false);
        }
        return 0;
    }
    case WM_TIMER:
        if (wp == IDC_TIMER) updateDisplay(true);
        return 0;
    case WM_CLOSE:
        KillTimer(h, IDC_TIMER);
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if (g_fYaHei11) DeleteObject(g_fYaHei11);
        if (g_fYaHei12) DeleteObject(g_fYaHei12);
        if (g_fYaHei13) DeleteObject(g_fYaHei13);
        if (g_fYaHei14) DeleteObject(g_fYaHei14);
        if (g_fConsolas16) DeleteObject(g_fConsolas16);
        if (g_fConsolas28) DeleteObject(g_fConsolas28);
        if (g_bgBrush) DeleteObject(g_bgBrush);
        if (g_blackBrush) DeleteObject(g_blackBrush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int cmdShow) {
    g_hInst = hInst;
    // DPI 感知
    HMODULE user32 = LoadLibraryW(L"user32.dll");
    if (user32) {
        typedef BOOL (WINAPI *PFN)(DPI_AWARENESS_CONTEXT);
        PFN setCtx = (PFN)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (setCtx) setCtx((DPI_AWARENESS_CONTEXT)-4); // PER_MONITOR_AWARE_V2
        else {
            typedef BOOL (WINAPI *PFN2)();
            PFN2 setAware = (PFN2)GetProcAddress(user32, "SetProcessDPIAware");
            if (setAware) setAware();
        }
        FreeLibrary(user32);
    }
    InitCommonControls();

    WNDCLASSW wc = {};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"AgeClockCppClass";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTCOLOR);
    RegisterClassW(&wc);

    RECT cr = {0, 0, 600, 358};
    AdjustWindowRectEx(&cr, WS_OVERLAPPEDWINDOW, FALSE, 0);
    int ww = cr.right - cr.left, wh = cr.bottom - cr.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;
    HWND h = CreateWindowExW(0, L"AgeClockCppClass", L"生辰钟 AgeClock",
                             WS_OVERLAPPEDWINDOW, sx, sy, ww, wh, nullptr, nullptr, hInst, nullptr);
    if (!h) return 1;
    ShowWindow(h, cmdShow);
    UpdateWindow(h);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
