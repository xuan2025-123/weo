// 验证：mbOnDocumentReady 时注入键盘补丁（补全 e.key / e.code）
#include <windows.h>
#include <stdio.h>
#include <string>

#include "mb.h"

static void LogA(const char *fmt, ...)
{
    char buf[1600];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    HANDLE f = CreateFileW(L"C:////Users////XUAN////AppData////Local////Temp////mbhost_log.txt",
                           FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD w = 0;
        WriteFile(f, buf, (DWORD)strlen(buf), &w, nullptr);
        CloseHandle(f);
    }
}

static mbWebView g_view = 0;
static HWND g_host = nullptr;
static mbWebFrameHandle g_mainFrame = 0;

#define P(...) do { printf(__VA_ARGS__); fflush(stdout); } while (0)

static void MB_CALL_TYPE OnTitleChanged(mbWebView w, void* param, const utf8* title)
{
    P("[title] %s\n", title ? (const char*)title : "(null)");
}

static void MB_CALL_TYPE OnJsCallback(mbWebView w, void* param, mbJsExecState es, mbJsValue v)
{
    P("[js] done\n");
}

// 键盘补丁：内核提供 keyCode，但 e.key/e.code 为空
static const char* kKbPatch =
    "window.__kbFix=1;"
    "(function(){"
    "var M={37:['ArrowLeft','ArrowLeft'],38:['ArrowUp','ArrowUp'],39:['ArrowRight','ArrowRight'],"
    "40:['ArrowDown','ArrowDown'],32:[' ','Space'],13:['Enter','Enter'],27:['Escape','Escape'],"
    "35:['End','End'],36:['Home','Home'],33:['PageUp','PageUp'],34:['PageDown','PageDown'],"
    "8:['Backspace','Backspace'],9:['Tab','Tab'],46:['Delete','Delete'],"
    "16:['Shift','ShiftLeft'],17:['Control','ControlLeft'],18:['Alt','AltLeft'],"
    "65:['a','KeyA'],87:['w','KeyW'],83:['s','KeyS'],68:['d','KeyD'],"
    "80:['p','KeyP'],82:['r','KeyR'],77:['m','KeyM']};"
    "document.addEventListener('keydown',function(e){"
    "  if(e.key) return;"
    "  var kc=e.keyCode||e.which||0;"
    "  var m=M[kc];"
    "  if(m){ try{ Object.defineProperty(e,'key',{value:m[0],configurable:true}); }catch(_){}"
    "         try{ Object.defineProperty(e,'code',{value:m[1],configurable:true}); }catch(_){} }"
    "},true);"
    "try{document.title=(document.title||'?')+'#KB';}catch(_){}"
    "})();";

static std::string g_appdir;
static void NavigateTo(const std::string& rel)
{
    std::string url = "file:///" + g_appdir + "/" + rel;
    mbLoadURL(g_view, (const utf8*)url.c_str());
}

static void MB_CALL_TYPE OnDocumentReady(mbWebView w, void* param, mbWebFrameHandle frameId)
{
    LogA("[MB] document ready");
    P("[doc-ready] frameId=%p\n", (void*)frameId);
    g_mainFrame = frameId;
    mbRunJs(w, frameId, (const utf8*)kKbPatch, FALSE, OnJsCallback, nullptr, 0);
}

static void MB_CALL_TYPE OnLoadingFinish(mbWebView w, void* param, mbWebFrameHandle frameId,
                                        const utf8* url, mbLoadingResult result, const utf8* fr)
{
    P("[load-finish] frame=%p\n", (void*)frameId);
    mbRunJsSync(w, frameId, (const utf8*)kKbPatch, FALSE);
}

static LRESULT CALLBACK LLKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION && g_view) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        unsigned int flags = (k->flags & 0x10) ? MB_EXTENDED : 0;
        if (wParam == WM_KEYDOWN) {
            mbFireKeyDownEvent(g_view, (unsigned int)k->vkCode, flags, (BOOL)(k->flags & 1));
            unsigned int ch = k->vkCode;
            if (ch >= 'A' && ch <= 'Z') ch += 32;
            mbFireKeyPressEvent(g_view, ch, flags, (BOOL)(k->flags & 1));
        } else if (wParam == WM_KEYUP) {
            mbFireKeyUpEvent(g_view, (unsigned int)k->vkCode, flags, (BOOL)(k->flags & 1));
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

static void BuildMenu(HWND hwnd)
{
    HMENU menu = CreateMenu();
    HMENU mMenu = CreatePopupMenu();
    AppendMenuW(mMenu, MF_STRING, 1001, L"返回游戏列表\tAlt+Home");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)mMenu, L"菜单");
    SetMenu(hwnd, menu);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        BuildMenu(hwnd);
        {
            HHOOK hk0 = SetWindowsHookExW(WH_KEYBOARD_LL, LLKeyboardProc, GetModuleHandleW(nullptr), 0);
            P("[step] hook-in-create=%p\n", (void*)hk0);
        }
        RECT rc;
        GetClientRect(hwnd, &rc);
        g_view = mbCreateWebWindow(MB_WINDOW_TYPE_CONTROL, hwnd, 0, 0, rc.right, rc.bottom);
        if (!g_view) return -1;
        mbSetAutoDrawToHwnd(g_view, TRUE);
        mbShowWindow(g_view, TRUE);
        mbOnTitleChanged(g_view, OnTitleChanged, nullptr);
        mbOnDocumentReady(g_view, OnDocumentReady, nullptr);
        mbOnLoadingFinish(g_view, OnLoadingFinish, nullptr);
        mbSetWindowTitleW(g_view, L"小游戏合集");
        // 与主程序一致：先 NavigateTo（延迟到消息循环后），这里直接加载
        NavigateTo("games/2048.html");
        return 0;
    }
    case WM_SETFOCUS: {
        if (g_view) {
            HWND c = mbGetHostHWND(g_view);
            if (c) { SetFocus(c); return 0; }
        }
        break;
    }
    case WM_TIMER:
        if (wp == 1) {
            KillTimer(hwnd, 1);
            // 用 JS 触发 location.href，模拟点击卡片导航
            const char* nav = "location.href='games/2048.html';";
            mbRunJs(g_view, 0, (const utf8*)nav, FALSE, nullptr, nullptr, 0);
            return 0;
        }
        if (wp == 2) { KillTimer(hwnd, 2); DestroyWindow(hwnd); return 0; }
        break;
    case WM_SIZE: {
        if (g_view) {
            RECT rc;
            GetClientRect(hwnd, &rc);
            mbResize(g_view, rc.right, rc.bottom);
        }
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow)
{
    setvbuf(stdout, nullptr, _IONBF, 0);

    g_appdir = "C:/Users/XUAN/AppData/Local/MiniGameSuite/app";
    mbSetMbMainDllPath(L"C:/Users/XUAN/AppData/Local/Temp/VERIFY_HK/mb132_x64.dll");
    mbInit(nullptr);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"MiniGameHost";
    RegisterClassExW(&wc);

    g_host = CreateWindowExW(0, L"MiniGameHost", L"小游戏合集", WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT, 1200, 800,
                             nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(g_host, 5);
    UpdateWindow(g_host);

    HHOOK hk = SetWindowsHookExW(WH_KEYBOARD_LL, LLKeyboardProc, GetModuleHandleW(nullptr), 0);
    P("[step] hook=%p\n", (void*)hk);
    SetTimer(g_host, 1, 2500, nullptr);
    SetTimer(g_host, 2, 20000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (hk) UnhookWindowsHookEx(hk);
    return 0;
}
