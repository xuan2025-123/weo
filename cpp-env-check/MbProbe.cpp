// 独立探针：用 MiniBlink 内核加载已释放的 index.html，抓取渲染层截图 + 读取 DOM
// 目的：绕开 Windows 抓屏对 GPU 合成层的限制，验证页面真实渲染结果
#include <windows.h>
#include <stdio.h>
#include <string>
#include <thread>
#include <chrono>

#include "mb.h"

static std::string g_screenshotPath;
static std::string g_markupPath;
static mbWebView g_view = 0;

static void WriteAll(const char* path, const void* data, size_t len)
{
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD w = 0;
    WriteFile(h, data, (DWORD)len, &w, nullptr);
    CloseHandle(h);
}

// 在 UI 线程上执行：抓截图 + 读 DOM
static void MB_CALL_TYPE CaptureTask(void* p1, void* p2)
{
    mbWebView w = (mbWebView)p1;

    mbMemBuf* buf = mbGetWindowScreenshotSync(w, kMbImageFormatPng);
    if (buf && buf->data && buf->length > 0) {
        WriteAll(g_screenshotPath.c_str(), buf->data, buf->length);
        printf("[probe] screenshot saved: %s (%llu bytes)\n", g_screenshotPath.c_str(),
               (unsigned long long)buf->length);
        fflush(stdout);
        mbFreeMemBuf(buf);
    } else {
        printf("[probe] screenshot FAILED (buf=%p len=%llu)\n", (void*)buf,
               buf ? (unsigned long long)buf->length : 0ull);
        fflush(stdout);
    }

    mbGetContentAsMarkup(w, [](mbWebView vw, void* p, const utf8* content, size_t size) {
        if (content && size > 0) {
            WriteAll(g_markupPath.c_str(), content, size);
            printf("[probe] markup saved: %s (%llu bytes)\n", g_markupPath.c_str(),
                   (unsigned long long)size);
            fflush(stdout);
        }
    }, nullptr, 0);

    mbExitMessageLoop();
}

int main(int argc, char** argv)
{
    if (argc < 4) { printf("usage: probe <dll> <url> <outpng> [outmarkup]\n"); return 2; }
    std::string dll = argv[1];
    std::string url = argv[2];
    g_screenshotPath = argv[3];
    g_markupPath = (argc > 4) ? argv[4] : "C:/tmp/probe_markup.html";

    std::wstring wdll(dll.begin(), dll.end());
    mbSetMbMainDllPath(wdll.c_str());
    mbInit(nullptr);
    printf("[probe] mbInit ok\n");
    fflush(stdout);

    g_view = mbCreateWebWindow(MB_WINDOW_TYPE_POPUP, nullptr, 0, 0, 1200, 800);
    if (!g_view) { printf("[probe] create failed\n"); return 3; }
    printf("[probe] webview created\n");
    fflush(stdout);

    mbLoadURL(g_view, (const utf8*)url.c_str());
    printf("[probe] navigate: %s\n", url.c_str());
    fflush(stdout);

    // 后台线程：等待页面加载完成后，异步切回 UI 线程抓取
    std::thread worker([&]() {
        std::this_thread::sleep_for(std::chrono::seconds(8));
        mbCallUiThreadAsync(CaptureTask, (void*)g_view, nullptr);
    });
    worker.detach();

    mbRunMessageLoop();   // 阻塞式主消息循环，CaptureTask 结束后退出
    printf("[probe] message loop exited\n");
    return 0;
}
