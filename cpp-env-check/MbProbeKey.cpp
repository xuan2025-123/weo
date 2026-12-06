// JS 探针：确定键盘事件是否真正到达页面
// 做法：加载一个内联 data URL 页面，页面内注册 keydown 计数器并显示在标题里
#include <windows.h>
#include <stdio.h>
#include <string>

#include "mb.h"

static mbWebView g_view = 0;
static HWND g_host = nullptr;
static int g_keyCount = 0;

#define P(...) do { printf(__VA_ARGS__); fflush(stdout); } while (0)

static void MB_CALL_TYPE OnTitleChanged(mbWebView w, void* param, const utf8* title)
{
    P("[title] %s\n", title ? (const char*)title : "(null)");
}

static void MB_CALL_TYPE OnLoadingFinish(mbWebView w, void* param, mbWebFrameHandle frameId,
                                        const utf8* url, mbLoadingResult result,
                                        const utf8* failedReason)
{
    P("[load] result=%d\n", (int)result);
}

// 转发按键
static LRESULT CALLBACK LLKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION && g_view) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        if (wParam == WM_KEYDOWN) {
            mbFireKeyDownEvent(g_view, (unsigned int)k->vkCode, 0, (BOOL)(k->flags & 1));
        } else if (wParam == WM_KEYUP) {
            mbFireKeyUpEvent(g_view, (unsigned int)k->vkCode, 0, (BOOL)(k->flags & 1));
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

// 另一种方案：直接向内核子窗口发送 WM_KEYDOWN 消息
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
        mbOnTitleChanged(g_view, OnTitleChanged, nullptr);
        mbOnLoadingFinish(g_view, OnLoadingFinish, nullptr);

        // 探针页面：统计 keydown
        const char* html =
            "<!doctype html><html><head><meta charset='utf-8'><title>probe0</title></head>"
            "<body style='font:40px sans-serif;background:#111;color:#0f0'>0</body>"
            "<script>"
            "var n=0;document.addEventListener('keydown',function(e){n++;"
            "document.body.textContent='K'+n+':'+e.key;"
            "document.title='K'+n+':'+e.key;});"
            "</script></body></html>";
        mbLoadURL(g_view, (const utf8*)("data:text/html;charset=utf-8," + std::string(html)).c_str());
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
    wc.lpszClassName = L"MbProbeKey";
    RegisterClassExW(&wc);

    g_host = CreateWindowExW(0, L"MbProbeKey", L"键盘探针", WS_OVERLAPPEDWINDOW,
                             100, 100, 900, 600, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(g_host, 5);
    UpdateWindow(g_host);

    HHOOK hk = SetWindowsHookExW(WH_KEYBOARD_LL, LLKeyboardProc, GetModuleHandleW(nullptr), 0);
    P("[step] hook=%p  (按键将被转发到内核)\n", (void*)hk);

    SetTimer(g_host, 1, 15000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (hk) UnhookWindowsHookEx(hk);
    P("[done] g_keyCount=%d\n", g_keyCount);
    return 0;
}
