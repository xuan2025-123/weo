// 验证：把按键通过 mbFireKeyDownEvent/mbFireKeyUpEvent 转发给内核后，
// 网页能否收到方向键（用于 2048 这类需要键盘的游戏）
#include <windows.h>
#include <stdio.h>
#include <string>

#include "mb.h"

static mbWebView g_view = 0;
static HWND g_host = nullptr;

#define P(...) do { printf(__VA_ARGS__); fflush(stdout); } while (0)

// 低级键盘钩子：把按键转发给内核
static LRESULT CALLBACK LLKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION && g_view) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        if (wParam == WM_KEYDOWN) {
            mbFireKeyDownEvent(g_view, (unsigned int)k->vkCode, 0,
                               (BOOL)(k->flags & 1));
        } else if (wParam == WM_KEYUP) {
            mbFireKeyUpEvent(g_view, (unsigned int)k->vkCode, 0,
                             (BOOL)(k->flags & 1));
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        g_view = mbCreateWebWindow(MB_WINDOW_TYPE_CONTROL, hwnd, 0, 0, rc.right, rc.bottom);
        if (!g_view) return -1;
        mbSetAutoDrawToHwnd(g_view, TRUE);
        mbShowWindow(g_view, TRUE);
        mbLoadURL(g_view, (const utf8*)"file:///C:/Users/XUAN/AppData/Local/MiniGameSuite/app/games/2048.html");
        P("[step] loaded 2048\n");
        return 0;
    }
    case WM_TIMER:
        if (wp == 1) { KillTimer(hwnd, 1); DestroyWindow(hwnd); return 0; }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    (void)argc; (void)argv;

    mbSetMbMainDllPath(L"C:/tmp/mb.dll");
    mbInit(nullptr);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"MbKeyTest";
    RegisterClassExW(&wc);

    g_host = CreateWindowExW(0, L"MbKeyTest", L"按键转发测试", WS_OVERLAPPEDWINDOW,
                             100, 100, 1200, 820, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(g_host, 5);
    UpdateWindow(g_host);

    HHOOK hk = SetWindowsHookExW(WH_KEYBOARD_LL, LLKeyboardProc, GetModuleHandleW(nullptr), 0);
    P("[step] hook installed: %p\n", (void*)hk);

    SetTimer(g_host, 1, 20000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (hk) UnhookWindowsHookEx(hk);
    return 0;
}
