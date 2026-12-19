// Calculator — 仿自带计算器（标准/科学/程序员/日期计算 + 13 转换器）
// 作者: Xuanhhx  |  https://github.com/xuanhhx/calculator
// 原生 Win32 / GDI，静态链接，零运行时依赖，支持 23 个 BCP 47 语言/地区变体（含 RTL）
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <winhttp.h>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <ctime>
#include "Locales.h"

// ============================ 常量与全局状态 ============================
static const DWORD WIN_STYLE = WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
static const wchar_t CLASS_MAIN[] = L"XuanhhxWin10Calc";
static const wchar_t CLASS_ABOUT[] = L"XuanhhxCalcAbout";
static const wchar_t CLASS_CAL[]   = L"XuanhhxCalcDatePicker";
static const wchar_t REG_PATH[]   = L"Software\\Xuanhhx\\Calculator";

static HINSTANCE g_hInst = nullptr;
static HWND g_hwnd = nullptr, g_about = nullptr;
static int  g_locIdx = 0;
static bool g_autoLang = true;
static double g_dpiScale = 1.0;
static int  g_dpi = 96;

enum View {
    V_STD = 0, V_SCI, V_PROG, V_DATE,
    V_CURRENCY, V_VOLUME, V_LENGTH, V_WEIGHT, V_TEMP,
    V_ENERGY, V_AREA, V_SPEED, V_TIME, V_POWER, V_DATA, V_PRESSURE, V_ANGLE,
    V_COUNT
};
static int  g_view = V_STD;
static bool g_navOpen = false;
static int  g_navScroll = 0;
static bool g_keepOnTop = false;
static bool g_showHistory = false;

// 表达式计算器状态
static std::wstring g_expr, g_exprLine, g_final, g_errMsg;
static bool g_afterEq = false;
static double g_mem = 0.0;
static bool g_hasMem = false;
static std::vector<std::wstring> g_history;

// 程序员模式
static int  g_progBase = 10;   // 10/16/8/2
static bool g_progBitwise = false;

// 日期计算
static std::wstring g_dateA = L"2026-01-01", g_dateB = L"2026-12-19";
static int  g_dateFocus = 0;   // 0=dateA, 1=dateB

// 转换器
static std::wstring g_convInput = L"1";
static int  g_convUnitA = 0, g_convUnitB = 1;

// 实时汇率状态
enum FxStatus { FX_LOADING = 0, FX_LIVE, FX_CACHED, FX_OFFLINE };
static FxStatus g_fxStatus = FX_LOADING;
static std::wstring g_fxDate;                 // 汇率基准日期（来自 API）
static std::wstring g_fxProvider;             // 数据来源
static const UINT WM_FX_DONE = WM_APP + 1;
static const int   A_FX_REFRESH = 1409;

// 悬停/按下
static int  g_hover = -1, g_press = -1;
static HFONT g_fontUI = nullptr, g_fontSmall = nullptr, g_fontBig = nullptr,
             g_fontBtn = nullptr, g_fontMem = nullptr, g_fontSym = nullptr,
             g_fontNav = nullptr, g_fontNavHdr = nullptr;

struct RectI { int x, y, w, h; };
static inline int S(double v) { return (int)(v * g_dpiScale + 0.5); }
static inline const LocaleInfo& L() { return g_locales[g_locIdx]; }
static inline RECT ToRECT(const RectI& r) { RECT rc = { r.x, r.y, r.x + r.w, r.y + r.h }; return rc; }
static inline BOOL InRect(const RectI& r, POINT p) { RECT rc = ToRECT(r); return PtInRect(&rc, p); }

static const int BASE_W = 340, BASE_H = 560, HIST_W = 210, NAV_W = 268;
static int g_cw = BASE_W, g_ch = BASE_H;

// 菜单/控件矩形
static RectI g_hambRect, g_histBtnRect, g_histClearRect;
static RectI g_memRect[6], g_btnRect[36];
static int   g_btnCols = 4, g_btnRows = 6, g_btnCount = 24;
static RectI g_histItemRect[16], g_histDelRect[16];
static int   g_histCount = 0;
static RectI g_navRect, g_navItemRect[64];
static int   g_navCount = 0;
static RectI g_convBoxA, g_convBoxB, g_convUnitRectA, g_convUnitRectB, g_convSwap;
static RectI g_fxStatusRect, g_fxRefreshRect;
static RectI g_dateBoxA, g_dateBoxB, g_dateRes;
static RectI g_baseRect[4];
static HWND  g_cal = nullptr;   // 日期选择月历弹窗
static int   g_calTarget = 0;   // 0=dateA, 1=dateB
static bool  g_calReady = false;

// ============================ 按钮动作码 ============================
enum {
    A_NONE = 0,
    A_CLEAR = 1000, A_CE, A_BACK, A_NEG, A_EQ,
    A_SQRT, A_SQ, A_CUBE, A_INV, A_ABS, A_FACT,
    A_SIN, A_COS, A_TAN, A_LN, A_LOG, A_PI, A_EE,
    A_MEMC = 1100, A_MEMR, A_MEMPLUS, A_MEMMINUS, A_MEMS, A_MEMLIST,
    A_HAMB = 1200, A_HIST, A_HISTCLEAR,
    A_BASE_DEC = 1300, A_BASE_HEX, A_BASE_OCT, A_BASE_BIN,
    A_BIT_AND, A_BIT_OR, A_BIT_XOR, A_BIT_NOT, A_BIT_SHL, A_BIT_SHR,
    A_UNIT_A_PREV = 1400, A_UNIT_A_NEXT, A_UNIT_B_PREV, A_UNIT_B_NEXT, A_UNIT_SWAP,
    A_DATE_A = 1500, A_DATE_B,
    A_UNIT_BOX_A = 1550, A_UNIT_BOX_B, // 单位显示框点击（须避开数字键 10000+i 区段）
    A_HISTDEL = 1560,                   // 单条历史删除（须避开 10000+i 数字键区段）
    A_NAV = 2000, A_MENU_ITEM = 3000
};

struct BtnDef { const wchar_t* label; int action; int kind; }; // kind: 0=num,1=func,2=op,3=eq

// 标准模式 4×6
static const BtnDef BTN_STD[24] = {
    { L"%", L'%', 1 }, { L"\u221a", A_SQRT, 1 }, { L"x\u00b2", A_SQ, 1 }, { L"\u00b9/\u2091", A_INV, 1 },
    { L"CE", A_CE, 1 }, { L"C", A_CLEAR, 1 }, { L"\u232b", A_BACK, 1 }, { L"\u00f7", L'/', 2 },
    { L"7", L'7', 0 }, { L"8", L'8', 0 }, { L"9", L'9', 0 }, { L"\u00d7", L'*', 2 },
    { L"4", L'4', 0 }, { L"5", L'5', 0 }, { L"6", L'6', 0 }, { L"\u2212", L'-', 2 },
    { L"1", L'1', 0 }, { L"2", L'2', 0 }, { L"3", L'3', 0 }, { L"+", L'+', 2 },
    { L"\u00b1", A_NEG, 0 }, { L"0", L'0', 0 }, { nullptr, L'.', 0 }, { L"=", A_EQ, 3 }
};
// 科学模式 5×7
static const BtnDef BTN_SCI[35] = {
    { L"%", L'%', 1 }, { L"\u03c0", A_PI, 1 }, { L"e", A_EE, 1 }, { L"(", L'(', 1 }, { L")", L')', 1 },
    { L"sin", A_SIN, 1 }, { L"cos", A_COS, 1 }, { L"tan", A_TAN, 1 }, { L"x\u02b8", L'^', 2 }, { L"\u221a", A_SQRT, 1 },
    { L"x\u00b2", A_SQ, 1 }, { L"1/x", A_INV, 1 }, { L"ln", A_LN, 1 }, { L"log", A_LOG, 1 }, { L"n!", A_FACT, 1 },
    { L"7", L'7', 0 }, { L"8", L'8', 0 }, { L"9", L'9', 0 }, { L"\u00f7", L'/', 2 }, { L"CE", A_CE, 1 },
    { L"4", L'4', 0 }, { L"5", L'5', 0 }, { L"6", L'6', 0 }, { L"\u00d7", L'*', 2 }, { L"C", A_CLEAR, 1 },
    { L"1", L'1', 0 }, { L"2", L'2', 0 }, { L"3", L'3', 0 }, { L"\u2212", L'-', 2 }, { L"\u232b", A_BACK, 1 },
    { L"\u00b1", A_NEG, 0 }, { L"0", L'0', 0 }, { nullptr, L'.', 0 }, { L"+", L'+', 2 }, { L"=", A_EQ, 3 },
};
// 程序员模式 4×6（上下两屏共用底部键盘，顶部为进制/位运算）
static const BtnDef BTN_PROG[24] = {
    { L"AND", A_BIT_AND, 1 }, { L"OR", A_BIT_OR, 1 }, { L"XOR", A_BIT_XOR, 1 }, { L"NOT", A_BIT_NOT, 1 },
    { L"<<", A_BIT_SHL, 1 }, { L">>", A_BIT_SHR, 1 }, { L"CE", A_CE, 1 }, { L"\u232b", A_BACK, 1 },
    { L"7", L'7', 0 }, { L"8", L'8', 0 }, { L"9", L'9', 0 }, { L"\u00f7", L'/', 2 },
    { L"4", L'4', 0 }, { L"5", L'5', 0 }, { L"6", L'6', 0 }, { L"\u00d7", L'*', 2 },
    { L"1", L'1', 0 }, { L"2", L'2', 0 }, { L"3", L'3', 0 }, { L"\u2212", L'-', 2 },
    { L"C", A_CLEAR, 1 }, { L"0", L'0', 0 }, { L"+", L'+', 2 }, { L"=", A_EQ, 3 }
};
// 数字小键盘（转换器/日期计算共用）4×4
static const BtnDef BTN_PAD[16] = {
    { L"7", L'7', 0 }, { L"8", L'8', 0 }, { L"9", L'9', 0 }, { L"\u232b", A_BACK, 1 },
    { L"4", L'4', 0 }, { L"5", L'5', 0 }, { L"6", L'6', 0 }, { L"C", A_CLEAR, 1 },
    { L"1", L'1', 0 }, { L"2", L'2', 0 }, { L"3", L'3', 0 }, { L"\u00b1", A_NEG, 0 },
    { L"0", L'0', 0 }, { nullptr, L'.', 0 }, { L"\u21c4", A_UNIT_SWAP, 1 }, { L"=", A_EQ, 3 },
};

static const wchar_t* MEM_LABEL[6] = { L"MC", L"MR", L"M+", L"M-", L"MS", L"M\u207a" };

// ============================ 字体与基础绘制 ============================
static void ResizeToClient()
{
    RECT wr = { 0, 0, g_cw, g_ch };
    AdjustWindowRectEx(&wr, WIN_STYLE, FALSE, 0);
    SetWindowPos(g_hwnd, nullptr, 0, 0, wr.right - wr.left, wr.bottom - wr.top,
                 SWP_NOMOVE | SWP_NOZORDER);
}
static void MakeFonts()
{
    const wchar_t* face = L"Segoe UI";
    if (g_fontUI) { DeleteObject(g_fontUI); DeleteObject(g_fontSmall); DeleteObject(g_fontBig);
        DeleteObject(g_fontBtn); DeleteObject(g_fontMem); DeleteObject(g_fontSym);
        DeleteObject(g_fontNav); DeleteObject(g_fontNavHdr); }
    g_fontUI     = CreateFontW(-S(15), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
    g_fontSmall  = CreateFontW(-S(13), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
    g_fontBig    = CreateFontW(-S(42), 0, 0, 0, 300, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
    g_fontBtn    = CreateFontW(-S(21), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
    g_fontMem    = CreateFontW(-S(12), 0, 0, 0, 500, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
    g_fontSym    = CreateFontW(-S(17), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
    g_fontNav    = CreateFontW(-S(15), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
    g_fontNavHdr = CreateFontW(-S(13), 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, face);
}
static void Fill(HDC dc, const RectI& r, COLORREF col)
{
    RECT rc = ToRECT(r);
    HBRUSH b = CreateSolidBrush(col);
    FillRect(dc, &rc, b);
    DeleteObject(b);
}
static void TextIn(HDC dc, const RectI& r, LPCWSTR txt, HFONT font, COLORREF col,
                   UINT fmt = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS)
{
    if (!txt || !*txt) return;
    RECT rc = ToRECT(r);
    HFONT old = (HFONT)SelectObject(dc, font);
    SetTextColor(dc, col);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, txt, -1, &rc, fmt);
    SelectObject(dc, old);
}
static void Line(HDC dc, int x1, int y1, int x2, int y2, COLORREF col)
{
    HPEN p = CreatePen(PS_SOLID, 1, col);
    HPEN old = (HPEN)SelectObject(dc, p);
    MoveToEx(dc, x1, y1, nullptr);
    LineTo(dc, x2, y2);
    SelectObject(dc, old);
    DeleteObject(p);
}
static void DrawHamburger(HDC dc, const RectI& r, COLORREF col)
{
    int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    int w = S(16), gap = S(5), t = S(1);
    for (int i = -1; i <= 1; ++i) {
        int y = cy + i * gap;
        RECT rc = { cx - w / 2, y - t / 2, cx + w / 2, y + t / 2 + 1 };
        HBRUSH b = CreateSolidBrush(col); FillRect(dc, &rc, b); DeleteObject(b);
    }
}
static void DrawHistoryIcon(HDC dc, const RectI& r, COLORREF col)
{
    int cx = r.x + r.w / 2, cy = r.y + r.h / 2, rad = S(8);
    HPEN p = CreatePen(PS_SOLID, S(1), col), old = (HPEN)SelectObject(dc, p);
    HBRUSH nb = (HBRUSH)GetStockObject(NULL_BRUSH), ob = (HBRUSH)SelectObject(dc, nb);
    Ellipse(dc, cx - rad, cy - rad, cx + rad, cy + rad);
    MoveToEx(dc, cx, cy, nullptr); LineTo(dc, cx, cy - S(5));
    MoveToEx(dc, cx, cy, nullptr); LineTo(dc, cx + S(4), cy + S(2));
    MoveToEx(dc, cx - S(10), cy - rad - S(3), nullptr); LineTo(dc, cx - S(4), cy - rad - S(3));
    LineTo(dc, cx - S(7), cy - rad - S(6));
    SelectObject(dc, ob); SelectObject(dc, old); DeleteObject(p);
}

// ============================ 表达式求值（标准/科学） ============================
enum ErrKind { ERR_NONE, ERR_SYNTAX, ERR_PAREN, ERR_DIVZERO, ERR_OVERFLOW };
struct EvalResult { double val = 0; ErrKind err = ERR_NONE; size_t pos = 0; };

static std::wstring NormExpr(const std::wstring& in)
{
    std::wstring s;
    const LocaleInfo& loc = L();
    for (wchar_t c : in) {
        if (c == 0x066B || c == 0x066C || c == L',' || c == L'\u202f' || c == L'\u00a0') {
            if (c == loc.dec[0]) s += L'.';
        }
        else if (c == L'\u00d7') s += L'*';
        else if (c == L'\u00f7') s += L'/';
        else if (c == L'\u2212') s += L'-';
        else s += c;
    }
    return s;
}

static EvalResult ParseExpr(const std::wstring& s, size_t& p);
static double ToRad(double deg) { return deg * 3.14159265358979323846 / 180.0; }

static EvalResult ParseNumber(const std::wstring& s, size_t& p)
{
    EvalResult r;
    size_t start = p; bool hasDot = false;
    while (p < s.size()) {
        wchar_t c = s[p];
        if (c >= L'0' && c <= L'9') ++p;
        else if (c == L'.' && !hasDot) { hasDot = true; ++p; }
        else break;
    }
    if (p == start) { r.err = ERR_SYNTAX; r.pos = start; return r; }
    r.val = wcstod(s.substr(start, p - start).c_str(), nullptr);
    if (!std::isfinite(r.val)) r.err = ERR_OVERFLOW;
    return r;
}

static EvalResult ParseFactor(const std::wstring& s, size_t& p)
{
    EvalResult r;
    while (p < s.size() && s[p] == L' ') ++p;
    if (p >= s.size()) { r.err = ERR_SYNTAX; r.pos = p; return r; }
    wchar_t c = s[p];
    if (c == L'+' || c == L'-') {
        ++p; EvalResult a = ParseFactor(s, p);
        if (a.err != ERR_NONE) return a;
        r.val = (c == L'-') ? -a.val : a.val;
        return r;
    }
    if (c == L'(') {
        ++p; EvalResult a = ParseExpr(s, p);
        if (a.err != ERR_NONE) return a;
        while (p < s.size() && s[p] == L' ') ++p;
        if (p < s.size() && s[p] == L')') { ++p; return a; }
        r.err = ERR_PAREN; r.pos = p; return r;
    }
    if (c == L'\u03c0') { ++p; r.val = 3.14159265358979323846; return r; }
    // 函数名
    static const wchar_t* FNS[] = { L"sin", L"cos", L"tan", L"ln", L"log", L"sqrt", L"abs", L"exp" };
    for (int i = 0; i < 8; ++i) {
        size_t fl = wcslen(FNS[i]);
        if (p + fl <= s.size() && wcsncmp(s.c_str() + p, FNS[i], fl) == 0) {
            p += fl;
            while (p < s.size() && s[p] == L' ') ++p;
            if (p >= s.size() || s[p] != L'(') { r.err = ERR_SYNTAX; r.pos = p; return r; }
            ++p;
            EvalResult a = ParseExpr(s, p);
            if (a.err != ERR_NONE) return a;
            while (p < s.size() && s[p] == L' ') ++p;
            if (p >= s.size() || s[p] != L')') { r.err = ERR_PAREN; r.pos = p; return r; }
            ++p;
            switch (i) {
                case 0: r.val = std::sin(ToRad(a.val)); break;
                case 1: r.val = std::cos(ToRad(a.val)); break;
                case 2: r.val = std::tan(ToRad(a.val)); break;
                case 3: r.val = std::log(a.val); break;
                case 4: r.val = std::log10(a.val); break;
                case 5: r.val = std::sqrt(a.val); break;
                case 6: r.val = std::fabs(a.val); break;
                case 7: r.val = std::exp(a.val); break;
            }
            if (!std::isfinite(r.val)) r.err = ERR_OVERFLOW;
            return r;
        }
    }
    return ParseNumber(s, p);
}

static EvalResult ParsePower(const std::wstring& s, size_t& p)
{
    EvalResult a = ParseFactor(s, p);
    if (a.err != ERR_NONE) return a;
    while (p < s.size() && s[p] == L'^') {
        ++p;
        EvalResult b = ParseFactor(s, p);
        if (b.err != ERR_NONE) return b;
        a.val = std::pow(a.val, b.val);
        if (!std::isfinite(a.val)) { a.err = ERR_OVERFLOW; return a; }
    }
    return a;
}
static EvalResult ParseTerm(const std::wstring& s, size_t& p)
{
    EvalResult a = ParsePower(s, p);
    if (a.err != ERR_NONE) return a;
    while (true) {
        while (p < s.size() && s[p] == L' ') ++p;
        if (p >= s.size()) break;
        wchar_t op = s[p];
        if (op != L'*' && op != L'/') break;
        ++p;
        EvalResult b = ParsePower(s, p);
        if (b.err != ERR_NONE) return b;
        if (op == L'*') a.val *= b.val;
        else {
            if (std::fabs(b.val) < 1e-300) { a.err = ERR_DIVZERO; a.pos = p; return a; }
            a.val /= b.val;
        }
        if (!std::isfinite(a.val)) { a.err = ERR_OVERFLOW; return a; }
    }
    return a;
}
static EvalResult ParseExpr(const std::wstring& s, size_t& p)
{
    EvalResult a = ParseTerm(s, p);
    if (a.err != ERR_NONE) return a;
    while (true) {
        while (p < s.size() && s[p] == L' ') ++p;
        if (p >= s.size()) break;
        wchar_t op = s[p];
        if (op != L'+' && op != L'-') break;
        ++p;
        EvalResult b = ParseTerm(s, p);
        if (b.err != ERR_NONE) return b;
        if (op == L'+') a.val += b.val; else a.val -= b.val;
        if (!std::isfinite(a.val)) { a.err = ERR_OVERFLOW; return a; }
    }
    return a;
}
static EvalResult Evaluate(const std::wstring& raw)
{
    std::wstring s = NormExpr(raw);
    size_t p = 0;
    EvalResult r = ParseExpr(s, p);
    if (r.err != ERR_NONE) return r;
    while (p < s.size() && s[p] == L' ') ++p;
    if (p < s.size()) {
        int bal = 0;
        for (wchar_t c : s) { if (c == L'(') ++bal; else if (c == L')') --bal; }
        r.err = (bal > 0 || s[p] == L')') ? ERR_PAREN : ERR_SYNTAX;
        r.pos = p;
    }
    return r;
}
static LPCWSTR ErrText(ErrKind e)
{
    switch (e) {
        case ERR_PAREN: return L().e_paren;
        case ERR_DIVZERO: return L().e_divzero;
        case ERR_OVERFLOW: return L().e_overflow;
        default: return L().e_syntax;
    }
}

// ============================ 程序员模式整数求值 ============================
static bool ParseIntToken(const std::wstring& s, long long& out)
{
    // 支持 & | ^ ~ << >> + - * / ( ) 与十进制整数
    // 采用 shunting-yard 转后缀求值
    std::vector<long long> vals;
    std::vector<wchar_t> ops;
    auto apply = [&]() -> bool {
        if (ops.empty() || vals.size() < 2) return false;
        wchar_t op = ops.back(); ops.pop_back();
        long long b = vals.back(); vals.pop_back();
        long long a = vals.back(); vals.pop_back();
        long long v = 0;
        switch (op) {
            case L'+': v = a + b; break;
            case L'-': v = a - b; break;
            case L'*': v = a * b; break;
            case L'/': if (b == 0) return false; v = a / b; break;
            case L'&': v = a & b; break;
            case L'|': v = a | b; break;
            case L'^': v = a ^ b; break;
            case L'<': v = a << (b & 63); break;
            case L'>': v = a >> (b & 63); break;
            default: return false;
        }
        vals.push_back(v);
        return true;
    };
    auto prec = [](wchar_t c) -> int {
        if (c == L'+' || c == L'-' || c == L'|' || c == L'^') return 1;
        if (c == L'*' || c == L'/' || c == L'&') return 2;
        if (c == L'<' || c == L'>') return 3;
        return 0;
    };
    bool expectVal = true;
    size_t p = 0;
    while (p < s.size()) {
        wchar_t c = s[p];
        if (c == L' ') { ++p; continue; }
        if (c >= L'0' && c <= L'9' || c == L'A' || c == L'B' || c == L'C' || c == L'D' || c == L'E' || c == L'F'
            || c == L'a' || c == L'b' || c == L'c' || c == L'd' || c == L'e' || c == L'f') {
            if (!expectVal) return false;
            int base = (g_progBase == 16) ? 16 : 10;
            long long v = 0; bool ok = false;
                    while (p < s.size()) {
                wchar_t d = s[p];
                int dv = -1;
                if (d >= L'0' && d <= L'9') dv = d - L'0';
                else if (d >= L'a' && d <= L'f') dv = d - L'a' + 10;
                else if (d >= L'A' && d <= L'F') dv = d - L'A' + 10;
                if (dv < 0 || dv >= base) break;
                v = v * base + dv; ok = true; ++p;
            }
            if (!ok) return false;
            vals.push_back(v); expectVal = false;
        }
        else if (c == L'~') {
            if (!expectVal) return false;
            ++p; vals.push_back(~0LL); // 简化：取反 0
        }
        else if (c == L'(') { if (!expectVal) return false; ops.push_back(c); ++p; }
        else if (c == L')') {
            if (expectVal) return false;
            while (!ops.empty() && ops.back() != L'(') if (!apply()) return false;
            if (ops.empty()) return false;
            ops.pop_back(); ++p;
        }
        else if (prec(c) > 0) {
            if (expectVal) return false;
            if (c == L'<' || c == L'>') {
                if (p + 1 < s.size() && s[p + 1] == c) p += 2;
                else return false;
            } else ++p;
            while (!ops.empty() && ops.back() != L'(' && prec(ops.back()) >= prec(c))
                if (!apply()) return false;
            ops.push_back(c); expectVal = true;
        }
        else return false;
    }
    if (expectVal || vals.empty()) return false;
    while (!ops.empty()) if (!apply()) return false;
    if (vals.size() != 1) return false;
    out = vals[0];
    return true;
}

static std::wstring FormatIntBase(long long v, int base)
{
    bool neg = v < 0;
    unsigned long long uv = neg ? (unsigned long long)(-(v + 1)) + 1ULL : (unsigned long long)v;
    std::wstring digits;
    const wchar_t* table = L"0123456789ABCDEF";
    if (uv == 0) digits = L"0";
    while (uv > 0) { digits.insert(digits.begin(), table[uv % base]); uv /= base; }
    std::wstring prefix = (base == 16) ? L"0x" : (base == 8) ? L"0o" : (base == 2) ? L"0b" : L"";
    return (neg ? L"-" : L"") + prefix + digits;
}

// ============================ 数字格式化 ============================
static std::wstring FormatNumber(double v)
{
    if (!std::isfinite(v)) return L().e_overflow;
    if (std::fabs(v) < 1e-14) v = 0.0;
    wchar_t buf[128];
    swprintf(buf, 128, L"%.12g", v);
    std::wstring s = buf, neg;
    if (!s.empty() && s[0] == L'-') { neg = L"-"; s.erase(0, 1); }
    std::wstring mant = s, exp;
    size_t e = s.find_first_of(L"eE");
    if (e != std::wstring::npos) { mant = s.substr(0, e); exp = s.substr(e); }
    size_t dot = mant.find(L'.');
    std::wstring intp = (dot == std::wstring::npos) ? mant : mant.substr(0, dot);
    std::wstring frac = (dot == std::wstring::npos) ? L"" : mant.substr(dot + 1);
    std::wstring grouped;
    const std::wstring& grp = L().grp;
    for (size_t i = 0; i < intp.size(); ++i) {
        if (i > 0 && (intp.size() - i) % 3 == 0 && !grp.empty()) grouped += grp;
        grouped += intp[i];
    }
    std::wstring out = neg + grouped;
    if (!frac.empty()) { out += L().dec; out += frac; }
    return out + exp;
}
static std::wstring DisplayExpr()
{
    std::wstring s;
    for (wchar_t c : g_expr) {
        if (c == L'.') s += L().dec;
        else if (c == L'*') s += L" \u00d7 ";
        else if (c == L'/') s += L" \u00f7 ";
        else if (c == L'-') s += L" \u2212 ";
        else if (c == L'+') s += L" + ";
        else s += c;
    }
    return s;
}
static bool LastNumberRange(const std::wstring& s, size_t& b, size_t& e)
{
    e = s.size();
    while (e > 0 && !((s[e - 1] >= L'0' && s[e - 1] <= L'9') || s[e - 1] == L'.')) --e;
    if (e == 0) return false;
    b = e;
    while (b > 0 && ((s[b - 1] >= L'0' && s[b - 1] <= L'9') || s[b - 1] == L'.')) --b;
    return true;
}
static std::wstring CurrentDisplay()
{
    if (!g_errMsg.empty()) return g_errMsg;
    if (g_afterEq) return FormatNumber(wcstod(g_final.c_str(), nullptr));
    if (g_expr.empty()) return L"0";
    EvalResult r = Evaluate(g_expr);
    if (r.err == ERR_NONE) return FormatNumber(r.val);
    size_t last = g_expr.size(), st = last;
    while (st > 0 && ((g_expr[st - 1] >= L'0' && g_expr[st - 1] <= L'9') || g_expr[st - 1] == L'.')) --st;
    if (st < last) return FormatNumber(wcstod(g_expr.substr(st).c_str(), nullptr));
    return L"0";
}

// ============================ 转换器数据 ============================
struct Unit { const wchar_t* sym; double factor; int special; }; // special: 0=线性,1=温度
struct ConvSpec { int nameField; int count; Unit units[40]; };

// pos 对应 LocaleInfo 中的字段索引：conv_currency=31, conv_volume=32, conv_length=33,
// conv_weight=34, conv_temp=35, conv_energy=36, conv_area=37, conv_speed=38,
// conv_time=39, conv_power=40, conv_data=41, conv_pressure=42, conv_angle=43
// 货币表 units[i].factor = 每单位折合 USD（即 1 / rate）；启动时联网实时更新，离线兜底
static ConvSpec CONVS[13] = {
    { 31, 32, { // 货币（离线兜底基准，联网后由实时汇率覆盖）
        { L"USD", 1, 0 }, { L"CNY", 0.1490312966, 0 }, { L"EUR", 1.069518717, 0 }, { L"GBP", 1.277139208, 0 },
        { L"JPY", 0.006184291899, 0 }, { L"HKD", 0.1275510204, 0 }, { L"TWD", 0.03019323671, 0 }, { L"CAD", 0.6944444444, 0 },
        { L"AUD", 0.6451612903, 0 }, { L"KRW", 0.000744069764, 0 }, { L"SGD", 0.7692307692, 0 }, { L"CHF", 1.150747986, 0 },
        { L"RUB", 0.01200912694, 0 }, { L"INR", 0.01081431816, 0 }, { L"BRL", 0.176366843, 0 }, { L"THB", 0.0292226768, 0 },
        { L"VND", 3.842252482e-05, 0 }, { L"MYR", 0.2386634845, 0 }, { L"IDR", 5.424755655e-05, 0 }, { L"AED", 0.272479564, 0 },
        { L"SAR", 0.2666666667, 0 }, { L"NZD", 0.5347593583, 0 }, { L"SEK", 0.09487666034, 0 }, { L"NOK", 0.1001001001, 0 },
        { L"DKK", 0.1430615165, 0 }, { L"TRY", 0.01945525292, 0 }, { L"ZAR", 0.05633802817, 0 }, { L"MXN", 0.04985044865, 0 },
        { L"PLN", 0.2409638554, 0 }, { L"PHP", 0.01558603491, 0 }, { L"ILS", 0.3012048193, 0 }, { L"CZK", 0.04363001745, 0 } } },
    { 32, 10, { // 体积（基准：升）
        { L"L", 1.0, 0 }, { L"mL", 0.001, 0 }, { L"m\u00b3", 1000.0, 0 }, { L"gal(US)", 3.785411784, 0 },
        { L"qt(US)", 0.946352946, 0 }, { L"pt(US)", 0.473176473, 0 }, { L"cup", 0.2365882365, 0 },
        { L"fl oz", 0.02957352956, 0 }, { L"ft\u00b3", 28.316846592, 0 }, { L"in\u00b3", 0.016387064, 0 } } },
    { 33, 10, { // 长度（基准：米）
        { L"m", 1.0, 0 }, { L"km", 1000.0, 0 }, { L"cm", 0.01, 0 }, { L"mm", 0.001, 0 },
        { L"\u00b5m", 1e-6, 0 }, { L"mi", 1609.344, 0 }, { L"yd", 0.9144, 0 }, { L"ft", 0.3048, 0 },
        { L"in", 0.0254, 0 }, { L"nmi", 1852.0, 0 } } },
    { 34, 8, { // 重量（基准：千克）
        { L"kg", 1.0, 0 }, { L"g", 0.001, 0 }, { L"mg", 1e-6, 0 }, { L"t", 1000.0, 0 },
        { L"lb", 0.45359237, 0 }, { L"oz", 0.028349523125, 0 }, { L"st", 6.35029318, 0 },
        { L"ct", 0.0002, 0 } } },
    { 35, 3, { // 温度（特殊）
        { L"\u00b0C", 0, 1 }, { L"\u00b0F", 0, 1 }, { L"K", 0, 1 } } },
    { 36, 9, { // 能量（基准：焦耳）
        { L"J", 1.0, 0 }, { L"kJ", 1000.0, 0 }, { L"cal", 4.184, 0 }, { L"kcal", 4184.0, 0 },
        { L"Wh", 3600.0, 0 }, { L"kWh", 3.6e6, 0 }, { L"BTU", 1055.05585262, 0 },
        { L"eV", 1.602176634e-19, 0 }, { L"ft\u00b7lb", 1.3558179483, 0 } } },
    { 37, 9, { // 面积（基准：平方米）
        { L"m\u00b2", 1.0, 0 }, { L"km\u00b2", 1e6, 0 }, { L"cm\u00b2", 1e-4, 0 },
        { L"ha", 10000.0, 0 }, { L"acre", 4046.8564224, 0 }, { L"mi\u00b2", 2589988.110336, 0 },
        { L"ft\u00b2", 0.09290304, 0 }, { L"in\u00b2", 0.00064516, 0 }, { L"yd\u00b2", 0.83612736, 0 } } },
    { 38, 6, { // 速度（基准：米/秒）
        { L"m/s", 1.0, 0 }, { L"km/h", 1.0 / 3.6, 0 }, { L"mph", 0.44704, 0 },
        { L"ft/s", 0.3048, 0 }, { L"kn", 0.5144444444, 0 }, { L"Ma", 340.29, 0 } } },
    { 39, 9, { // 时间（基准：秒）
        { L"s", 1.0, 0 }, { L"ms", 0.001, 0 }, { L"\u00b5s", 1e-6, 0 }, { L"min", 60.0, 0 },
        { L"h", 3600.0, 0 }, { L"d", 86400.0, 0 }, { L"wk", 604800.0, 0 },
        { L"mo", 2592000.0, 0 }, { L"y", 31536000.0, 0 } } },
    { 40, 7, { // 功率（基准：瓦）
        { L"W", 1.0, 0 }, { L"kW", 1000.0, 0 }, { L"MW", 1e6, 0 }, { L"hp", 745.699871582, 0 },
        { L"PS", 735.49875, 0 }, { L"BTU/h", 0.29307107017, 0 }, { L"ft\u00b7lb/s", 1.3558179483, 0 } } },
    { 41, 10, { // 数据（基准：字节）
        { L"B", 1.0, 0 }, { L"KB", 1000.0, 0 }, { L"MB", 1e6, 0 }, { L"GB", 1e9, 0 },
        { L"TB", 1e12, 0 }, { L"KiB", 1024.0, 0 }, { L"MiB", 1048576.0, 0 },
        { L"GiB", 1073741824.0, 0 }, { L"TiB", 1099511627776.0, 0 }, { L"bit", 0.125, 0 } } },
    { 42, 8, { // 压力（基准：帕）
        { L"Pa", 1.0, 0 }, { L"kPa", 1000.0, 0 }, { L"MPa", 1e6, 0 }, { L"bar", 100000.0, 0 },
        { L"atm", 101325.0, 0 }, { L"psi", 6894.757293168, 0 },
        { L"mmHg", 133.322387415, 0 }, { L"Torr", 133.322368421, 0 } } },
    { 43, 5, { // 角度（基准：度）
        { L"\u00b0", 1.0, 0 }, { L"rad", 180.0 / 3.14159265358979323846, 0 },
        { L"grad", 0.9, 0 }, { L"turn", 360.0, 0 }, { L"arcmin", 1.0 / 60.0, 0 } } },
};
static inline const ConvSpec& CurConv() { return CONVS[g_view - V_CURRENCY]; }

// ============================ 实时汇率（WinHTTP，系统自带，零外部依赖） ============================
struct FxResult {
    bool ok = false;
    std::map<std::string, double> rates;   // 每 1 USD 折合的目标货币数
    std::wstring date;
    std::wstring provider;
};
static volatile LONG g_fxBusy = 0;

static bool HttpGetText(const wchar_t* host, const wchar_t* path, std::string& out)
{
    DWORD timeout = 6000;
    HINTERNET sess = WinHttpOpen(L"XuanhhxCalculator/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                 WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!sess) return false;
    WinHttpSetOption(sess, WINHTTP_OPTION_CONNECT_TIMEOUT, &timeout, sizeof(timeout));
    WinHttpSetOption(sess, WINHTTP_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof(timeout));
    WinHttpSetOption(sess, WINHTTP_OPTION_SEND_TIMEOUT, &timeout, sizeof(timeout));
    HINTERNET conn = WinHttpConnect(sess, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET req = conn ? WinHttpOpenRequest(conn, L"GET", path, nullptr,
                                              WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                              WINHTTP_FLAG_SECURE) : nullptr;
    bool ok = false;
    if (req && WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                  WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
           && WinHttpReceiveResponse(req, nullptr)) {
        DWORD status = 0, sz = sizeof(status);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
        if (status == 200) {
            out.clear();
            for (;;) {
                DWORD avail = 0;
                if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0) break;
                std::string chunk(avail, '\0');
                DWORD got = 0;
                if (!WinHttpReadData(req, &chunk[0], avail, &got) || got == 0) break;
                out.append(chunk.data(), got);
                if (out.size() > 2 * 1024 * 1024) break;
            }
            ok = !out.empty();
        }
    }
    if (req) WinHttpCloseHandle(req);
    if (conn) WinHttpCloseHandle(conn);
    WinHttpCloseHandle(sess);
    return ok;
}

static std::wstring LocalDateString()
{
    time_t t = time(nullptr);
    struct tm tmv; localtime_s(&tmv, &t);
    wchar_t buf[32];
    swprintf(buf, 32, L"%04d-%02d-%02d", tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday);
    return buf;
}

static bool ParseRatesJson(const std::string& body, std::map<std::string, double>& rates, std::wstring& date)
{
    size_t rp = body.find("\"rates\"");
    if (rp == std::string::npos) return false;
    size_t ob = body.find('{', rp);
    if (ob == std::string::npos) return false;
    size_t cb = body.find('}', ob);
    if (cb == std::string::npos) cb = body.size();
    size_t p = ob + 1;
    while (p < cb) {
        size_t q1 = body.find('"', p);
        if (q1 == std::string::npos || q1 >= cb) break;
        size_t q2 = body.find('"', q1 + 1);
        if (q2 == std::string::npos || q2 >= cb) break;
        std::string code = body.substr(q1 + 1, q2 - q1 - 1);
        size_t colon = body.find(':', q2 + 1);
        if (colon == std::string::npos || colon >= cb) break;
        size_t ns = colon + 1;
        while (ns < cb && (body[ns] == ' ' || body[ns] == '\t')) ++ns;
        double val = strtod(body.c_str() + ns, nullptr);
        if (code.size() == 3 && val > 0 && val < 1e12) rates[code] = val;
        p = q2 + 1;
    }
    if (rates.size() < 5) return false;
    size_t dp = body.find("\"date\"");
    date.clear();
    if (dp != std::string::npos) {
        size_t q1 = body.find('"', dp + 7);
        size_t q2 = (q1 == std::string::npos) ? std::string::npos : body.find('"', q1 + 1);
        if (q1 != std::string::npos && q2 != std::string::npos && q2 - q1 - 1 == 10)
            for (size_t i = q1 + 1; i < q2; ++i) date += (wchar_t)(unsigned char)body[i];
    }
    if (date.empty()) date = LocalDateString();
    return true;
}

static std::wstring FxCachePath()
{
    wchar_t base[MAX_PATH] = { 0 };
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L"";
    std::wstring root = std::wstring(base) + L"\\Xuanhhx";
    std::wstring dir = root + L"\\Calculator";
    CreateDirectoryW(root.c_str(), nullptr);
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\rates.txt";
}

static void LoadFxCache()
{
    std::wstring path = FxCachePath();
    if (path.empty()) return;
    FILE* f = _wfopen(path.c_str(), L"r");
    if (!f) return;
    wchar_t line[256];
    if (!fgetws(line, 256, f)) { fclose(f); return; }
    std::wstring d = line;
    while (!d.empty() && (d.back() == L'\n' || d.back() == L'\r')) d.pop_back();
    ConvSpec& cs = CONVS[0];
    int hit = 0;
    while (fgetws(line, 256, f)) {
        wchar_t code[16]; double rate = 0;
        if (swscanf(line, L"%15[^=]=%lf", code, &rate) == 2 && rate > 0) {
            for (int i = 0; i < cs.count; ++i)
                if (_wcsicmp(cs.units[i].sym, code) == 0) { cs.units[i].factor = 1.0 / rate; ++hit; }
        }
    }
    fclose(f);
    if (hit >= 5) { g_fxDate = d; g_fxStatus = FX_CACHED; }
}

static void SaveFxCache(const FxResult& r)
{
    std::wstring path = FxCachePath();
    if (path.empty()) return;
    FILE* f = _wfopen(path.c_str(), L"w");
    if (!f) return;
    fwprintf(f, L"%ls\n", r.date.c_str());
    for (const auto& kv : r.rates)
        fwprintf(f, L"%hs=%.10g\n", kv.first.c_str(), kv.second);
    fclose(f);
}

static DWORD WINAPI FxFetchThread(LPVOID)
{
    FxResult* res = new FxResult();
    struct FxSource { const wchar_t* host; const wchar_t* path; const wchar_t* name; };
    static const FxSource SOURCES[] = {
        { L"api.exchangerate-api.com", L"/v4/latest/USD", L"exchangerate-api.com" },
        { L"open.er-api.com", L"/v6/latest/USD", L"open.er-api.com" },
        { L"api.frankfurter.app", L"/latest?from=USD", L"frankfurter.app (ECB)" },
    };
    std::string body;
    for (const auto& src : SOURCES) {
        body.clear();
        if (HttpGetText(src.host, src.path, body) && ParseRatesJson(body, res->rates, res->date)) {
            res->ok = true;
            res->provider = src.name;
            break;
        }
    }
    InterlockedExchange(&g_fxBusy, 0);
    if (g_hwnd && IsWindow(g_hwnd)) {
        if (!PostMessageW(g_hwnd, WM_FX_DONE, 0, (LPARAM)res)) delete res;
    } else delete res;
    return 0;
}

static void StartFxFetch()
{
    if (InterlockedCompareExchange(&g_fxBusy, 1, 0) != 0) return;
    g_fxStatus = FX_LOADING;
    HANDLE th = CreateThread(nullptr, 0, FxFetchThread, nullptr, 0, nullptr);
    if (th) CloseHandle(th);
    else InterlockedExchange(&g_fxBusy, 0);
}

static void ApplyFxResult(const FxResult& r)
{
    ConvSpec& cs = CONVS[0];
    int updated = 0;
    for (int i = 0; i < cs.count; ++i) {
        std::string code;
        for (const wchar_t* p = cs.units[i].sym; *p; ++p) code += (char)*p;
        auto it = r.rates.find(code);
        if (it != r.rates.end() && it->second > 0) { cs.units[i].factor = 1.0 / it->second; ++updated; }
    }
    if (updated < 5) return;
    g_fxDate = r.date;
    g_fxProvider = r.provider;
    g_fxStatus = FX_LIVE;
    SaveFxCache(r);
}

static double ConvertValue(double v, int from, int to)
{
    const ConvSpec& cs = CurConv();
    if (cs.units[from].special == 1) {
        // 温度：转摄氏度
        double c = (from == 0) ? v : (from == 1) ? (v - 32.0) * 5.0 / 9.0 : v - 273.15;
        if (to == 0) return c;
        if (to == 1) return c * 9.0 / 5.0 + 32.0;
        return c + 273.15;
    }
    double r = v * cs.units[from].factor / cs.units[to].factor;
    if (g_view == V_CURRENCY && std::isfinite(r) && r != 0.0) {
        // 消除 1/rate 反算带来的浮点尾差（如 6.70999999875 -> 6.71）
        double p = std::pow(10.0, 9.0 - std::floor(std::log10(std::fabs(r))));
        r = std::round(r * p) / p;
    }
    return r;
}
static std::wstring ConvResult()
{
    std::wstring s = NormExpr(g_convInput);
    EvalResult r = Evaluate(s);
    if (r.err != ERR_NONE) return ErrText(r.err);
    const ConvSpec& cs = CurConv();
    if (g_convUnitA >= cs.count) g_convUnitA = 0;
    if (g_convUnitB >= cs.count) g_convUnitB = 1 % cs.count;
    return FormatNumber(ConvertValue(r.val, g_convUnitA, g_convUnitB));
}

// ============================ 日期计算 ============================
static bool ParseDate(const std::wstring& s, int& y, int& m, int& d)
{
    if (s.size() < 10) return false;
    y = _wtoi(s.substr(0, 4).c_str());
    m = _wtoi(s.substr(5, 2).c_str());
    d = _wtoi(s.substr(8, 2).c_str());
    return y >= 1 && y <= 9999 && m >= 1 && m <= 12 && d >= 1 && d <= 31;
}
static long long DaysFromCivil(int y, int m, int d)
{
    // Howard Hinnant 算法
    y -= m <= 2;
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long long)doe - 719468;
}
static std::wstring DateDiffText()
{
    int y1, m1, d1, y2, m2, d2;
    if (!ParseDate(g_dateA, y1, m1, d1) || !ParseDate(g_dateB, y2, m2, d2))
        return L().e_syntax;
    long long diff = DaysFromCivil(y2, m2, d2) - DaysFromCivil(y1, m1, d1);
    return FormatNumber((double)diff) + L" " + L().lbl_days;
}
static void FormatDateStr(int y, int m, int d, std::wstring& out)
{
    wchar_t b[32];
    swprintf(b, 32, L"%04d-%02d-%02d", y, m, d);
    out = b;
}

// ============================ 月历日期选择器 ============================
#define ID_MC 4701
static LRESULT CALLBACK CalProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
        case WM_CREATE: {
            RECT cr; GetClientRect(h, &cr);
            CreateWindowExW(0, MONTHCAL_CLASS, L"", WS_CHILD | WS_VISIBLE | MCS_DAYSTATE,
                            0, 0, cr.right, cr.bottom, h, (HMENU)ID_MC, g_hInst, nullptr);
            return 0;
        }
        case WM_NOTIFY: {
            NMHDR* nh = (NMHDR*)lp;
            if (nh && nh->code == MCN_SELECT && g_calReady) {
                SYSTEMTIME st = {};
                if (SendMessageW(nh->hwndFrom, MCM_GETCURSEL, 0, (LPARAM)&st)) {
                    std::wstring& target = (g_calTarget == 0) ? g_dateA : g_dateB;
                    FormatDateStr(st.wYear, st.wMonth, st.wDay, target);
                    InvalidateRect(g_hwnd, nullptr, FALSE);
                }
                DestroyWindow(h);
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE || wp == VK_RETURN) { DestroyWindow(h); return 0; }
            break;
        case WM_KILLFOCUS:
            DestroyWindow(h);
            return 0;
        case WM_DESTROY:
            g_cal = nullptr; g_calReady = false;
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void CloseDatePicker()
{
    if (g_cal) DestroyWindow(g_cal);
    g_cal = nullptr; g_calReady = false;
}
static void OpenDatePicker(int target, const RectI& anchor)
{
    g_dateFocus = target;
    if (g_cal) { DestroyWindow(g_cal); g_cal = nullptr; g_calReady = false; }
    g_calTarget = target;
    // 解析当前日期作为月历初始选中
    int y, m, d;
    SYSTEMTIME st = {};
    GetLocalTime(&st);
    if (!ParseDate(target == 0 ? g_dateA : g_dateB, y, m, d)) {
        y = st.wYear; m = st.wMonth; d = st.wDay;
    }
    RECT ar = ToRECT(anchor);
    POINT p = { ar.left, ar.bottom };
    ClientToScreen(g_hwnd, &p);
    int cw = S(250), ch = S(232);
    g_cal = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, CLASS_CAL, L"",
                            WS_POPUP | WS_BORDER | WS_VISIBLE,
                            p.x, p.y, cw, ch, g_hwnd, nullptr, g_hInst, nullptr);
    if (!g_cal) return;
    HWND mc = GetDlgItem(g_cal, ID_MC);
    SYSTEMTIME sel = {}; sel.wYear = y; sel.wMonth = m; sel.wDay = d;
    SendMessageW(mc, MCM_SETCURSEL, 0, (LPARAM)&sel);
    RECT cr; GetWindowRect(g_cal, &cr);
    int scrW = GetSystemMetrics(SM_CXSCREEN), scrH = GetSystemMetrics(SM_CYSCREEN);
    int x = p.x, yy = p.y;
    if (x + (cr.right - cr.left) > scrW) x = scrW - (cr.right - cr.left) - S(8);
    if (yy + (cr.bottom - cr.top) > scrH) yy = p.y - ar.bottom + ar.top - (cr.bottom - cr.top);
    SetWindowPos(g_cal, HWND_TOPMOST, x, yy, 0, 0, SWP_NOSIZE | SWP_SHOWWINDOW);
    g_calReady = true;
    SetForegroundWindow(g_cal);
}

// ============================ 导航菜单项 ============================
static const wchar_t* ViewLabel(int v)
{
    const LocaleInfo& loc = L();
    switch (v) {
        case V_STD: return loc.mode_std;
        case V_SCI: return loc.mode_sci;
        case V_PROG: return loc.mode_prog;
        case V_DATE: return loc.mode_date;
        case V_CURRENCY: return loc.conv_currency;
        case V_VOLUME: return loc.conv_volume;
        case V_LENGTH: return loc.conv_length;
        case V_WEIGHT: return loc.conv_weight;
        case V_TEMP: return loc.conv_temp;
        case V_ENERGY: return loc.conv_energy;
        case V_AREA: return loc.conv_area;
        case V_SPEED: return loc.conv_speed;
        case V_TIME: return loc.conv_time;
        case V_POWER: return loc.conv_power;
        case V_DATA: return loc.conv_data;
        case V_PRESSURE: return loc.conv_pressure;
        case V_ANGLE: return loc.conv_angle;
    }
    return L"";
}
struct NavItem { int type; int value; LPCWSTR label; }; // type: 0=header,1=view,2=action
static std::vector<NavItem> BuildNav()
{
    const LocaleInfo& loc = L();
    std::vector<NavItem> v;
    v.push_back({ 0, 0, loc.calc_group });
    for (int i = V_STD; i <= V_DATE; ++i) v.push_back({ 1, i, ViewLabel(i) });
    v.push_back({ 0, 0, loc.conv_group });
    for (int i = V_CURRENCY; i < V_COUNT; ++i) v.push_back({ 1, i, ViewLabel(i) });
    v.push_back({ 0, 0, L"" });
    v.push_back({ 2, 9005, loc.m_about });
    v.push_back({ 2, 9007, loc.m_lang });
    v.push_back({ 2, 9001, loc.m_ontop });
    v.push_back({ 2, 9002, loc.hist_title });
    v.push_back({ 2, 9004, loc.m_github });
    v.push_back({ 2, 9006, loc.m_exit });
    return v;
}

// ============================ 布局 ============================
static void ComputeLayout()
{
    int panel = g_showHistory ? S(HIST_W) : 0;
    int baseW = S(BASE_W);
    g_cw = baseW + panel;
    g_ch = S(BASE_H);
    int workW = baseW;
    int sideX = L().rtl ? 0 : baseW;
    int bodyX = L().rtl ? panel : 0;
    int topH = S(48);

    int hb = S(48);
    if (L().rtl) {
        g_hambRect = { bodyX + workW - hb, 0, hb, topH };
        g_histBtnRect = { bodyX, 0, hb, topH };
    } else {
        g_hambRect = { bodyX, 0, hb, topH };
        g_histBtnRect = { bodyX + workW - hb, 0, hb, topH };
    }
    if (L().rtl) g_histClearRect = { 0, 0, hb, S(40) };
    else         g_histClearRect = { g_cw - hb, 0, hb, S(40) };

    // 历史项（右侧/RTL 左侧留删除按钮）
    g_histCount = 0;
    int iy = S(52);
    for (size_t i = 0; i < g_history.size() && g_histCount < 16; ++i) {
        int idx = g_histCount++;
        RectI row = { sideX + S(6), iy, panel - S(12), S(48) };
        g_histItemRect[idx] = row;
        int dw = S(30);
        g_histDelRect[idx] = L().rtl ? RectI{ row.x + S(2), iy + S(9), dw, S(30) }
                                     : RectI{ row.x + row.w - dw - S(2), iy + S(9), dw, S(30) };
        iy += S(48);
    }

    // 当前视图按钮
    const BtnDef* defs = nullptr;
    if (g_view == V_STD) { defs = BTN_STD; g_btnCols = 4; g_btnRows = 6; g_btnCount = 24; }
    else if (g_view == V_SCI) { defs = BTN_SCI; g_btnCols = 5; g_btnRows = 7; g_btnCount = 35; }
    else if (g_view == V_PROG) { defs = BTN_PROG; g_btnCols = 4; g_btnRows = 6; g_btnCount = 24; }
    else { defs = BTN_PAD; g_btnCols = 4; g_btnRows = 4; g_btnCount = 16; }
    (void)defs;

    if (g_view == V_STD || g_view == V_SCI || g_view == V_PROG) {
        int topArea = S(48 + 128 + 36);
        if (g_view == V_PROG) topArea = S(48 + 104 + 30 + 28);
        int gridY = topArea;
        int gridH = g_ch - gridY;
        int bw = workW / g_btnCols, bh = gridH / g_btnRows;
        for (int r = 0; r < g_btnRows; ++r)
            for (int c = 0; c < g_btnCols; ++c) {
                int bx = bodyX + c * bw, by = gridY + r * bh;
                int w = (c == g_btnCols - 1) ? (bodyX + workW - bx) : bw;
                int h = (r == g_btnRows - 1) ? (g_ch - by) : bh;
                int rc = L().rtl ? (g_btnCols - 1 - c) : c;
                g_btnRect[r * g_btnCols + rc] = { bx, by, w, h };
            }
        // 标准模式内存行
        if (g_view == V_STD) {
            int memY = S(48 + 128), memH = S(36);
            for (int i = 0; i < 6; ++i) {
                int li = L().rtl ? (5 - i) : i;
                int mw = workW / 6, mx = bodyX + li * mw;
                if (li == 5) mw = bodyX + workW - mx;
                g_memRect[i] = { mx, memY, mw, memH };
            }
        }
        // 程序员模式进制按钮
        if (g_view == V_PROG) {
            int by = S(48 + 104), bh2 = S(30);
            for (int i = 0; i < 4; ++i) {
                int li = L().rtl ? (3 - i) : i;
                int w = workW / 4, x = bodyX + li * w;
                g_baseRect[i] = { x, by, w, bh2 };
            }
        }
    } else {
        // 转换器 / 日期计算：顶部两个显示框 + 底部数字键盘
        int padY = S(48 + 210);
        int padH = g_ch - padY;
        int bw = workW / 4, bh = padH / 4;
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c) {
                int bx = bodyX + c * bw, by = padY + r * bh;
                int w = (c == 3) ? (bodyX + workW - bx) : bw;
                int h = (r == 3) ? (g_ch - by) : bh;
                int rc = L().rtl ? (3 - c) : c;
                g_btnRect[r * 4 + rc] = { bx, by, w, h };
            }
        if (g_view >= V_CURRENCY) {
            int uy1 = S(48 + 18), uy2 = S(48 + 126), uh = S(56), uw = S(96);
            g_convBoxA = { bodyX + S(12), uy1, workW - S(24), uh };
            g_convBoxB = { bodyX + S(12), uy2, workW - S(24), uh };
            g_convUnitRectA = L().rtl ? RectI{ bodyX + S(12), uy1, uw, uh } : RectI{ bodyX + workW - S(12) - uw, uy1, uw, uh };
            g_convUnitRectB = L().rtl ? RectI{ bodyX + S(12), uy2, uw, uh } : RectI{ bodyX + workW - S(12) - uw, uy2, uw, uh };
            g_convSwap  = { bodyX + workW / 2 - S(20), S(48 + 90), S(40), S(28) };
            int sy = S(48 + 182), sh = S(26), sw = S(30);
            g_fxStatusRect  = L().rtl
                ? RectI{ bodyX + S(12) + sw + S(4), sy, workW - S(24) - sw - S(4), sh }
                : RectI{ bodyX + S(12), sy, workW - S(24) - sw - S(4), sh };
            g_fxRefreshRect = L().rtl
                ? RectI{ bodyX + S(12), sy, sw, sh }
                : RectI{ bodyX + workW - S(12) - sw, sy, sw, sh };
        } else {
            g_dateBoxA = { bodyX + S(12), S(48 + 20), workW - S(24), S(58) };
            g_dateBoxB = { bodyX + S(12), S(48 + 92), workW - S(24), S(58) };
            g_dateRes  = { bodyX + S(12), S(48 + 164), workW - S(24), S(46) };
        }
    }
    // 导航面板
    g_navRect = L().rtl ? RectI{ g_cw - S(NAV_W), 0, S(NAV_W), g_ch } : RectI{ 0, 0, S(NAV_W), g_ch };
    auto items = BuildNav();
    g_navCount = 0;
    int ny = S(52) - g_navScroll;
    for (size_t i = 0; i < items.size() && g_navCount < 64; ++i) {
        int ih = (items[i].type == 0) ? S(40) : S(44);
        if (ny + ih > 0 && ny < g_ch)
            g_navItemRect[g_navCount++] = { g_navRect.x, ny, S(NAV_W), ih };
        ny += ih;
    }
}

// ============================ 按钮动作处理 ============================
static void AddHistory(const std::wstring& expr, const std::wstring& res)
{
    g_history.push_back(expr + L" = " + res);
    if (g_history.size() > 40) g_history.erase(g_history.begin());
    ComputeLayout();
}
static void InputDigit(wchar_t ch)
{
    if (g_view >= V_CURRENCY) {
        if (g_convInput == L"0" || g_convInput == ErrText(ERR_SYNTAX)) g_convInput = ch;
        else g_convInput += ch;
    } else if (g_view == V_DATE) {
        std::wstring& ds = (g_dateFocus == 0) ? g_dateA : g_dateB;
        if (ds.size() >= 10) return;
        // 自动补分隔符
        if (ds.size() == 4 || ds.size() == 7) ds += L'-';
        ds += ch;
    }
}

static void CalcAction(int action, wchar_t ch)
{
    g_errMsg.clear();
    if (action >= L'0' && action <= L'9') {
        wchar_t s[2] = { (wchar_t)action, 0 };
        if (g_afterEq) { g_expr = s; g_afterEq = false; }
        else g_expr += s;
    }
    else if (action == L'.') {
        size_t b, e;
        if (LastNumberRange(g_expr, b, e) && g_expr.find(L'.', b) == std::wstring::npos) g_expr.insert(e, L".");
        else if (!LastNumberRange(g_expr, b, e)) {
            if (g_afterEq) { g_expr = L"0."; g_afterEq = false; }
            else g_expr += L"0.";
        }
    }
    else if (action == L'+' || action == L'-' || action == L'*' || action == L'/' || action == L'^') {
        wchar_t op = (wchar_t)action;
        if (g_afterEq) { g_expr = g_final + op; g_afterEq = false; }
        else {
            while (!g_expr.empty() && (g_expr.back() == L'+' || g_expr.back() == L'-' ||
                   g_expr.back() == L'*' || g_expr.back() == L'/' || g_expr.back() == L'^'))
                g_expr.pop_back();
            g_expr += op;
        }
    }
    else if (action == L'(' || action == L')' || action == L'%') {
        if (g_afterEq && action == L'(') { g_expr.clear(); g_afterEq = false; }
        g_expr += (wchar_t)action;
    }
    else if (action == A_SIN || action == A_COS || action == A_TAN || action == A_LN ||
             action == A_LOG || action == A_SQRT || action == A_ABS) {
        const wchar_t* fn = (action == A_SIN) ? L"sin(" : (action == A_COS) ? L"cos(" :
            (action == A_TAN) ? L"tan(" : (action == A_LN) ? L"ln(" :
            (action == A_LOG) ? L"log(" : (action == A_SQRT) ? L"sqrt(" : L"abs(";
        if (g_afterEq) { g_expr.clear(); g_afterEq = false; }
        g_expr += fn;
    }
    else if (action == A_PI || action == A_EE) {
        if (g_afterEq) { g_expr.clear(); g_afterEq = false; }
        g_expr += (action == A_PI) ? L"\u03c0" : L"2.718281828459045";
    }
    else if (action == A_SQ || action == A_CUBE || action == A_INV || action == A_NEG || action == A_FACT) {
        double cur = wcstod(CurrentDisplay().c_str(), nullptr);
        if (!g_errMsg.empty()) return;
        if (action == A_SQ) cur *= cur;
        else if (action == A_CUBE) cur *= cur * cur;
        else if (action == A_INV) {
            if (std::fabs(cur) < 1e-300) { g_errMsg = L().e_divzero; return; }
            cur = 1.0 / cur;
        } else if (action == A_NEG) cur = -cur;
        else if (action == A_FACT) {
            if (cur < 0 || cur > 170 || cur != std::floor(cur)) { g_errMsg = L().e_syntax; return; }
            double f = 1; for (int i = 2; i <= (int)cur; ++i) f *= i; cur = f;
        }
        wchar_t buf[64]; swprintf(buf, 64, L"%.12g", cur);
        size_t b, e;
        if (LastNumberRange(g_expr, b, e)) g_expr.replace(b, e - b, buf);
        else g_expr += buf;
        g_afterEq = false;
    }
    else if (action == A_CE) {
        size_t b, e;
        if (LastNumberRange(g_expr, b, e)) g_expr.erase(b);
        if (g_expr.empty() || g_expr.back() == L'(') g_expr += L'0';
    }
    else if (action == A_CLEAR) { g_expr.clear(); g_final = L"0"; g_afterEq = false; }
    else if (action == A_BACK) {
        if (!g_expr.empty()) g_expr.pop_back();
        if (g_expr.empty()) g_expr = L"0";
        g_afterEq = false;
    }
    else if (action == A_BIT_AND || action == A_BIT_OR || action == A_BIT_XOR || action == A_BIT_SHL || action == A_BIT_SHR) {
        wchar_t op = (action == A_BIT_AND) ? L'&' : (action == A_BIT_OR) ? L'|' :
                     (action == A_BIT_XOR) ? L'^' : (action == A_BIT_SHL) ? L'<' : L'>';
        g_expr += op; if (op == L'<' || op == L'>') g_expr += op;
    }
    else if (action == A_BIT_NOT) { g_expr += L'~'; }
    else if (action == A_EQ) {
        if (g_expr.empty()) return;
        if (g_view == V_PROG) {
            long long iv = 0;
            if (!ParseIntToken(g_expr, iv)) { g_errMsg = L().e_syntax; return; }
            wchar_t buf[64]; swprintf(buf, 64, L"%lld", iv);
            g_exprLine = g_expr;
            g_final = buf; g_expr = buf; g_afterEq = true;
            AddHistory(g_exprLine, FormatIntBase(iv, g_progBase));
            return;
        }
        EvalResult r = Evaluate(g_expr);
        if (r.err != ERR_NONE) {
            g_errMsg = (r.err == ERR_SYNTAX && !g_expr.empty() && g_expr.back() == L'(') ? L().e_paren : ErrText(r.err);
            return;
        }
        wchar_t buf[64]; swprintf(buf, 64, L"%.12g", r.val);
        g_exprLine = DisplayExpr();
        g_final = buf; g_expr = buf; g_afterEq = true;
        AddHistory(g_exprLine, FormatNumber(r.val));
    }
}

static void PressAction(int action, wchar_t ch)
{
    if (action >= 100 && action < 106) { // 内存
        if (g_view != V_STD && g_view != V_SCI && g_view != V_PROG) return;
        double cur = wcstod(CurrentDisplay().c_str(), nullptr);
        switch (action - 100) {
            case 0: g_mem = 0; g_hasMem = false; break;
            case 1: if (g_hasMem) { wchar_t b[64]; swprintf(b, 64, L"%.12g", g_mem);
                        g_expr = b; g_errMsg.clear(); g_afterEq = true; } break;
            case 2: if (g_errMsg.empty()) { g_mem += cur; g_hasMem = true; } break;
            case 3: if (g_errMsg.empty()) { g_mem -= cur; g_hasMem = true; } break;
            case 4: if (g_errMsg.empty()) { g_mem = cur; g_hasMem = true; } break;
            case 5: if (g_hasMem) { wchar_t b[64]; swprintf(b, 64, L"%.12g", g_mem);
                        g_expr += b; g_errMsg.clear(); g_afterEq = false; } break;
        }
    }
    else if (action == A_HAMB) { g_navOpen = !g_navOpen; g_navScroll = 0; ComputeLayout(); return; }
    else if (action == A_HIST) {
        g_showHistory = !g_showHistory; ComputeLayout(); ResizeToClient(); return;
    }
    else if (action == A_HISTCLEAR) { g_history.clear(); ComputeLayout(); return; }
    else if (action >= A_BASE_DEC && action <= A_BASE_BIN) {
        g_progBase = (action == A_BASE_DEC) ? 10 : (action == A_BASE_HEX) ? 16 : (action == A_BASE_OCT) ? 8 : 2;
    }
    else if (action >= A_UNIT_A_PREV && action <= A_UNIT_SWAP) {
        const ConvSpec& cs = CurConv();
        if (action == A_UNIT_A_PREV) g_convUnitA = (g_convUnitA - 1 + cs.count) % cs.count;
        else if (action == A_UNIT_A_NEXT) g_convUnitA = (g_convUnitA + 1) % cs.count;
        else if (action == A_UNIT_B_PREV) g_convUnitB = (g_convUnitB - 1 + cs.count) % cs.count;
        else if (action == A_UNIT_B_NEXT) g_convUnitB = (g_convUnitB + 1) % cs.count;
        else std::swap(g_convUnitA, g_convUnitB);
    }
    else if (action == A_DATE_A) g_dateFocus = 0;
    else if (action == A_DATE_B) g_dateFocus = 1;
    else if (g_view >= V_CURRENCY || g_view == V_DATE) {
        if (action >= L'0' && action <= L'9') InputDigit((wchar_t)action);
        else if (action == L'.') {
            if (g_view >= V_CURRENCY && g_convInput.find(L'.') == std::wstring::npos) g_convInput += L'.';
        }
        else if (action == A_BACK) {
            std::wstring& s = (g_view == V_DATE) ? (g_dateFocus == 0 ? g_dateA : g_dateB) : g_convInput;
            if (!s.empty()) s.pop_back();
            if (s.empty()) s = L"0";
        }
        else if (action == A_CLEAR) {
            if (g_view == V_DATE) { if (g_dateFocus == 0) g_dateA.clear(); else g_dateB.clear(); }
            else g_convInput = L"0";
        }
        else if (action == A_NEG) {
            if (g_view >= V_CURRENCY && !g_convInput.empty() && g_convInput[0] == L'-') g_convInput.erase(0, 1);
            else if (g_view >= V_CURRENCY) g_convInput.insert(g_convInput.begin(), L'-');
        }
    }
    else CalcAction(action, ch);
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

// ============================ 绘制 ============================
static void DrawGridButtons(HDC dc, const BtnDef* defs, int firstRect)
{
    const LocaleInfo& loc = L();
    COLORREF bgNum = RGB(255, 255, 255), bgOp = RGB(242, 242, 242);
    COLORREF hNum = RGB(230, 230, 230), hOp = RGB(222, 222, 222), press = RGB(207, 207, 207);
    COLORREF lineCol = RGB(224, 224, 224), fg = RGB(24, 24, 24);
    for (int i = 0; i < g_btnCount; ++i) {
        RectI r = g_btnRect[firstRect + i];
        int kind = defs[i].kind;
        bool isNum = (kind == 0);
        COLORREF bg = isNum ? bgNum : bgOp;
        if (g_press == 10000 + i) bg = press;
        else if (g_hover == 10000 + i) bg = isNum ? hNum : hOp;
        Fill(dc, r, bg);
        Line(dc, r.x, r.y, r.x + r.w, r.y, lineCol);
        Line(dc, r.x, r.y, r.x, r.y + r.h, lineCol);
        const wchar_t* s = defs[i].label ? defs[i].label : loc.dec;
        HFONT f = (kind == 1 && g_btnCols == 5) ? g_fontSym : g_fontBtn;
        TextIn(dc, r, s, f, fg);
    }
}

static void Paint(HDC dc)
{
    const LocaleInfo& loc = L();
    COLORREF bgTop = RGB(242, 242, 242), fg = RGB(24, 24, 24), fgDim = RGB(155, 155, 155);
    COLORREF lineCol = RGB(224, 224, 224);
    int bodyX = loc.rtl ? (g_showHistory ? S(HIST_W) : 0) : 0;
    int bodyW = S(BASE_W);
    int topH = S(48);

    Fill(dc, { 0, 0, g_cw, g_ch }, bgTop);
    // 顶栏
    Fill(dc, { bodyX, 0, bodyW, topH }, bgTop);
    DrawHamburger(dc, g_hambRect, (g_hover == A_HAMB) ? fgDim : fg);
    TextIn(dc, { bodyX + S(48), 0, bodyW - S(96), topH }, ViewLabel(g_view), g_fontUI, fg,
           loc.rtl ? (DT_RIGHT | DT_VCENTER | DT_SINGLELINE) : (DT_LEFT | DT_VCENTER | DT_SINGLELINE));
    DrawHistoryIcon(dc, g_histBtnRect, g_showHistory ? RGB(0, 120, 215) : ((g_hover == A_HIST) ? fgDim : fg));

    if (g_view == V_STD || g_view == V_SCI || g_view == V_PROG) {
        int dispH = S(128);
        if (g_view == V_PROG) dispH = S(104);
        Fill(dc, { bodyX, topH, bodyW, dispH }, bgTop);
        UINT al = loc.rtl ? (DT_LEFT | DT_VCENTER | DT_SINGLELINE) : (DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        UINT dAL = loc.rtl ? (DT_LEFT | DT_BOTTOM | DT_SINGLELINE) : (DT_RIGHT | DT_BOTTOM | DT_SINGLELINE);
        std::wstring ex = g_afterEq ? (g_exprLine + L" =") : DisplayExpr();
        TextIn(dc, { bodyX + S(14), topH + S(10), bodyW - S(28), S(26) }, ex.c_str(), g_fontSmall, fgDim, al);
        std::wstring disp;
        if (g_view == V_PROG) {
            long long iv = 0;
            if (ParseIntToken(g_afterEq ? g_final : g_expr, iv)) disp = FormatIntBase(iv, g_progBase);
            else disp = CurrentDisplay();
        } else disp = CurrentDisplay();
        HFONT f = (disp.size() > 12) ? g_fontBtn : g_fontBig;
        TextIn(dc, { bodyX + S(14), topH + S(44), bodyW - S(28), dispH - S(48) }, disp.c_str(), f,
               (!g_errMsg.empty()) ? RGB(200, 40, 40) : fg, dAL);
        if (g_view == V_PROG) {
            // 其他进制小字提示
            long long iv = 0;
            std::wstring src = g_afterEq ? g_final : g_expr;
            if (src.empty() || !ParseIntToken(src, iv)) iv = 0;
            std::wstring others = L"DEC " + FormatIntBase(iv, 10) + L"  HEX " + FormatIntBase(iv, 16)
                                + L"  OCT " + FormatIntBase(iv, 8) + L"  BIN " + FormatIntBase(iv, 2);
            TextIn(dc, { bodyX + S(8), topH + dispH + S(30), bodyW - S(16), S(28) },
                   others.c_str(), g_fontSmall, fgDim, al);
            // 进制按钮
            const wchar_t* bases[4] = { L"DEC", L"HEX", L"OCT", L"BIN" };
            for (int i = 0; i < 4; ++i) {
                bool sel = (g_progBase == (i == 0 ? 10 : i == 1 ? 16 : i == 2 ? 8 : 2));
                Fill(dc, g_baseRect[i], sel ? RGB(220, 235, 250) : RGB(242, 242, 242));
                TextIn(dc, g_baseRect[i], bases[i], g_fontMem, sel ? RGB(0, 100, 200) : fgDim);
            }
            Line(dc, bodyX, topH + dispH + S(30) + S(28) - 1, bodyX + bodyW, topH + dispH + S(30) + S(28) - 1, lineCol);
        } else if (g_view == V_STD) {
            Fill(dc, { bodyX, topH + dispH, bodyW, S(36) }, bgTop);
            for (int i = 0; i < 6; ++i) {
                bool en = (i >= 2 && i <= 4) || ((i == 0 || i == 1 || i == 5) && g_hasMem);
                TextIn(dc, g_memRect[i], MEM_LABEL[i], g_fontMem, en ? fg : fgDim);
            }
            Line(dc, bodyX, topH + dispH + S(36) - 1, bodyX + bodyW, topH + dispH + S(36) - 1, lineCol);
        } else {
            Line(dc, bodyX, topH + dispH + S(36) - 1, bodyX + bodyW, topH + dispH + S(36) - 1, lineCol);
        }
        const BtnDef* defs = (g_view == V_STD) ? BTN_STD : (g_view == V_SCI) ? BTN_SCI : BTN_PROG;
        DrawGridButtons(dc, defs, 0);
    }
    else if (g_view >= V_CURRENCY) {
        const ConvSpec& cs = CurConv();
        int curUnitA = g_convUnitA, curUnitB = g_convUnitB;
        Fill(dc, { bodyX, topH, bodyW, S(210) }, bgTop);
        UINT al = loc.rtl ? (DT_LEFT | DT_VCENTER | DT_SINGLELINE) : (DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        // 标签与数值区随 RTL 对称镜像，避免与单位按钮重叠
        RectI lblA = loc.rtl ? RectI{ g_convBoxA.x + g_convBoxA.w - S(56), g_convBoxA.y, S(50), g_convBoxA.h }
                             : RectI{ g_convBoxA.x + S(4), g_convBoxA.y, S(50), g_convBoxA.h };
        RectI numA = loc.rtl ? RectI{ g_convBoxA.x + S(110), g_convBoxA.y, g_convBoxA.w - S(170), g_convBoxA.h }
                             : RectI{ g_convBoxA.x + S(56), g_convBoxA.y, g_convBoxA.w - S(170), g_convBoxA.h };
        RectI lblB = loc.rtl ? RectI{ g_convBoxB.x + g_convBoxB.w - S(56), g_convBoxB.y, S(50), g_convBoxB.h }
                             : RectI{ g_convBoxB.x + S(4), g_convBoxB.y, S(50), g_convBoxB.h };
        RectI numB = loc.rtl ? RectI{ g_convBoxB.x + S(110), g_convBoxB.y, g_convBoxB.w - S(170), g_convBoxB.h }
                             : RectI{ g_convBoxB.x + S(56), g_convBoxB.y, g_convBoxB.w - S(170), g_convBoxB.h };
        UINT lblAL = loc.rtl ? (DT_RIGHT | DT_VCENTER | DT_SINGLELINE) : (DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        // From
        TextIn(dc, lblA, loc.lbl_from, g_fontSmall, fgDim, lblAL);
        std::wstring vA = FormatNumber(wcstod(NormExpr(g_convInput).c_str(), nullptr));
        std::wstring vB = ConvResult();
        TextIn(dc, numA, vA.c_str(), (vA.size() > 9 ? g_fontBtn : g_fontBig), fg, al);
        // To
        TextIn(dc, lblB, loc.lbl_to, g_fontSmall, fgDim, lblAL);
        TextIn(dc, numB, vB.c_str(), (vB.size() > 9 ? g_fontBtn : g_fontBig), fg, al);
        // 单位按钮（点击切换）
        auto drawUnit = [&](const RectI& r, int idx, int hoverId, int pressId) {
            COLORREF bg = (g_press == pressId) ? RGB(207, 207, 207)
                        : (g_hover == hoverId) ? RGB(222, 222, 222) : RGB(255, 255, 255);
            Fill(dc, r, bg);
            Line(dc, r.x, r.y, r.x + r.w, r.y, lineCol);
            Line(dc, r.x, r.y, r.x, r.y + r.h, lineCol);
            Line(dc, r.x + r.w, r.y, r.x + r.w, r.y + r.h, lineCol);
            Line(dc, r.x, r.y + r.h, r.x + r.w, r.y + r.h, lineCol);
            std::wstring ulabel = cs.units[idx].sym;
            if (g_view == V_CURRENCY) ulabel += L" \u25be";
            TextIn(dc, r, ulabel.c_str(), g_fontUI, fg);
        };
        drawUnit(g_convUnitRectA, curUnitA, A_UNIT_BOX_A, A_UNIT_BOX_A);
        drawUnit(g_convUnitRectB, curUnitB, A_UNIT_BOX_B, A_UNIT_BOX_B);
        TextIn(dc, g_convSwap, L"\u2195", g_fontUI, fgDim);
        if (g_view == V_CURRENCY) {
            std::wstring status;
            COLORREF scol = fgDim;
            if (g_fxStatus == FX_LIVE) {
                status = std::wstring(loc.fx_live) + L" · " + g_fxDate;
                scol = RGB(0, 120, 215);
            } else if (g_fxStatus == FX_LOADING) status = loc.fx_loading;
            else if (g_fxStatus == FX_CACHED) status = std::wstring(loc.fx_cached) + L" · " + g_fxDate;
            else status = loc.fx_offline;
            TextIn(dc, g_fxStatusRect, status.c_str(), g_fontSmall, scol,
                   (loc.rtl ? DT_RIGHT : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            COLORREF rbg = (g_press == A_FX_REFRESH) ? RGB(207, 207, 207)
                         : (g_hover == A_FX_REFRESH) ? RGB(222, 222, 222) : RGB(242, 242, 242);
            Fill(dc, g_fxRefreshRect, rbg);
            Line(dc, g_fxRefreshRect.x, g_fxRefreshRect.y,
                 g_fxRefreshRect.x + g_fxRefreshRect.w, g_fxRefreshRect.y, lineCol);
            TextIn(dc, g_fxRefreshRect, L"\u21bb", g_fontUI,
                   (g_fxStatus == FX_LIVE) ? RGB(0, 120, 215) : fgDim);
        }
        Line(dc, bodyX, topH + S(210) - 1, bodyX + bodyW, topH + S(210) - 1, lineCol);
        DrawGridButtons(dc, BTN_PAD, 0);
    }
    else { // V_DATE
        Fill(dc, { bodyX, topH, bodyW, S(210) }, bgTop);
        auto drawDate = [&](const RectI& r, const std::wstring& val, bool focus, int hoverId) {
            COLORREF bg = focus ? RGB(232, 243, 255) : (g_hover == hoverId ? RGB(235, 235, 235) : RGB(255, 255, 255));
            Fill(dc, r, bg);
            Line(dc, r.x, r.y, r.x + r.w, r.y, focus ? RGB(0, 120, 215) : lineCol);
            Line(dc, r.x, r.y + r.h, r.x + r.w, r.y + r.h, lineCol);
            RectI tr = loc.rtl ? RectI{ r.x + S(6), r.y, r.w - S(44), r.h }
                               : RectI{ r.x + S(38), r.y, r.w - S(44), r.h };
            TextIn(dc, tr, val.c_str(), g_fontUI, fg,
                   loc.rtl ? (DT_RIGHT | DT_VCENTER | DT_SINGLELINE) : (DT_LEFT | DT_VCENTER | DT_SINGLELINE));
            // 右侧日历图标，提示点击可弹出月历选择
            RectI ir = loc.rtl ? RectI{ r.x + S(6), r.y, S(34), r.h }
                               : RectI{ r.x + r.w - S(40), r.y, S(34), r.h };
            TextIn(dc, ir, L"\U0001F4C5", g_fontUI, fgDim);
        };
        drawDate(g_dateBoxA, g_dateA, g_dateFocus == 0, A_DATE_A);
        drawDate(g_dateBoxB, g_dateB, g_dateFocus == 1, A_DATE_B);
        TextIn(dc, g_dateRes, DateDiffText().c_str(), g_fontBig, fg,
               loc.rtl ? (DT_LEFT | DT_VCENTER | DT_SINGLELINE) : (DT_RIGHT | DT_VCENTER | DT_SINGLELINE));
        Line(dc, bodyX, topH + S(210) - 1, bodyX + bodyW, topH + S(210) - 1, lineCol);
        DrawGridButtons(dc, BTN_PAD, 0);
    }

    // 历史侧栏
    if (g_showHistory) {
        int sideX = loc.rtl ? 0 : bodyW;
        Fill(dc, { sideX, 0, S(HIST_W), g_ch }, RGB(255, 255, 255));
        TextIn(dc, loc.rtl ? RectI{ sideX + S(54), 0, S(HIST_W) - S(64), S(40) }
                           : RectI{ sideX + S(10), 0, S(HIST_W) - S(60), S(40) },
               loc.hist_title, g_fontUI, fg,
               loc.rtl ? (DT_RIGHT | DT_VCENTER | DT_SINGLELINE) : (DT_LEFT | DT_VCENTER | DT_SINGLELINE));
        Fill(dc, g_histClearRect, RGB(255, 255, 255));
        TextIn(dc, g_histClearRect, L"\u2715", g_fontSmall, g_hover == A_HISTCLEAR ? RGB(200, 40, 40) : fgDim);
        Line(dc, sideX, S(40), sideX + S(HIST_W), S(40), lineCol);
        if (g_history.empty())
            TextIn(dc, { sideX, S(60), S(HIST_W), S(40) }, loc.hist_empty, g_fontSmall, fgDim);
        else for (int i = 0; i < g_histCount; ++i) {
            RectI r = g_histItemRect[i];
            bool hovDel = (g_hover == A_HISTDEL + i);
            if (g_hover == 300 + i || hovDel) Fill(dc, r, RGB(238, 238, 238));
            // 文字区避开删除按钮：LTR 右侧留空，RTL 左侧留空
            RectI tr = r;
            int dw = S(30) + S(6);
            if (loc.rtl) { tr.x += dw; tr.w -= dw; }
            else         { tr.w -= dw; }
            TextIn(dc, tr, g_history[g_history.size() - 1 - i].c_str(), g_fontSmall, fg,
                   (loc.rtl ? DT_LEFT : DT_RIGHT) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            // 单条删除按钮
            RectI dr = g_histDelRect[i];
            if (hovDel) {
                Fill(dc, dr, RGB(255, 220, 220));
                TextIn(dc, dr, L"\u2715", g_fontSmall, RGB(200, 40, 40),
                       DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            } else {
                TextIn(dc, dr, L"\u2715", g_fontSmall, RGB(190, 190, 190),
                       DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }
        Line(dc, loc.rtl ? sideX + S(HIST_W) : sideX, 0, loc.rtl ? sideX + S(HIST_W) : sideX, g_ch, lineCol);
    }

    // 侧滑导航面板
    if (g_navOpen) {
        auto items = BuildNav();
        Fill(dc, g_navRect, RGB(255, 255, 255));
        Line(dc, loc.rtl ? g_navRect.x : g_navRect.x + g_navRect.w - 1, 0,
                 loc.rtl ? g_navRect.x : g_navRect.x + g_navRect.w - 1, g_ch, lineCol);
        for (int i = 0; i < g_navCount; ++i) {
            RectI r = g_navItemRect[i];
            int idx = 0;
            int ny = S(52) - g_navScroll;
            for (size_t j = 0; j < items.size(); ++j) {
                int ih = (items[j].type == 0) ? S(40) : S(44);
                if (ny == r.y) { idx = (int)j; break; }
                ny += ih;
            }
            if (idx >= (int)items.size()) continue;
            const NavItem& it = items[idx];
            int hid = 2000 + idx;
            if (it.type == 0) {
                if (it.label && *it.label)
                    TextIn(dc, { r.x + S(20), r.y, r.w - S(40), r.h }, it.label, g_fontNavHdr, fgDim,
                           loc.rtl ? (DT_RIGHT | DT_VCENTER | DT_SINGLELINE) : (DT_LEFT | DT_VCENTER | DT_SINGLELINE));
            } else {
                bool sel = (it.type == 1 && it.value == g_view);
                if (g_hover == hid || g_press == hid) Fill(dc, r, RGB(238, 238, 238));
                if (sel) Fill(dc, { loc.rtl ? r.x + r.w - S(3) : r.x, r.y, S(3), r.h }, RGB(0, 120, 215));
                TextIn(dc, { r.x + S(20), r.y, r.w - S(40), r.h }, it.label, g_fontNav,
                       sel ? RGB(0, 120, 215) : fg,
                       loc.rtl ? (DT_RIGHT | DT_VCENTER | DT_SINGLELINE) : (DT_LEFT | DT_VCENTER | DT_SINGLELINE));
            }
        }
    }
}

// ============================ 命中测试 ============================
static int HitTest(int x, int y)
{
    POINT pt = { x, y };
    if (g_navOpen) {
        if (InRect(g_navRect, pt)) {
            auto items = BuildNav();
            int ny = S(52) - g_navScroll;
            for (size_t j = 0; j < items.size(); ++j) {
                int ih = (items[j].type == 0) ? S(40) : S(44);
                if (y >= ny && y < ny + ih) {
                    if (items[j].type == 1) return 4000 + items[j].value; // 切换视图
                    if (items[j].type == 2) return items[j].value;         // 菜单动作
                    return -1;
                }
                ny += ih;
            }
            return -1;
        }
        return 200; // 点击导航外关闭菜单
    }
    if (InRect(g_hambRect, pt)) return A_HAMB;
    if (InRect(g_histBtnRect, pt)) return A_HIST;
    if (g_showHistory && InRect(g_histClearRect, pt)) return A_HISTCLEAR;
    if (g_view == V_STD) for (int i = 0; i < 6; ++i) if (InRect(g_memRect[i], pt)) return 100 + i;
    if (g_view == V_PROG) for (int i = 0; i < 4; ++i)
        if (InRect(g_baseRect[i], pt)) return A_BASE_DEC + i;
    if (g_view == V_DATE) {
        if (InRect(g_dateBoxA, pt)) return A_DATE_A;
        if (InRect(g_dateBoxB, pt)) return A_DATE_B;
    }
    if (g_view == V_CURRENCY && InRect(g_fxRefreshRect, pt)) return A_FX_REFRESH;
    if (g_view >= V_CURRENCY) {
        if (InRect(g_convUnitRectA, pt)) return A_UNIT_BOX_A;
        if (InRect(g_convUnitRectB, pt)) return A_UNIT_BOX_B;
    }
    for (int i = 0; i < g_btnCount; ++i)
        if (InRect(g_btnRect[i], pt)) return 10000 + i;
    if (g_showHistory) {
        for (int i = 0; i < g_histCount; ++i)
            if (InRect(g_histDelRect[i], pt)) return A_HISTDEL + i;
        for (int i = 0; i < g_histCount; ++i)
            if (InRect(g_histItemRect[i], pt)) return 300 + i;
    }
    return -1;
}

static void OnClick(int action)
{
    if (action >= 4000 && action < 4000 + V_COUNT) {
        g_view = action - 4000; g_navOpen = false; g_navScroll = 0;
        ComputeLayout(); InvalidateRect(g_hwnd, nullptr, FALSE); return;
    }
    if (action == A_FX_REFRESH) { StartFxFetch(); InvalidateRect(g_hwnd, nullptr, FALSE); return; }
    if (action == A_UNIT_BOX_A || action == A_UNIT_BOX_B) {
        const ConvSpec& cs = CurConv();
        if (g_view == V_CURRENCY) {
            const LocaleInfo& loc = L();
            bool isA = (action == A_UNIT_BOX_A);
            int cur = isA ? g_convUnitA : g_convUnitB;
            HMENU menu = CreatePopupMenu();
            for (int i = 0; i < cs.count; ++i)
                AppendMenuW(menu, MF_STRING | (i == cur ? MF_CHECKED : 0), 20001 + i, cs.units[i].sym);
            RECT r = ToRECT(isA ? g_convUnitRectA : g_convUnitRectB);
            POINT p = { loc.rtl ? r.left : r.right, r.bottom };
            ClientToScreen(g_hwnd, &p);
            int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | (loc.rtl ? TPM_LEFTALIGN : TPM_RIGHTALIGN),
                                     p.x, p.y, 0, g_hwnd, nullptr);
            DestroyMenu(menu);
            if (cmd >= 20001 && cmd < 20001 + cs.count) {
                int pick = cmd - 20001;
                if (isA) g_convUnitA = pick; else g_convUnitB = pick;
                InvalidateRect(g_hwnd, nullptr, FALSE);
            }
        } else {
            if (action == A_UNIT_BOX_A) g_convUnitA = (g_convUnitA + 1) % cs.count;
            else g_convUnitB = (g_convUnitB + 1) % cs.count;
            InvalidateRect(g_hwnd, nullptr, FALSE);
        }
        return;
    }
    if (action >= 300 && action < 300 + 16) {
        const std::wstring& line = g_history[g_history.size() - 1 - (action - 300)];
        size_t eq = line.rfind(L'=');
        if (eq != std::wstring::npos) {
            std::wstring res = line.substr(eq + 1);
            std::wstring norm;
            for (wchar_t c : res) {
                if (c == L'.' || c == L',' || c == 0x066B) norm += L'.';
                else if (c == L'\u202f' || c == L'\u00a0' || c == 0x066C) continue;
                else norm += c;
            }
            g_expr = norm; g_errMsg.clear(); g_afterEq = false;
            InvalidateRect(g_hwnd, nullptr, FALSE);
        }
        return;
    }
    if (action >= 10000 && action < 10000 + 36) {
        int i = action - 10000;
        const BtnDef* defs = (g_view == V_STD) ? BTN_STD : (g_view == V_SCI) ? BTN_SCI :
                             (g_view == V_PROG) ? BTN_PROG : BTN_PAD;
        if (i < g_btnCount) PressAction(defs[i].action, (wchar_t)defs[i].action);
        return;
    }
    if (action == A_HAMB || action == A_HIST || action == A_HISTCLEAR) { PressAction(action, 0); return; }
    if (action >= A_HISTDEL && action < A_HISTDEL + 16) {
        size_t gi = g_history.size() - 1 - (size_t)(action - A_HISTDEL);
        if (gi < g_history.size()) g_history.erase(g_history.begin() + gi);
        g_hover = -1; ComputeLayout(); InvalidateRect(g_hwnd, nullptr, FALSE); return;
    }
    if (action == A_DATE_A || action == A_DATE_B) {
        int t = (action == A_DATE_A) ? 0 : 1;
        OpenDatePicker(t, t == 0 ? g_dateBoxA : g_dateBoxB);
        return;
    }
    // 菜单动作交由 WM_COMMAND 处理
    SendMessageW(g_hwnd, WM_COMMAND, action, 0);
}

// ============================ 语言 / 菜单 / 关于 ============================
static void SetLocale(int idx, bool save)
{
    g_locIdx = idx; g_autoLang = false;
    MakeFonts(); SetWindowTextW(g_hwnd, L().title);
    ComputeLayout(); ResizeToClient();
    InvalidateRect(g_hwnd, nullptr, FALSE);
    if (save) {
        HKEY hk;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_PATH, 0, nullptr, 0, KEY_WRITE, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
            RegSetValueExW(hk, L"Language", 0, REG_SZ, (const BYTE*)L().tag, (DWORD)(wcslen(L().tag) + 1) * sizeof(wchar_t));
            RegCloseKey(hk);
        }
    }
}
static int DetectSystemLocale()
{
    // 真实签名：BOOL GetSystemPreferredUILanguages(DWORD, PULONG, PWSTR, PULONG)
    // 第三参数是输出缓冲区指针（以 NUL 分隔的多字符串），不是 PWSTR*
    typedef BOOL (WINAPI *GetSysPrefFn)(DWORD, PULONG, PWSTR, PULONG);
    GetSysPrefFn fn = (GetSysPrefFn)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetSystemPreferredUILanguages");
    if (fn) {
        ULONG cnt = 0, sz = 0;
        if (fn(MUI_LANGUAGE_NAME, &cnt, nullptr, &sz) && cnt > 0 && sz > 0) {
            std::vector<wchar_t> buf(sz);
            if (fn(MUI_LANGUAGE_NAME, &cnt, buf.data(), &sz)) {
                std::vector<std::wstring> tags;
                const wchar_t* p = buf.data();
                ULONG used = (sz < buf.size()) ? sz : (ULONG)buf.size();
                const wchar_t* end = buf.data() + used;
                while (p < end && *p) {
                    tags.emplace_back(p);
                    p += wcslen(p) + 1;
                }
                for (const std::wstring& tag : tags)
                    for (int j = 0; j < g_localeCount; ++j)
                        if (_wcsicmp(tag.c_str(), g_locales[j].tag) == 0) return j;
                for (const std::wstring& tag : tags) {
                    size_t d = tag.find(L'-');
                    std::wstring prim = (d == std::wstring::npos) ? tag : tag.substr(0, d);
                    for (int j = 0; j < g_localeCount; ++j) {
                        std::wstring lt = g_locales[j].tag;
                        size_t ld = lt.find(L'-');
                        if (_wcsicmp(prim.c_str(), (ld == std::wstring::npos ? lt : lt.substr(0, ld)).c_str()) == 0)
                            return j;
                    }
                }
            }
        }
    }
    LANGID lang = GetUserDefaultUILanguage();
    switch (PRIMARYLANGID(lang)) {
        case LANG_CHINESE: return (SUBLANGID(lang) == SUBLANG_CHINESE_TRADITIONAL) ? 1 : 0;
        case LANG_ENGLISH: return (SUBLANGID(lang) == SUBLANG_ENGLISH_UK) ? 3 : 2;
        case LANG_SPANISH: return 4;
        case LANG_PORTUGUESE: return (SUBLANGID(lang) == SUBLANG_PORTUGUESE_BRAZILIAN) ? 7 : 6;
        case LANG_FRENCH: return (SUBLANGID(lang) == SUBLANG_FRENCH_CANADIAN) ? 9 : 8;
        case LANG_GERMAN: return (SUBLANGID(lang) == SUBLANG_GERMAN_SWISS) ? 11 : 10;
        case LANG_JAPANESE: return 12;
        case LANG_RUSSIAN: return 13;
        case LANG_ARABIC: return 14;
        case LANG_INDONESIAN: return 15;
        case LANG_MALAY: return 16;
        case LANG_KOREAN: return 17;
        case LANG_ITALIAN: return 18;
        case LANG_DUTCH: return (SUBLANGID(lang) == SUBLANG_DUTCH_BELGIAN) ? 20 : 19;
        case LANG_VIETNAMESE: return 21;
        case LANG_POLISH: return 22;
    }
    return 2;
}
static void InitLocale(int argc, wchar_t** argv)
{
    std::wstring cmdTag;
    for (int i = 1; i < argc; ++i)
        if (wcsncmp(argv[i], L"--lang=", 7) == 0) cmdTag = argv[i] + 7;
    if (!cmdTag.empty()) {
        for (int j = 0; j < g_localeCount; ++j)
            if (_wcsicmp(cmdTag.c_str(), g_locales[j].tag) == 0) { g_locIdx = j; g_autoLang = false; return; }
    }
    HKEY hk; wchar_t buf[64] = { 0 }; DWORD sz = sizeof(buf);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_PATH, 0, KEY_READ, &hk) == ERROR_SUCCESS) {
        if (RegQueryValueExW(hk, L"Language", nullptr, nullptr, (BYTE*)buf, &sz) == ERROR_SUCCESS && *buf) {
            for (int j = 0; j < g_localeCount; ++j)
                if (_wcsicmp(buf, g_locales[j].tag) == 0) { RegCloseKey(hk); g_locIdx = j; g_autoLang = false; return; }
        }
        RegCloseKey(hk);
    }
    g_locIdx = DetectSystemLocale(); g_autoLang = true;
}
static void ShowLangMenu()
{
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING | (g_autoLang ? MF_CHECKED : 0), 9000, L().m_auto);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    for (int i = 0; i < g_localeCount; ++i)
        AppendMenuW(menu, MF_STRING | ((!g_autoLang && g_locIdx == i) ? MF_CHECKED : 0), 9100 + i, g_locales[i].name);
    POINT p = { g_navRect.x + (L().rtl ? 0 : S(NAV_W)), S(50) };
    ClientToScreen(g_hwnd, &p);
    TrackPopupMenu(menu, L().rtl ? TPM_RIGHTALIGN : TPM_LEFTALIGN, p.x, p.y, 0, g_hwnd, nullptr);
    DestroyMenu(menu);
}
static void CopyResult()
{
    std::wstring s = (g_view >= V_CURRENCY) ? ConvResult()
                   : (g_view == V_DATE) ? DateDiffText() : CurrentDisplay();
    if (OpenClipboard(g_hwnd)) {
        EmptyClipboard();
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (s.size() + 1) * sizeof(wchar_t));
        if (h) {
            wchar_t* p = (wchar_t*)GlobalLock(h); wcscpy(p, s.c_str()); GlobalUnlock(h);
            SetClipboardData(CF_UNICODETEXT, h);
        }
        CloseClipboard();
    }
}
static LRESULT CALLBACK AboutProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    static HFONT fTitle = nullptr, fText = nullptr, fLink = nullptr;
    static HWND hLink = nullptr;
    static int W = 400, H = 252;
    const LocaleInfo& loc = L();
    switch (msg) {
        case WM_CREATE: {
            W = S(400); H = S(252);
            fTitle = CreateFontW(-S(20), 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            fText  = CreateFontW(-S(13), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            fLink  = CreateFontW(-S(13), 0, 0, 0, 400, 1, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            int x = S(20), y = S(18), w = W - S(40);
            CreateWindowExW(0, L"STATIC", loc.a_title, WS_CHILD | WS_VISIBLE, x, y, w, S(30), h, (HMENU)1, g_hInst, nullptr);
            CreateWindowExW(0, L"STATIC", loc.title, WS_CHILD | WS_VISIBLE, x, y + S(36), w, S(26), h, (HMENU)2, g_hInst, nullptr);
            std::wstring desc = loc.a_desc;
            CreateWindowExW(0, L"STATIC", desc.c_str(), WS_CHILD | WS_VISIBLE, x, y + S(66), w, S(34), h, (HMENU)3, g_hInst, nullptr);
            std::wstring author = std::wstring(loc.a_author) + L": " + APP_AUTHOR;
            CreateWindowExW(0, L"STATIC", author.c_str(), WS_CHILD | WS_VISIBLE, x, y + S(104), w, S(22), h, (HMENU)4, g_hInst, nullptr);
            CreateWindowExW(0, L"STATIC", loc.a_repo, WS_CHILD | WS_VISIBLE, x, y + S(130), w, S(20), h, (HMENU)5, g_hInst, nullptr);
            hLink = CreateWindowExW(0, L"STATIC", APP_REPO, WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOTIFY,
                                    x, y + S(150), w, S(22), h, (HMENU)6, g_hInst, nullptr);
            CreateWindowExW(0, L"BUTTON", loc.a_ok, WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                            W - S(110), H - S(44), S(90), S(30), h, (HMENU)IDOK, g_hInst, nullptr);
            SendMessageW(GetDlgItem(h, 1), WM_SETFONT, (WPARAM)fTitle, TRUE);
            for (int id = 2; id <= 5; ++id) SendMessageW(GetDlgItem(h, id), WM_SETFONT, (WPARAM)fText, TRUE);
            SendMessageW(hLink, WM_SETFONT, (WPARAM)fLink, TRUE);
            SendMessageW(GetDlgItem(h, IDOK), WM_SETFONT, (WPARAM)fText, TRUE);
            RECT pr; GetWindowRect(g_hwnd, &pr);
            SetWindowPos(h, nullptr, pr.left + (pr.right - pr.left - W) / 2,
                         pr.top + (pr.bottom - pr.top - H) / 2, W, H, SWP_NOZORDER);
            return 0;
        }
        case WM_CTLCOLORSTATIC:
            SetBkMode((HDC)wp, TRANSPARENT);
            SetTextColor((HDC)wp, ((HWND)lp == hLink) ? RGB(0, 100, 220) : RGB(24, 24, 24));
            return (LRESULT)GetStockObject(WHITE_BRUSH);
        case WM_COMMAND:
            if (LOWORD(wp) == 6 && HIWORD(wp) == STN_CLICKED)
                ShellExecuteW(h, L"open", APP_REPO, nullptr, nullptr, SW_SHOWNORMAL);
            else if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) DestroyWindow(h);
            return 0;
        case WM_CLOSE: DestroyWindow(h); return 0;
        case WM_DESTROY:
            DeleteObject(fTitle); DeleteObject(fText); DeleteObject(fLink);
            g_about = nullptr;
            if (g_hwnd) { EnableWindow(g_hwnd, TRUE); SetForegroundWindow(g_hwnd); }
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ============================ 主窗口过程 ============================
static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
        case WM_CREATE:
            g_hwnd = h; MakeFonts(); ComputeLayout(); ResizeToClient();
            LoadFxCache(); StartFxFetch();
            return 0;
        case WM_FX_DONE: {
            FxResult* r = (FxResult*)lp;
            if (r && r->ok) ApplyFxResult(*r);
            else g_fxStatus = (!g_fxDate.empty()) ? FX_CACHED : FX_OFFLINE;
            delete r;
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, g_cw, g_ch);
            HBITMAP old = (HBITMAP)SelectObject(mem, bmp);
            Paint(mem);
            BitBlt(dc, 0, 0, g_cw, g_ch, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_MOUSEWHEEL:
            if (g_navOpen) {
                int delta = GET_WHEEL_DELTA_WPARAM(wp);
                // 每格滚轮滚动约一个菜单项高度（默认 120 delta → 44px），不再缓慢挪动
                g_navScroll -= (int)((long long)delta * S(44) / WHEEL_DELTA);
                if (g_navScroll < 0) g_navScroll = 0;
                if (g_navScroll > S(1200)) g_navScroll = S(1200);
                ComputeLayout(); InvalidateRect(h, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEMOVE: {
            int hit = HitTest(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if (hit != g_hover) {
                g_hover = hit; InvalidateRect(h, nullptr, FALSE);
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 }; TrackMouseEvent(&tme);
            }
            return 0;
        }
        case WM_MOUSELEAVE: g_hover = -1; InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_LBUTTONDOWN:
            g_press = HitTest(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            InvalidateRect(h, nullptr, FALSE); SetCapture(h); return 0;
        case WM_LBUTTONUP: {
            int hit = HitTest(GET_X_LPARAM(lp), GET_Y_LPARAM(lp)), down = g_press;
            g_press = -1; ReleaseCapture(); InvalidateRect(h, nullptr, FALSE);
            if (hit >= 0 && hit == down) OnClick(hit);
            return 0;
        }
        case WM_COMMAND: {
            WORD id = LOWORD(wp);
            if (id >= 9100 && id < 9100 + g_localeCount) { SetLocale(id - 9100, true); return 0; }
            switch (id) {
                case 9000: {
                    g_autoLang = true; g_locIdx = DetectSystemLocale();
                    HKEY hk;
                    if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_PATH, 0, KEY_WRITE, &hk) == ERROR_SUCCESS) {
                        RegDeleteValueW(hk, L"Language"); RegCloseKey(hk);
                    }
                    MakeFonts(); SetWindowTextW(h, L().title);
                    g_navOpen = false; ComputeLayout(); ResizeToClient();
                    InvalidateRect(h, nullptr, FALSE); return 0;
                }
                case 9001:
                    g_keepOnTop = !g_keepOnTop;
                    SetWindowPos(h, g_keepOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
                    return 0;
                case 9002:
                    g_showHistory = !g_showHistory; g_navOpen = false; ComputeLayout(); ResizeToClient();
                    InvalidateRect(h, nullptr, FALSE); return 0;
                case 9003: CopyResult(); return 0;
                case 9004:
                    ShellExecuteW(h, L"open", APP_REPO, nullptr, nullptr, SW_SHOWNORMAL); return 0;
                case 9005:
                    g_navOpen = false;
                    if (!g_about) {
                        g_about = CreateWindowExW(WS_EX_DLGMODALFRAME, CLASS_ABOUT, L().a_title,
                                                  WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, 0, 0, 400, 252,
                                                  h, nullptr, g_hInst, nullptr);
                        if (g_about) { EnableWindow(h, FALSE); SetForegroundWindow(g_about); }
                    }
                    return 0;
                case 9006: PostMessageW(h, WM_CLOSE, 0, 0); return 0;
                case 9007: ShowLangMenu(); return 0;
            }
            return 0;
        }
        case WM_KEYDOWN: {
            wchar_t k = (wchar_t)wp;
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (ctrl && k == L'C') { CopyResult(); return 0; }
            if (k == VK_ESCAPE) {
                if (g_navOpen) { g_navOpen = false; ComputeLayout(); InvalidateRect(h, nullptr, FALSE); }
                else PressAction(A_CLEAR, 0);
                return 0;
            }
            if (k == VK_BACK) { PressAction(A_BACK, 0); return 0; }
            if (k == VK_RETURN || k == VK_OEM_NEC_EQUAL) {
                int act = (g_view == V_STD || g_view == V_SCI) ? A_EQ
                        : (g_view == V_PROG) ? A_EQ : A_NONE;
                if (act) PressAction(act, 0);
                return 0;
            }
            if (k >= L'0' && k <= L'9') { PressAction(k, k); return 0; }
            if (k >= VK_NUMPAD0 && k <= VK_NUMPAD9) { PressAction(L'0' + (k - VK_NUMPAD0), k); return 0; }
            if (k == L'.' || k == L',' || k == 0x066B || k == VK_DECIMAL) { PressAction(L'.', k); return 0; }
            if (k == L'+' || k == VK_ADD) { PressAction(L'+', k); return 0; }
            if (k == L'-' || k == VK_SUBTRACT) { PressAction(L'-', k); return 0; }
            if (k == L'*' || k == VK_MULTIPLY) { PressAction(L'*', k); return 0; }
            if (k == L'/' || k == VK_DIVIDE) { PressAction(L'/', k); return 0; }
            if (k == L'(' || k == L')' || k == L'^' || k == L'%') { PressAction(k, k); return 0; }
            if (k == L'=') { PressAction(A_EQ, 0); return 0; }
            if (k == VK_F1) { PressAction(A_HAMB, 0); return 0; }
            return 0;
        }
        case WM_DPICHANGED: {
            g_dpi = LOWORD(wp); g_dpiScale = g_dpi / 96.0; MakeFonts(); ComputeLayout();
            RECT* sug = (RECT*)lp;
            SetWindowPos(h, nullptr, sug->left, sug->top, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
            ResizeToClient(); return 0;
        }
        case WM_SYSCOMMAND:
            if ((wp & 0xFFF0) == SC_KEYMENU) return 0;
            return DefWindowProcW(h, msg, wp, lp);
        case WM_CLOSE: DestroyWindow(h); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow)
{
    g_hInst = hInst;
    typedef BOOL (WINAPI *SetDpiCtxFn)(DPI_AWARENESS_CONTEXT);
    SetDpiCtxFn setCtx = (SetDpiCtxFn)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (setCtx) setCtx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    else SetProcessDPIAware();
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_WIN95_CLASSES | ICC_DATE_CLASSES };
    InitCommonControlsEx(&icc);
    g_dpi = GetDpiForSystem(); g_dpiScale = g_dpi / 96.0;
    InitLocale(__argc, __wargv);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc; wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = CLASS_MAIN; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassW(&wc);
    WNDCLASSW wa = {};
    wa.lpfnWndProc = AboutProc; wa.hInstance = hInst;
    wa.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wa.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wa.lpszClassName = CLASS_ABOUT; wa.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassW(&wa);
    WNDCLASSW wcal = {};
    wcal.lpfnWndProc = CalProc; wcal.hInstance = hInst;
    wcal.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcal.lpszClassName = CLASS_CAL; wcal.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassW(&wcal);

    ComputeLayout();
    RECT wr = { 0, 0, g_cw, g_ch };
    AdjustWindowRectEx(&wr, WIN_STYLE, FALSE, 0);
    HWND h = CreateWindowExW(0, CLASS_MAIN, L().title, WIN_STYLE,
                             CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top,
                             nullptr, nullptr, hInst, nullptr);
    if (!h) return 1;
    ShowWindow(h, nCmdShow); UpdateWindow(h);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return (int)msg.wParam;
}
