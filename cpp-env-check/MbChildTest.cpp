// 架构验证：单一顶层窗口（外壳 + 原生菜单）+ MiniBlink 作为子控件填充客户区
// 目标：消除"两个重叠顶层窗口、内核窗口被遮挡"的缺陷
#include <windows.h>
#include <stdio.h>
#include <string>
#include <thread>
#include <chrono>

#include "mb.h"

static mbWebView g_view = 0;
static HWND g_host = nullptr;

#define P(...) do { printf(__VA_ARGS__); fflush(stdout); } while (0)

static void BuildMenu(HWND hwnd)
{
    HMENU menu = CreateMenu();
    HMENU mMenu = CreatePopupMenu();
    AppendMenuW(mMenu, MF_STRING, 1001, L"返回游戏列表\tAlt+Home");
    AppendMenuW(mMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(mMenu, MF_STRING, 1002, L"重新加载\tCtrl+R");
    AppendMenuW(mMenu, MF_STRING, 1003, L"全屏切换\tF11");
    AppendMenuW(mMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(mMenu, MF_STRING, 1004, L"退出\tCtrl+Q");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)mMenu, L"菜单");
    HMENU mHelp = CreatePopupMenu();
    AppendMenuW(mHelp, MF_STRING, 2001, L"关于");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)mHelp, L"帮助");
    SetMenu(hwnd, menu);
}

static void MB_CALL_TYPE OnTitleChanged(mbWebView w, void* param, const utf8* title)
{
    P("[dom] TITLE: %s\n", title ? (const char*)title : "(null)");
}

static void MB_CALL_TYPE OnLoadingFinish(mbWebView w, void* param, mbWebFrameHandle frameId,
                                        const utf8* url, mbLoadingResult result,
                                        const utf8* failedReason)
{
    P("[dom] loading finish result=%d\n", (int)result);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        BuildMenu(hwnd);
        RECT rc;
        GetClientRect(hwnd, &rc);
        P("[step] create CONTROL webview, client=%ldx%ld\n", rc.right, rc.bottom);
        g_view = mbCreateWebWindow(MB_WINDOW_TYPE_CONTROL, hwnd, 0, 0, rc.right, rc.bottom);
        P("[step] webview=%p\n", (void*)g_view);
        if (!g_view) return -1;
        mbSetAutoDrawToHwnd(g_view, TRUE);
        mbShowWindow(g_view, TRUE);
        mbOnTitleChanged(g_view, OnTitleChanged, nullptr);
        mbOnLoadingFinish(g_view, OnLoadingFinish, nullptr);
        mbLoadURL(g_view, (const utf8*)"file:///C:/Users/XUAN/AppData/Local/MiniGameSuite/app/index.html");
        return 0;
    }
    case WM_TIMER:
        if (wp == 1) { KillTimer(hwnd, 1); DestroyWindow(hwnd); return 0; }
        break;
    case WM_SIZE:
        if (g_view) {
            RECT rc;
            GetClientRect(hwnd, &rc);
            mbResize(g_view, rc.right, rc.bottom);
        }
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == 1001) {
            mbLoadURL(g_view, (const utf8*)"file:///C:/Users/XUAN/AppData/Local/MiniGameSuite/app/index.html");
            return 0;
        }
        if (LOWORD(wp) == 1002) { mbReload(g_view); return 0; }
        if (LOWORD(wp) == 1004) { DestroyWindow(hwnd); return 0; }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// 枚举子窗口，确认内核确实创建了子 HWND
static void DumpChildren(HWND parent)
{
    EnumChildWindows(parent, [](HWND h, LPARAM lp) -> BOOL {
        wchar_t cn[256], tw[256];
        GetClassNameW(h, cn, 256);
        GetWindowTextW(h, tw, 256);
        RECT r; GetWindowRect(h, &r);
        P("  child hwnd=%p class=%ls title=%ls rect=(%ld,%ld,%ld,%ld) size=%ldx%ld visible=%d\n",
          (void*)h, cn, tw, (long)r.left, (long)r.top, (long)r.right, (long)r.bottom,
          (long)(r.right - r.left), (long)(r.bottom - r.top), (int)IsWindowVisible(h));
        return TRUE;
    }, 0);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    (void)argc; (void)argv;

    mbSetMbMainDllPath(L"C:/tmp/mb.dll");
    mbInit(nullptr);
    P("[step] mbInit ok\n");

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"MbShellTest";
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    RegisterClassExW(&wc);

    g_host = CreateWindowExW(0, L"MbShellTest", L"小游戏合集", WS_OVERLAPPEDWINDOW,
                             120, 120, 1200, 800, nullptr, nullptr, wc.hInstance, nullptr);
    P("[step] host=%p\n", (void*)g_host);
    ShowWindow(g_host, 5);
    UpdateWindow(g_host);

    std::thread worker([&]() {
        std::this_thread::sleep_for(std::chrono::seconds(9));
        P("[step] --- child window dump ---\n");
        DumpChildren(g_host);
        P("[step] --- end ---\n");
        PostMessageW(g_host, WM_TIMER, 1, 0);
    });
    worker.detach();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    P("[step] loop ended\n");
    return 0;
}
