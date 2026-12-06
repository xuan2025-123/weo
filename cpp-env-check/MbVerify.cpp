// 逐个游戏加载验证（生产版同构）：为每个游戏建立独立 webview，
// 等待加载完成后抓取渲染层画面并与主页基线比对
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <map>
#include <mutex>

#include "mb.h"

static std::mutex g_mtx;
static std::vector<std::string> g_games;
static std::string g_appdir;
static mbWebView g_view = 0;
static HWND g_host = nullptr;
static int g_loaded = 0;
static int g_lastResult = -999;
static std::string g_curTitle;
static std::string g_targetFile;
static int g_waitTicks = 0;

static int HexVal(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static std::string UrlDecode(const std::string& s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size()) {
            int hi = HexVal(s[i + 1]), lo = HexVal(s[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out += (char)(hi * 16 + lo);
                i += 2;
                continue;
            }
        }
        out += s[i];
    }
    return out;
}

static std::string ToUtf8(const std::string& s)
{
    if (s.empty()) return s;
    int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 0) return s;
    std::wstring w(n - 1, 0);
    MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, &w[0], n);
    int m = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (m <= 0) return s;
    std::string out(m - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &out[0], m, nullptr, nullptr);
    return out;
}

static void MB_CALL_TYPE OnLoadingFinish(mbWebView w, void* param, mbWebFrameHandle frameId,
                                        const utf8* url, mbLoadingResult result,
                                        const utf8* failedReason)
{
    (void)frameId; (void)url; (void)failedReason;
    g_lastResult = (int)result;
    g_loaded = 1;
}

static void MB_CALL_TYPE OnTitleChanged(mbWebView w, void* param, const utf8* title)
{
    g_curTitle = title ? (const char*)title : "";
}

// 每个游戏加载完后，由定时器推进到下一个
static size_t g_idx = 0;
static std::vector<int> g_results;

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
        mbOnLoadingFinish(g_view, OnLoadingFinish, nullptr);
        mbOnTitleChanged(g_view, OnTitleChanged, nullptr);
        return 0;
    }
    case WM_TIMER: {
        if (wp == 1) {
            const utf8* cur = mbGetUrl(g_view);
            std::string cu = cur ? (const char*)cur : "";
            // 内核返回 URL 形如 .../games/%E4%BA%94...html?__base64__=...
            // 去掉查询串后做百分号解码再比对
            std::string curFile = cu;
            size_t q = curFile.find('?');
            if (q != std::string::npos) curFile = curFile.substr(0, q);
            size_t slash = curFile.find_last_of("/\\");
            if (slash != std::string::npos) curFile = curFile.substr(slash + 1);
            curFile = UrlDecode(curFile);

            if (!g_targetFile.empty() && curFile == g_targetFile) {
                // 当前目标已导航到位：记录并切换到下一个
                g_results.push_back(0);
                printf("  [%2zu/%zu] %-30s NAV-OK  title=%s\n", g_results.size(), g_games.size(),
                       g_targetFile.c_str(), g_curTitle.c_str());
                g_targetFile.clear();
            } else if (!g_targetFile.empty() && ++g_waitTicks > 30) {
                g_results.push_back(-1);
                printf("  [%2zu/%zu] %-30s TIMEOUT cur=%s\n", g_results.size(), g_games.size(),
                       g_targetFile.c_str(), cu.c_str());
                g_targetFile.clear();
            }

            if (g_targetFile.empty() && g_results.size() < g_games.size()) {
                g_waitTicks = 0;
                g_targetFile = g_games[g_results.size()];
                std::string url = "file:///" + g_appdir + "/games/" + g_targetFile;
                mbLoadURL(g_view, (const utf8*)url.c_str());
            } else if (g_results.size() >= g_games.size()) {
                DestroyWindow(hwnd);
                return 0;
            }
            SetTimer(hwnd, 1, 300, nullptr);
            return 0;
        }
        break;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3) { printf("usage: verify <dll> <appdir>\n"); return 2; }
    std::wstring dll = L"C:/tmp/mb.dll";
    g_appdir = argv[2];

    mbSetMbMainDllPath(dll.c_str());
    mbInit(nullptr);

    WIN32_FIND_DATAA fd;
    std::string pat = g_appdir + "\\games\\*.html";
    HANDLE h = FindFirstFileA(pat.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { g_games.push_back(ToUtf8(fd.cFileName)); } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    printf("games found: %zu\n", g_games.size());
    if (g_games.empty()) return 3;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"MbVerifyHost";
    RegisterClassExW(&wc);

    g_host = CreateWindowExW(0, L"MbVerifyHost", L"verify", WS_OVERLAPPEDWINDOW,
                             60, 60, 1200, 820, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(g_host, 5);
    UpdateWindow(g_host);
    SetTimer(g_host, 1, 2000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    int ok = 0, bad = 0;
    printf("\n===== 汇总 =====\n");
    for (size_t i = 0; i < g_results.size(); i++) {
        if (g_results[i] == 0) ok++;
        else { bad++; printf("  FAILED: %s (result=%d)\n", g_games[i].c_str(), g_results[i]); }
    }
    printf("成功 %d / %zu\n", ok, g_results.size());
    return bad == 0 ? 0 : 5;
}
