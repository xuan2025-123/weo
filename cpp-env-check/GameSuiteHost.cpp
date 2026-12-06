/*
 * 小游戏合集 —— 原生 C++ Win32 外壳 + WebView2 内核
 *
 * 设计目标：
 *   1. 不依赖系统浏览器：网页内容由内嵌 WebView2 渲染引擎承载
 *   2. 零外部运行环境：全部网页资源以 PE 资源形式嵌入本 EXE，启动时释放
 *   3. Win10 / Win11 原生运行：纯 Win32 API，无 VC++ Redistributable 依赖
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
#include <cstdarg>
#include <cstring>

#include <WebView2.h>

static const wchar_t *kTitle = L"小游戏合集";
static std::wstring g_appDir;        // 网页释放目录
static std::wstring g_dataDir;       // 用户数据目录
static std::wstring g_startFile;     // 起始页面（相对 appDir）

static ICoreWebView2Environment *g_env = nullptr;
static ICoreWebView2Controller *g_ctrl = nullptr;
static ICoreWebView2 *g_webview = nullptr;
static HWND g_hwnd = nullptr;
static ICoreWebView2NavigationCompletedEventHandler *g_navHandler = nullptr;
static bool g_isFullScreen = false;
static WINDOWPLACEMENT g_prevPlacement = { sizeof(WINDOWPLACEMENT) };

/* ==================== 工具函数 ==================== */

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
    // 资源表中的相对路径使用 '/'，统一转换为 Windows 的 '\\'
    std::wstring nb = b;
    for (auto &c : nb) if (c == L'/') c = L'\\';
    r += nb;
    return r;
}

static bool FileExists(const std::wstring &p)
{
    return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static bool DirExists(const std::wstring &p)
{
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static std::wstring ToFileUrl(const std::wstring &path)
{
    std::wstring s = path;
    for (auto &c : s)
        if (c == L'\\') c = L'/';
    if (s.size() < 2 || s[1] != L':')
        return L"file:///" + s;
    return L"file:///" + s;
}

static bool MakeDirs(const std::wstring &path)
{
    if (path.empty()) return false;
    if (DirExists(path)) return true;
    std::wstring cur;
    size_t i = 0;
    if (path.size() >= 2 && path[1] == L':') {
        cur = path.substr(0, 3);   // "C:////"
        i = 3;
    }
    while (i < path.size()) {
        size_t j = path.find(L'\\', i);
        if (j == std::wstring::npos) j = path.size();
        cur = path.substr(0, j);
        if (!cur.empty() && !DirExists(cur)) {
            if (!CreateDirectoryW(cur.c_str(), nullptr)) {
                if (!DirExists(cur)) return false;
            }
        }
        if (j >= path.size()) break;
        i = j + 1;
    }
    return DirExists(path);
}

/* ==================== 资源释放 ==================== */

#include "ResMap.h"

static void GshLog(const wchar_t *fmt, ...)
{
    wchar_t buf[800];
    va_list ap; va_start(ap, fmt);
    vswprintf(buf, 800, fmt, ap); va_end(ap);
    HANDLE f = CreateFileW(L"C:////Users////XUAN////AppData////Local////Temp////gsh_log.txt",
        FILE_APPEND_DATA, FILE_SHARE_READ|FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD w = 0; WriteFile(f, buf, (DWORD)wcslen(buf)*sizeof(wchar_t), &w, nullptr); CloseHandle(f);
    }
}

static void GshLogA(const char *fmt, ...)
{
    char buf[1200];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    HANDLE f = CreateFileW(L"C:////Users////XUAN////AppData////Local////Temp////gsh_log.txt",
        FILE_APPEND_DATA, FILE_SHARE_READ|FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) { DWORD w=0; WriteFile(f, buf, (DWORD)strlen(buf), &w, nullptr); CloseHandle(f); }
}

// 把宽字符串转成 UTF-8 便于 ASCII 日志
static std::string W2A8(const std::wstring &s)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return std::string();
    std::string r(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, &r[0], n, nullptr, nullptr);
    r.resize(n - 1);
    return r;
}

static bool ExtractResource(HMODULE hMod, int id, const std::wstring &destPath)
{
    GshLog(L"[GSH]   find id=%d\n", id);
    HRSRC h = FindResourceW(hMod, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!h) { GshLog(L"[GSH]   -> FindResource FAILED id=%d err=%lu\n", id, GetLastError()); return false; }
    HGLOBAL hGlobal = LoadResource(hMod, h);
    if (!hGlobal) { GshLog(L"[GSH]   -> LoadResource FAILED id=%d\n", id); return false; }
    DWORD sz = SizeofResource(hMod, h);
    const void *data = LockResource(hGlobal);
    if (!data || sz == 0) { GshLog(L"[GSH]   -> LockResource FAILED id=%d sz=%lu\n", id, sz); return false; }

    std::wstring dir = destPath;
    size_t pos = dir.find_last_of(L"\\");
    if (pos != std::wstring::npos) {
        std::wstring parent = dir.substr(0, pos);
        if (!MakeDirs(parent)) { GshLog(L"[GSH]   -> MakeDirs FAILED\n"); return false; }
    }
    HANDLE hf = CreateFileW(destPath.c_str(), GENERIC_WRITE, 0, nullptr,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf == INVALID_HANDLE_VALUE) { DWORD er=GetLastError(); GshLog(L"[GSH]   -> CreateFile FAILED err=%lu path=[%s] parentExists=%d\n", er, destPath.c_str(), DirExists(dir.substr(0,dir.find_last_of(L"\\")))); return false; }
    DWORD written = 0;
    BOOL ok = WriteFile(hf, data, sz, &written, nullptr);
    if (!ok) { GshLog(L"[GSH]   -> WriteFile FAILED err=%lu\n", GetLastError()); CloseHandle(hf); return false; }
    CloseHandle(hf);
    GshLog(L"[GSH]   -> wrote %lu bytes id=%d\n", written, id);
    return written == sz;
}

// 把内嵌网页资源释放到磁盘目录
static bool ExtractAllResources(HMODULE hMod, const std::wstring &targetDir)
{
    GshLog(L"[GSH] ExtractAllResources hMod=%p target=%s\n", (void*)hMod, targetDir.c_str());
    if (!MakeDirs(targetDir)) { GshLog(L"[GSH] MakeDirs failed\n"); return false; }
    GshLog(L"[GSH] MakeDirs ok\n");
    for (const auto &e : kResMap) {
        std::wstring dest = JoinPath(targetDir, e.rel);
        bool okx = ExtractResource(hMod, e.id, dest);
        GshLog(L"[GSH] id=%d %s -> %s\n", e.id, e.rel, okx ? L"OK" : L"FAIL");
        if (!okx) return false;
    }
    return true;
}

/* ==================== WebView2 ==================== */

static void ShowFatal(const std::wstring &msg)
{
    MessageBoxW(g_hwnd, msg.c_str(), kTitle, MB_OK | MB_ICONERROR);
    PostQuitMessage(0);
}

static void NavigateTo(const std::wstring &relPath)
{
    if (!g_webview || !g_ctrl) return;
    std::wstring vurl = L"https://games.local/";
    vurl += relPath;
    HRESULT hr = g_webview->Navigate(vurl.c_str());
    if (FAILED(hr)) {
        std::wstring full = JoinPath(g_appDir, relPath);
        std::wstring furl = ToFileUrl(full);
        hr = g_webview->Navigate(furl.c_str());
    }
}

static void ResizeChild()
{
    if (!g_ctrl || !g_hwnd) return;
    // 关键：窗口外渲染模式下必须显式置为可见，否则内容不显示
    HRESULT hv = g_ctrl->put_IsVisible(TRUE);
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    HRESULT hr = g_ctrl->put_Bounds(rc);
    static int once = 0;
    if (!once) {
        once = 1;
        BOOL vis = FALSE; g_ctrl->get_IsVisible(&vis);
        GshLogA("[GSH] setVisible hr=0x%lx bounds hr=0x%lx w=%ld h=%ld getVisible=%d\n",
                (unsigned long)hv, (unsigned long)hr, (long)rc.right, (long)rc.bottom, vis?1:0);
    }
}

class FailHandler : public ICoreWebView2ProcessFailedEventHandler
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override
    {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2ProcessFailedEventHandler) {
            *ppv = static_cast<ICoreWebView2ProcessFailedEventHandler *>(this);
            AddRef(); return S_OK;
        }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG r = --ref_; if (r == 0) delete this; return r; }
    virtual ~FailHandler() {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *s, ICoreWebView2ProcessFailedEventArgs *a) override
    {
        (void)s;
        COREWEBVIEW2_PROCESS_FAILED_KIND kind = COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED;
        if (a) a->get_ProcessFailedKind(&kind);
        return S_OK;
    }
private:
    ULONG ref_ = 1;
};

class FailHandler : public ICoreWebView2ProcessFailedEventHandler
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override
    {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2ProcessFailedEventHandler) {
            *ppv = static_cast<ICoreWebView2ProcessFailedEventHandler *>(this);
            AddRef(); return S_OK;
        }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG r = --ref_; if (r == 0) delete this; return r; }
    virtual ~FailHandler() {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *s, ICoreWebView2ProcessFailedEventArgs *a) override
    {
        (void)s;
        COREWEBVIEW2_PROCESS_FAILED_KIND kind = COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED;
        if (a) a->get_ProcessFailedKind(&kind);
        return S_OK;
    }
private:
    ULONG ref_ = 1;
};

class TitleHandler : public ICoreWebView2DocumentTitleChangedEventHandler
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override
    {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2DocumentTitleChangedEventHandler) {
            *ppv = static_cast<ICoreWebView2DocumentTitleChangedEventHandler *>(this);
            AddRef(); return S_OK;
        }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG r = --ref_; if (r == 0) delete this; return r; }
    virtual ~TitleHandler() {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *s, IUnknown *a) override
    {
        (void)s; (void)a;
        LPWSTR title = nullptr;
        if (g_webview) g_webview->get_DocumentTitle(&title);
        if (title) CoTaskMemFree(title);
        return S_OK;
    }
private:
    ULONG ref_ = 1;
};

class NavHandler : public ICoreWebView2NavigationCompletedEventHandler
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override
    {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_ICoreWebView2NavigationCompletedEventHandler) {
            *ppv = static_cast<ICoreWebView2NavigationCompletedEventHandler *>(this);
            AddRef(); return S_OK;
        }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override { ULONG r = --ref_; if (r == 0) delete this; return r; }
    virtual ~NavHandler() {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender, ICoreWebView2NavigationCompletedEventArgs *args) override
    {
        BOOL ok = FALSE;
        if (args) args->get_IsSuccess(&ok);
        (void)sender;
        GshLog(L"[GSH] nav completed success=%d\n", ok ? 1 : 0);
        return S_OK;
    }
private:
    ULONG ref_ = 1;
};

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
            settings->put_AreDevToolsEnabled(FALSE);
            settings->put_AreDefaultContextMenusEnabled(FALSE);
            settings->put_IsZoomControlEnabled(TRUE);
            settings->put_AreHostObjectsAllowed(FALSE);
            settings->Release();
        }
        {
            EventRegistrationToken tok;
            g_navHandler = new NavHandler();
            g_webview->add_NavigationCompleted(g_navHandler, &tok);
        // 标题变化事件可反映页面是否真的加载并执行了 JS
        }

        // 将本地目录映射为虚拟主机 https://games.local/，
        // 这样页面内的相对路径资源（css/js/字体）可被正常加载
        ICoreWebView2_3 *wv3 = nullptr;
        if (SUCCEEDED(g_webview->QueryInterface(IID_ICoreWebView2_3, (void **)&wv3)) && wv3) {
            HRESULT hrMap = wv3->SetVirtualHostNameToFolderMapping(
                L"games.local", g_appDir.c_str(),
                COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW);
            wv3->Release();
        } else {
        }
        ResizeChild();
        NavigateTo(g_startFile);
        return S_OK;
    }
private:
    ULONG ref_ = 1;
};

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
        if (FAILED(hres) || !env) {
            ShowFatal(L"WebView2 渲染引擎初始化失败。");
            return hres;
        }
        g_env = env;
        HRESULT hr = env->CreateCoreWebView2Controller(g_hwnd, new CtrlHandler());
        if (FAILED(hr)) ShowFatal(L"WebView2 控制器创建失败。");
        return hr;
    }
private:
    ULONG ref_ = 1;
};

/* ==================== 窗口 ==================== */

static void BuildMenuFor(HWND hwnd)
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
    std::wstring msg =
        L"小游戏合集\n\n"
        L"27 款经典网页小游戏 + 生辰钟 + 闹钟\n"
        L"完全离线运行，无需联网\n\n"
        L"双击游戏卡片即可开始游戏\n"
        L"按 Alt+Home 返回游戏列表\n\n"
        L"原生 C++ Win32 外壳 + 内嵌 WebView2 渲染引擎\n"
        L"不依赖系统浏览器，Win10 / Win11 原生运行";
    MessageBoxW(g_hwnd, msg.c_str(), L"关于", MB_OK | MB_ICONINFORMATION);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        // 此时 g_hwnd 尚未由 CreateWindowExW 返回值赋值，使用消息参数
        BuildMenuFor(hwnd);
        return 0;
    case WM_SIZE:
        ResizeChild();
        return 0;
    case WM_TIMER:
        if (wp == 1) { KillTimer(hwnd, 1); ResizeChild(); }
        else if (wp == 2) { KillTimer(hwnd, 2); ResizeChild(); }
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lp;
        mmi->ptMinTrackSize.x = 800;
        mmi->ptMinTrackSize.y = 600;
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_F11) { ToggleFullScreen(); return 0; }
        if (wp == VK_HOME && (GetKeyState(VK_MENU) & 0x8000)) { NavigateTo(g_startFile); return 0; }
        break;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 1001) { NavigateTo(g_startFile); return 0; }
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

    // 用户数据目录：%LOCALAPPDATA%\WebGamesSuite
    wchar_t localAppData[MAX_PATH] = {0};
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData);
    g_dataDir = JoinPath(localAppData, L"WebGamesSuite");
    g_appDir = JoinPath(g_dataDir, L"app");

    // 释放内嵌网页资源
    {
        wchar_t log[600];
        swprintf(log,600,L"[GSH] hInst=%p GetModuleHandle=%p target=%s\n",(void*)hInst,(void*)GetModuleHandleW(nullptr),g_appDir.c_str());
        HANDLE lf=CreateFileW(L"C:////Users////XUAN////AppData////Local////Temp////gsh_log.txt",GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(lf!=INVALID_HANDLE_VALUE){ DWORD wr=0; WriteFile(lf,log,(DWORD)wcslen(log)*sizeof(wchar_t),&wr,nullptr); CloseHandle(lf);} 
    }
    if (!ExtractAllResources(hInst, g_appDir)) {
        MessageBoxW(nullptr, L"释放内置游戏资源失败。", kTitle, MB_OK | MB_ICONERROR);
        return 1;
    }
    g_startFile = L"index.html";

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
                             1200, 800, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) { CoUninitialize(); return 1; }

    // 先显示窗口，让 WebView2 拿到有效的客户区尺寸
    ShowWindow(g_hwnd, nCmdShow);
    UpdateWindow(g_hwnd);

    // 渲染引擎（在窗口显示后初始化，确保 Bounds 有效）
    //   1) 优先使用程序目录下的 WebView2/（可选内置固定版内核）
    //   2) 否则使用系统 WebView2 Runtime（Win10 19045 / Win11 预装 Edge 自带）
    std::wstring fixedDir = JoinPath(ExeDir(), L"WebView2");
    const wchar_t *browserFolder = FileExists(JoinPath(fixedDir, L"msedgewebview2.exe"))
                                 ? fixedDir.c_str() : nullptr;
    // 调试：显式指向系统 WebView2 Runtime 目录
    if (!browserFolder) {
        wchar_t rt[MAX_PATH] = {0};
        if (ExpandEnvironmentStringsW(L"%ProgramFiles(x86)%\\Microsoft\\EdgeWebView\\Application", rt, MAX_PATH)) {
            // 找版本目录
            WIN32_FIND_DATAW fd;
            HANDLE hf = FindFirstFileW(JoinPath(rt, L"*").c_str(), &fd);
            if (hf != INVALID_HANDLE_VALUE) {
                std::wstring ver;
                do { if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ver = fd.cFileName; } while (FindNextFileW(hf, &fd));
                FindClose(hf);
                std::wstring full = JoinPath(rt, ver);
                if (FileExists(JoinPath(full, L"msedgewebview2.exe"))) {
                    browserFolder = full.c_str();
                }
            }
        }
    }
    std::wstring userData = JoinPath(g_dataDir, L"UserData");
    MakeDirs(userData);

    
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(browserFolder, userData.c_str(),
                                                         nullptr, new EnvHandler());
    if (FAILED(hr)) {
        MessageBoxW(g_hwnd,
            L"无法初始化渲染引擎。\n\n"
            L"本程序需要 Microsoft Edge WebView2 运行时。\n"
            L"Windows 10 / Windows 11 通常已自带该组件；\n"
            L"若缺失，请访问微软官网安装 Edge WebView2 Runtime。",
            kTitle, MB_OK | MB_ICONERROR);
        CoUninitialize();
        return 1;
    }

    // 消息循环：GetMessageW 派发窗口消息；COM 消息由 CoWaitForMultipleHandles 泵送
    MSG msg;
    bool quit = false;
    while (!quit) {
        // 泵送 COM 消息（WebView2 异步回调依赖）
        {
            MSG cmsg;
            while (PeekMessageW(&cmsg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&cmsg);
                DispatchMessageW(&cmsg);
            }
        }
        MSG wmsg;
        BOOL r = GetMessageW(&wmsg, nullptr, 0, 0);
        if (r <= 0) { quit = true; break; }
        TranslateMessage(&wmsg);
        DispatchMessageW(&wmsg);
        if (wmsg.message == WM_QUIT) quit = true;
    }
    if (g_webview) g_webview->Release();
    if (g_ctrl) g_ctrl->Release();
    if (g_env) g_env->Release();
    CoUninitialize();
    return 0;
}
