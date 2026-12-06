// 验证 mbRunJS 可用性 + 键盘补丁方案
// 若内核 e.key 为空，则在页面加载后注入 JS：把 e.code 映射为 e.key
#include <windows.h>
#include <stdio.h>
#include <string>

#include "mb.h"

static mbWebView g_view = 0;
static HWND g_host = nullptr;

#define P(...) do { printf(__VA_ARGS__); fflush(stdout); } while (0)

// 键盘转发钩子
static HWND g_child = nullptr;

static LRESULT CALLBACK LLKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION && g_view) {
        KBDLLHOOKSTRUCT* k = (KBDLLHOOKSTRUCT*)lParam;
        unsigned int flags = (k->flags & 0x10) ? MB_EXTENDED : 0;
        if (wParam == WM_KEYDOWN) {
            // 优先走 Win32 消息路径：内核窗口过程能正确处理扩展键
            mbFireKeyDownEvent(g_view, (unsigned int)k->vkCode, flags, (BOOL)(k->flags & 1));
            unsigned int ch = k->vkCode;
            if (ch >= 'A' && ch <= 'Z') ch += 32;
            // 扩展键（方向键/Home/End/PgUp/PgDn/Insert/Delete）需要 DOM 键名
            static const struct { unsigned int vk; const char* name; } ext[] = {
                {0x26,"ArrowUp"},{0x27,"ArrowRight"},{0x28,"ArrowDown"},{0x25,"ArrowLeft"},
                {0x24,"Home"},{0x23,"End"},{0x21,"PageUp"},{0x22,"PageDown"},
                {0x2D,"Insert"},{0x2E,"Delete"},{0x20,"Space"},{0x0D,"Enter"},{0x1B,"Escape"},
                {0, nullptr}
            };
            for (int i = 0; ext[i].name; i++) {
                if (ext[i].vk == k->vkCode) {
                    // charCode 传 DOM 键名的完整 UTF-8 字符串首地址？
                    // 文档说 charCode 是 WM_CHAR 参数（单字符），这里传键名首字节做实验
                    ch = (unsigned int)(unsigned char)ext[i].name[0];
                    break;
                }
            }
            mbFireKeyPressEvent(g_view, ch, flags, (BOOL)(k->flags & 1));
        } else if (wParam == WM_KEYUP) {
            mbFireKeyUpEvent(g_view, (unsigned int)k->vkCode, flags, (BOOL)(k->flags & 1));
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

static void MB_CALL_TYPE OnTitleChanged(mbWebView w, void* param, const utf8* title)
{
    P("[title] %s\n", title ? (const char*)title : "(null)");
}

static void MB_CALL_TYPE OnJsCallback(mbWebView w, void* param, mbJsExecState es, mbJsValue v)
{
    P("[js] 执行完成\n");
}

static void MB_CALL_TYPE OnLoadingFinish(mbWebView w, void* param, mbWebFrameHandle frameId,
                                        const utf8* url, mbLoadingResult result,
                                        const utf8* failedReason)
{
    P("[load] result=%d\n", (int)result);
    // 注入键盘补丁：把 e.code 映射为 e.key
    const char* patch =
        "window.__kbFix=1;"
        "(function(){"
        "var m={'ArrowUp':'ArrowUp','ArrowDown':'ArrowDown','ArrowLeft':'ArrowLeft',"
        "'ArrowRight':'ArrowRight','Space':' ','Enter':'Enter','Escape':'Escape',"
        "'KeyW':'w','KeyA':'a','KeyS':'s','KeyD':'d','KeyP':'p','KeyR':'r','KeyM':'m'};"
        "document.addEventListener('keydown',function(e){"
        "  if(e.key) return;"
        "  var kc=e.keyCode||e.which||0;"
        "  var m2={37:'ArrowLeft',38:'ArrowUp',39:'ArrowRight',40:'ArrowDown',"
        "        32:' ',13:'Enter',27:'Escape',35:'End',36:'Home',33:'PageUp',34:'PageDown',"
        "        8:'Backspace',9:'Tab',46:'Delete',16:'Shift',17:'Control',18:'Alt'};"
        "  var k=m2[kc];"
        "  if(k){ try{ e.key=k; }catch(_){} try{ Object.defineProperty(e,'key',{value:k,configurable:true}); }catch(_){} }"
        "  window.__lastFix=(k||('kc'+kc));"
        "},true);"
        "})();"
        "document.title='patched';";
    mbRunJs(w, frameId, (const utf8*)patch, FALSE, OnJsCallback, nullptr, 0);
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
        mbOnTitleChanged(g_view, OnTitleChanged, nullptr);
        mbOnLoadingFinish(g_view, OnLoadingFinish, nullptr);
        g_child = mbGetHostHWND(g_view);
        P("[step] child=%p\n", (void*)g_child);
        mbLoadURL(g_view, (const utf8*)"file:///C:/tmp/kbprobe.html");
        return 0;
    }
    case WM_TIMER:
        if (wp == 1) { KillTimer(hwnd, 1); DestroyWindow(hwnd); return 0; }
        if (wp == 2) {
            KillTimer(hwnd, 2);
            const char* check = "document.title='FIX:'+(window.__kbFix?'Y':'N')"
                               "+':LAST:'+(window.__lastFix||'none');";
            mbRunJs(g_view, 0, (const utf8*)check, FALSE, OnJsCallback, nullptr, 0);
            SetTimer(hwnd, 3, 3000, nullptr);
            return 0;
        }
        if (wp == 3) { KillTimer(hwnd, 3); DestroyWindow(hwnd); return 0; }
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
    wc.lpszClassName = L"MbJsTest";
    RegisterClassExW(&wc);

    g_host = CreateWindowExW(0, L"MbJsTest", L"JS 注入测试", WS_OVERLAPPEDWINDOW,
                             100, 100, 900, 600, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(g_host, 5);
    UpdateWindow(g_host);
    HHOOK hk = SetWindowsHookExW(WH_KEYBOARD_LL, LLKeyboardProc, GetModuleHandleW(nullptr), 0);
    P("[step] hook=%p\n", (void*)hk);
    SetTimer(g_host, 2, 2500, nullptr);
    SetTimer(g_host, 1, 15000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
