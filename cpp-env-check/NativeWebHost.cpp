/*
 * 小游戏合集 / 生辰钟 / 闹钟 —— 统一原生外壳 (C++ Win32 + WebView2)
 *
 * 特性：
 *  - 原生 Win32 窗口 + 原生菜单，不依赖系统浏览器
 *  - 优先加载随程序打包的固定版 WebView2 运行时（browserExecutableFolder），
 *    完全不依赖系统安装的 Edge / WebView2 Runtime
 *  - 找不到打包内核时回退到系统运行时
 */

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <string>
#include <vector>

#include <WebView2.h>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "oleaut32.lib")

static const wchar_t *kTitle = L"小游戏合集";
static const wchar_t *kStartFile = L"app\\index.html";
static int kWidth = 1200;
static int kHeight = 800;
static bool kHasMenu = true;
static std::wstring g_appDir;

static HRESULT CreateController(HRESULT hres, ICoreWebView2Environment *env);

static ICoreWebView2Environment *g_env = nullptr;
static ICoreWebView2Controller *g_ctrl = nullptr;
static ICoreWebView2 *g_webview = nullptr;
static HWND g_hwnd = nullptr;
static bool g_isFullScreen = false;
static WINDOWPLACEMENT g_prevPlacement = { sizeof(WINDOWPLACEMENT) };

// ---------- 工具 ----------
static std::wstring ExeDir()
{
    wchar_t buf[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p(buf);
    size_t pos = p.find_last_of(L"\\");
    return (pos == std::wstring::npos) ? L"." : p.substr(0, pos);
}

static std::wstring JoinPath(const std::wstring &a, const std::wstring &b)
{
    if (a.empty()) return b;
    if (b.empty()) return a;
    std::wstring r = a;
    if (r.back() != L'\\') r += L'\\';
    r += b;
    return r;
}

static bool FileExists(const std::wstring &p)
{
    return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static std::wstring ToFileUrl(const std::wstring &path)
{
    std::wstring s = path;
    for (auto &c : s)
        if (c == L'\\') c = L'/';
    if (s.size() < 2 || s[1] != L':') {
        return L"file:///" + s;
    }
    return L"file:///" + s;
}

static void ResizeChild()
{
    if (!g_ctrl) return;
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    g_ctrl->put_Bounds(rc);
}

// ---------- WebView2 初始化 ----------
static void ShowFatal(const std::wstring &msg)
{
    MessageBoxW(g_hwnd, msg.c_str(), kTitle, MB_OK | MB_ICONERROR);
    PostQuitMessage(0);
}

static void NavigateTo(const std::wstring &relPath)
{
    if (!g_webview) return;
    std::wstring full = JoinPath(g_appDir, relPath);
    g_webview->Navigate(ToFileUrl(full).c_str());
}

// COM 回调：环境创建完成
class EnvHandler : public ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override
    {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler) {
            *ppv = static_cast<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG r = --ref_; if (r == 0) delete this; return r; }
    virtual ~EnvHandler() {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hres, ICoreWebView2Environment *env) override
    {
        return CreateController(hres, env);
    }
private:
    ULONG ref_ = 1;
};

// COM 回调：控制器创建完成
class CtrlHandler : public ICoreWebView2CreateCoreWebView2ControllerCompletedHandler
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override
    {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler) {
            *ppv = static_cast<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG r = --ref_; if (r == 0) delete this; return r; }
    virtual ~CtrlHandler() {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hres, ICoreWebView2Controller *ctrl) override
    {
        if (FAILED(hres) || !ctrl) {
            ShowFatal(L"WebView2 控制器创建失败。");
            return hres;
        }
        g_ctrl = ctrl;
        HRESULT hr = g_ctrl->get_CoreWebView2(&g_webview);
        if (FAILED(hr) || !g_webview) {
            ShowFatal(L"WebView2 核心获取失败。");
            return hr;
        }
        ICoreWebView2Settings *settings = nullptr;
        if (SUCCEEDED(g_webview->get_Settings(&settings)) && settings) {
            settings->put_AreDefaultContextMenusEnabled(FALSE);
            settings->put_AreDevToolsEnabled(FALSE);
            settings->put_IsZoomControlEnabled(TRUE);
            settings->Release();
        }
        ResizeChild();
        NavigateTo(kStartFile);
        return S_OK;
    }
private:
    ULONG ref_ = 1;
};

// 菜单：返回主页 / 重新加载 / 全屏 / 退出
static void BuildMenu()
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

    SetMenu(g_hwnd, menu);
}

static void ToggleFullScreen()
{
    if (g_isFullScreen) {
        SetWindowPlacement(g_hwnd, &g_prevPlacement);
        SetWindowLongPtrW(g_hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW);
        ShowWindow(g_hwnd, SW_SHOWNORMAL);
        g_isFullScreen = false;
    } else {
        MONITORINFO mi = { sizeof(MONITORINFO) };
        GetWindowPlacement(g_hwnd, &g_prevPlacement);
        if (GetMonitorInfoW(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongPtrW(g_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
            SetWindowPos(g_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
        g_isFullScreen = true;
    }
    ResizeChild();
}

static void ShowAbout()
{
    std::wstring msg = L"小游戏合集\n\n27 款经典网页小游戏\n完全离线运行，无需联网\n\n"
                       L"双击游戏卡片即可开始游戏\n按 Alt+Home 返回游戏列表\n\n"
                       L"原生外壳：Win32 + 内嵌 WebView2 运行时";
    MessageBoxW(g_hwnd, msg.c_str(), L"关于", MB_OK | MB_ICONINFORMATION);
}

// 异步创建控制器
static HRESULT CreateController(HRESULT hres, ICoreWebView2Environment *env)
{
    if (FAILED(hres) || !env) {
        ShowFatal(L"WebView2 环境创建失败。\n请确认程序目录下的 WebView2 内核完整。");
        return E_FAIL;
    }
    g_env = env;
    HRESULT hr = env->CreateCoreWebView2Controller(g_hwnd, new CtrlHandler());
    if (FAILED(hr)) {
        ShowFatal(L"WebView2 控制器创建失败。");
        return hr;
    }
    return S_OK;
}

// ---------- 窗口过程 ----------
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        BuildMenu();
        return 0;
    case WM_SIZE:
        ResizeChild();
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lp;
        mmi->ptMinTrackSize.x = 800;
        mmi->ptMinTrackSize.y = 600;
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_F11) { ToggleFullScreen(); return 0; }
        if (wp == VK_HOME && (GetKeyState(VK_MENU) & 0x8000)) { NavigateTo(kStartFile); return 0; }
        break;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 1001) { NavigateTo(kStartFile); return 0; }
        if (id == 1002) { if (g_webview) g_webview->Reload(); return 0; }
        if (id == 1003) { ToggleFullScreen(); return 0; }
        if (id == 1004) { DestroyWindow(hwnd); return 0; }
        if (id == 2001) { ShowAbout(); return 0; }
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

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow)
{
    g_appDir = ExeDir();

    // 解析命令行： --title=xxx --file=path --w=1200 --h=800 --no-menu
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a.rfind(L"--title=", 0) == 0) kTitle = argv[i] + 8;
        else if (a.rfind(L"--file=", 0) == 0) kStartFile = argv[i] + 7;
        else if (a.rfind(L"--w=", 0) == 0) kWidth = _wtoi(argv[i] + 4);
        else if (a.rfind(L"--h=", 0) == 0) kHeight = _wtoi(argv[i] + 4);
        else if (a == L"--no-menu") kHasMenu = false;
    }
    if (argv) LocalFree(argv);

    HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(hrCo)) return 1;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"NativeWebHost";
    RegisterClassExW(&wc);

    g_hwnd = CreateWindowExW(0, L"NativeWebHost", kTitle,
                             WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                             kWidth, kHeight, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) { CoUninitialize(); return 1; }

    // 优先使用打包在程序目录下的固定版内核，实现完全独立运行
    std::wstring fixed = JoinPath(g_appDir, L"WebView2");
    std::wstring userData = JoinPath(g_appDir, L"UserData");
    bool haveFixed = FileExists(JoinPath(fixed, L"msedgewebview2.exe"));
    const wchar_t *fixedDir = haveFixed ? fixed.c_str() : nullptr;

    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(fixedDir, userData.c_str(),
                                                  nullptr, new EnvHandler());
    if (FAILED(hr)) {
        ShowFatal(L"WebView2 初始化失败，程序无法启动。");
        CoUninitialize();
        return 1;
    }

    ShowWindow(g_hwnd, nCmdShow);
    UpdateWindow(g_hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_webview) g_webview->Release();
    if (g_ctrl) g_ctrl->Release();
    if (g_env) g_env->Release();
    CoUninitialize();
    return (int)msg.wParam;
}
