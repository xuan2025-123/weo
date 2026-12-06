// 键盘输入方案对比测试：验证哪种方式能让网页收到 keydown
// 方案 A: mbSetFocus + SetFocus(child)
// 方案 B: mbFireWindowsMessage(WM_KEYDOWN -> child)
// 方案 C: 直接 SendMessage 到内核子窗口
// 方案 D: 低级钩子 + mbFireKeyDownEvent
#include <windows.h>
#include <stdio.h>
#include <string>

#include "mb.h"

static mbWebView g_view = 0;
static HWND g_host = nullptr;
static HWND g_child = nullptr;
static int g_mode = 0;

#define P(...) do { printf(__VA_ARGS__); fflush(stdout); } while (0)

static void MB_CALL_TYPE OnTitleChanged(mbWebView w, void* param, const utf8* title)
{
    P("[title] %s\n", title ? (const char*)title : "(null)");
}

static LRESULT CALLBACK LLKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION && g_view && g_mode == 11) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        if (wParam == WM_KEYDOWN) {
            unsigned int flags = 0;
            if (k->flags & 0x10) flags |= MB_EXTENDED;
            mbFireKeyDownEvent(g_view, (unsigned int)k->vkCode, flags, (BOOL)(k->flags & 1));
            // 直接用 vk 对应的小写字符作为 charCode
            unsigned int ch = k->vkCode;
            if (ch >= 'A' && ch <= 'Z') ch += 32;
            mbFireKeyPressEvent(g_view, ch, flags, (BOOL)(k->flags & 1));
        } else if (wParam == WM_KEYUP) {
            unsigned int flags = 0;
            if (k->flags & 0x10) flags |= MB_EXTENDED;
            mbFireKeyUpEvent(g_view, (unsigned int)k->vkCode, flags, (BOOL)(k->flags & 1));
        }
        return 1;
    }
    if (nCode == HC_ACTION && g_view && g_mode == 10) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
            unsigned int flags = 0;
            if (k->flags & 0x10) flags |= MB_EXTENDED;      // 扩展键（方向键/Home/End/PgUp...）
            mbFireKeyDownEvent(g_view, (unsigned int)k->vkCode, flags, (BOOL)(k->flags & 1));
            unsigned int ch = MapVirtualKeyW(k->vkCode, MAPVK_VK_TO_CHAR);
            if (ch) mbFireKeyPressEvent(g_view, ch, flags, (BOOL)(k->flags & 1));
        } else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
            unsigned int flags = 0;
            if (k->flags & 0x10) flags |= MB_EXTENDED;
            mbFireKeyUpEvent(g_view, (unsigned int)k->vkCode, flags, (BOOL)(k->flags & 1));
        }
        return 1;
    }
    if (nCode == HC_ACTION && g_view && g_mode == 9 && g_child) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        if (wParam == WM_KEYDOWN) {
            UINT vk = k->vkCode;
            UINT sc = k->scanCode & 0xFF;
            LPARAM lp = 1 | ((LPARAM)sc << 16);
            if (k->flags & 0x10) lp |= (1L << 24);
            // 方向键的 DOM key 名，Blink 内部用它
            const char* arrow = nullptr;
            switch (vk) {
                case 0x26: arrow = "ArrowUp"; break;
                case 0x27: arrow = "ArrowRight"; break;
                case 0x28: arrow = "ArrowDown"; break;
                case 0x25: arrow = "ArrowLeft"; break;
            }
            if (arrow) {
                // 尝试用 WM_CHAR 传 DOM key（Unicode 码点）
                SendMessageW(g_child, WM_KEYDOWN, vk, lp);
                SendMessageW(g_child, WM_CHAR, (WPARAM)0xFFFF0000 | 'A', lp);
            }
        }
        return 1;
    }
    if (nCode == HC_ACTION && g_view && g_mode == 8 && g_child) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        if (wParam == WM_KEYDOWN) {
            // 完整还原 Win32 按键消息：scan code + extended flag + 之前键状态
            UINT vk = k->vkCode;
            UINT sc = k->scanCode & 0xFF;
            LPARAM lp = 1 | ((LPARAM)sc << 16);
            if (k->flags & 0x10) lp |= (1L << 24);   // extended (方向键/Home/End 是扩展键)
            if (k->flags & 0x01) lp |= (1L << 30);   // previous key state
            if (k->flags & 0x02) lp |= (1L << 31);   // transition state
            PostMessageW(g_child, WM_KEYDOWN, vk, lp);
            // 字符消息：TranslateMessage 的结果
            UINT ch = MapVirtualKeyW(vk, MAPVK_VK_TO_CHAR);
            if (ch) PostMessageW(g_child, WM_CHAR, ch, lp);
        }
        return 1;
    }
    if (nCode == HC_ACTION && g_view && g_mode == 6) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        if (wParam == WM_KEYDOWN) {
            mbFireKeyDownEvent(g_view, (unsigned int)k->vkCode, 0, (BOOL)(k->flags & 1));
            // 方向键等特殊键没有可见字符，用 keyCode 传
            unsigned int ch = MapVirtualKeyW(k->vkCode, MAPVK_VK_TO_CHAR);
            if (ch) mbFireKeyPressEvent(g_view, ch, 0, (BOOL)(k->flags & 1));
        } else if (wParam == WM_KEYUP) {
            mbFireKeyUpEvent(g_view, (unsigned int)k->vkCode, 0, (BOOL)(k->flags & 1));
        }
        return 1;
    }
    if (nCode == HC_ACTION && g_view && g_mode == 5 && g_child) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
            // 用真实的扫描码与扩展键标志构造标准 Win32 按键消息
            LPARAM lp = 1 | ((LPARAM)(k->scanCode & 0xFF) << 16);
            if (k->flags & 0x10) lp |= (1L << 24);      // extended
            if (wParam == WM_SYSKEYDOWN) lp |= (1L << 29);
            PostMessageW(g_child, WM_KEYDOWN, k->vkCode, lp);
        } else if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
            LPARAM lp = 1 | ((LPARAM)(k->scanCode & 0xFF) << 16) | (1L << 30) | (1L << 31);
            if (k->flags & 0x10) lp |= (1L << 24);
            if (wParam == WM_SYSKEYUP) lp |= (1L << 29);
            PostMessageW(g_child, WM_KEYUP, k->vkCode, lp);
        }
        return 1;   // 拦截，不重复投递
    }
    if (nCode == HC_ACTION && g_view && g_mode == 4) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        if (wParam == WM_KEYDOWN)
            mbFireKeyDownEvent(g_view, (unsigned int)k->vkCode, 0, (BOOL)(k->flags & 1));
        else if (wParam == WM_KEYUP)
            mbFireKeyUpEvent(g_view, (unsigned int)k->vkCode, 0, (BOOL)(k->flags & 1));
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        if (g_mode == 7) {
            // 原架构：内核自建顶层窗口
            g_view = mbCreateWebCustomWindow(nullptr, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                             0, 60, 60, 1000, 700);
            if (!g_view) return -1;
            mbShowWindow(g_view, TRUE);
            mbOnTitleChanged(g_view, OnTitleChanged, nullptr);
            g_child = mbGetHostHWND(g_view);
            P("[step] CUSTOM window child=%p\n", (void*)g_child);
            mbLoadURL(g_view, (const utf8*)"file:///C:/tmp/kbprobe.html");
            return 0;
        }
        RECT rc;
        GetClientRect(hwnd, &rc);
        g_view = mbCreateWebWindow(MB_WINDOW_TYPE_CONTROL, hwnd, 0, 0, rc.right, rc.bottom);
        if (!g_view) return -1;
        mbSetAutoDrawToHwnd(g_view, TRUE);
        mbShowWindow(g_view, TRUE);
        mbOnTitleChanged(g_view, OnTitleChanged, nullptr);
        g_child = mbGetHostHWND(g_view);
        P("[step] child hwnd=%p\n", (void*)g_child);

        mbLoadURL(g_view, (const utf8*)"file:///C:/tmp/kbprobe.html");

        return 0;
    }
    case WM_TIMER: {
        if (wp == 1) {
            KillTimer(hwnd, 1);
            // 按当前模式准备
            P("[test] 模式 %d 发送按键\n", g_mode);
            if (g_mode == 1) {
                SetFocus(g_child);
                mbSetFocus(g_view);
                P("[test] 已 SetFocus(child) + mbSetFocus\n");
            } else if (g_mode == 2) {
                LRESULT r = 0;
                mbFireWindowsMessage(g_view, g_child, WM_KEYDOWN, 0x41, 0, &r);
                mbFireWindowsMessage(g_view, g_child, WM_KEYUP, 0x41, 0, &r);
            } else if (g_mode == 3) {
                // 构造带正确扫描码的按键消息
                BYTE sc = 0x1E;   // 'A' 的扫描码
                LPARAM lp = 1 | ((LPARAM)sc << 16);
                SendMessageW(g_child, WM_KEYDOWN, 0x41, lp);
                SendMessageW(g_child, WM_KEYUP, 0x41, lp | (1L << 30) | (1L << 31));
            } else if (g_mode == 4) {
                // 钩子模式：这里不发，等外部模拟
            }
            SetTimer(hwnd, 2, 6000, nullptr);
            return 0;
        }
        if (wp == 2) {
            KillTimer(hwnd, 2);
            P("[test] 模式 %d 结果见上方 title\n", g_mode);
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        break;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    g_mode = (argc > 1) ? atoi(argv[1]) : 1;

    mbSetMbMainDllPath(L"C:/tmp/mb.dll");
    mbInit(nullptr);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"MbKeyMode";
    RegisterClassExW(&wc);

    g_host = CreateWindowExW(0, L"MbKeyMode", L"键盘方案测试", WS_OVERLAPPEDWINDOW,
                             100, 100, 900, 600, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(g_host, 5);
    UpdateWindow(g_host);

    HHOOK hk = SetWindowsHookExW(WH_KEYBOARD_LL, LLKeyboardProc, GetModuleHandleW(nullptr), 0);
    SetTimer(g_host, 1, 2000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (hk) UnhookWindowsHookEx(hk);
    return 0;
}
