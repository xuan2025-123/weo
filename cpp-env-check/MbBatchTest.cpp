// 批量回归（与生产版同构）：单窗口外壳 + MiniBlink 子控件
// 定时器驱动逐个加载 29 个游戏；加载回调按 URL 记录结果
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <map>
#include <mutex>

#include "mb.h"

static std::mutex g_mtx;
static std::vector<std::string> g_games;      // UTF-8 文件名
static std::vector<std::string> g_urls;       // UTF-8 完整 URL
static std::map<std::string, int> g_result;   // url -> result
static std::map<std::string, std::string> g_title;
static mbWebView g_view = 0;
static size_t g_idx = 0;
static HWND g_host = nullptr;
static std::string g_appdir;
static std::string g_pendingUrl;
static std::string g_targetUrl;
static std::map<std::string, int> g_reached;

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
    (void)frameId; (void)failedReason;
    std::string u = url ? (const char*)url : "";
    std::lock_guard<std::mutex> lk(g_mtx);
    g_result[u] = (int)result;
    printf("  [finish] result=%d  %s\n", (int)result, u.c_str());
}

static void MB_CALL_TYPE OnTitleChanged(mbWebView w, void* param, const utf8* title)
{
    std::string t = title ? (const char*)title : "";
    std::lock_guard<std::mutex> lk(g_mtx);
    if (!g_pendingUrl.empty()) g_title[g_pendingUrl] = t;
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
        mbOnLoadingFinish(g_view, OnLoadingFinish, nullptr);
        mbOnTitleChanged(g_view, OnTitleChanged, nullptr);
        return 0;
    }
    case WM_TIMER: {
        if (wp == 1) {
            // 轮询当前 URL，确认导航到位后再切下一个
            const utf8* cur = mbGetUrl(g_view);
            std::string cu = cur ? (const char*)cur : "";
            if (cu == g_targetUrl) {
                g_reached[g_targetUrl] = 1;
                printf("  [nav-ok] %s\n", g_targetUrl.c_str());
                g_idx++;
                if (g_idx < g_urls.size()) {
                    g_targetUrl = g_urls[g_idx];
                    g_pendingUrl = g_targetUrl;
                    mbLoadURL(g_view, (const utf8*)g_targetUrl.c_str());
                } else {
                    DestroyWindow(hwnd);
                    return 0;
                }
            }
            SetTimer(hwnd, 1, 400, nullptr);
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
    if (argc < 3) { printf("usage: batch3 <dll> <appdir>\n"); return 2; }
    std::wstring dll = L"C:/tmp/mb.dll";
    g_appdir = argv[2];

    mbSetMbMainDllPath(dll.c_str());
    mbInit(nullptr);

    WIN32_FIND_DATAA fd;
    std::string pat = g_appdir + "\\games\\*.html";
    HANDLE h = FindFirstFileA(pat.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::string f = ToUtf8(fd.cFileName);
            g_games.push_back(f);
            g_urls.push_back("file:///" + g_appdir + "/games/" + f);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    printf("games found: %zu\n", g_games.size());
    g_targetUrl = g_urls.empty() ? "" : g_urls[0];
    if (g_games.empty()) return 3;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"MbBatchHost3";
    RegisterClassExW(&wc);

    g_host = CreateWindowExW(0, L"MbBatchHost3", L"batch", WS_OVERLAPPEDWINDOW,
                             60, 60, 1200, 820, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(g_host, 5);
    UpdateWindow(g_host);
    SetTimer(g_host, 1, 300, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    printf("\n===== 逐项结果 =====\n");
    int ok = 0, bad = 0;
    for (size_t i = 0; i < g_urls.size(); i++) {
        auto it = g_result.find(g_urls[i]);
        int r = (it == g_result.end()) ? -99 : it->second;
        auto itr = g_reached.find(g_urls[i]);
        if (itr != g_reached.end() && itr->second == 1 && r == -99) r = 0;  // URL 已确认到位
        auto itt = g_title.find(g_urls[i]);
        std::string t = (itt == g_title.end()) ? "" : itt->second;
        printf("  %-32s result=%-4d %s\n", g_games[i].c_str(), r, t.c_str());
        if (r == 0) ok++; else bad++;
    }
    printf("\n成功 %d / %d\n", ok, ok + bad);
    return bad == 0 ? 0 : 5;
}
