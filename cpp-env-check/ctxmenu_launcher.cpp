/* Python 版右键菜单管理器的单文件启动壳
 *
 * 目的：PyInstaller + Tk 窗口不会读取 EXE 资源图标，标题栏始终显示 Tk 默认图标。
 * 本启动壳内嵌原始 Python EXE 与新图标；运行时释放原程序并启动，
 * 然后向其 Tk 顶层窗口发送 WM_SETICON，使标题栏显示新图标。
 *
 * 文件布局（overlay）：[启动壳 PE] [原始 Python EXE 字节] [16 字节尾部索引]
 * 尾部索引：uint64 magic + uint64 payload_size（小端）
 */
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

static const uint64_t PAYLOAD_MAGIC = 0x43544D4C41554E43ULL;  // "CNULLTMC" 小端

static bool ReadTail(HANDLE h, uint64_t file_size, uint64_t &payload_size)
{
    if (file_size < 16) return false;
    LARGE_INTEGER pos;
    pos.QuadPart = (LONGLONG)(file_size - 16);
    if (!SetFilePointerEx(h, pos, nullptr, FILE_BEGIN)) return false;
    unsigned char tail[16];
    DWORD got = 0;
    if (!ReadFile(h, tail, 16, &got, nullptr) || got != 16) return false;
    uint64_t magic = 0, size = 0;
    for (int i = 0; i < 8; ++i) magic |= (uint64_t)tail[i] << (8 * i);
    for (int i = 0; i < 8; ++i) size |= (uint64_t)tail[8 + i] << (8 * i);
    if (magic != PAYLOAD_MAGIC) return false;
    if (size > file_size - 16) return false;
    payload_size = size;
    return true;
}

static std::vector<unsigned char> ReadPayload(const std::wstring &self)
{
    std::vector<unsigned char> out;
    HANDLE h = CreateFileW(self.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return out;
    LARGE_INTEGER fs{};
    if (!GetFileSizeEx(h, &fs)) { CloseHandle(h); return out; }
    uint64_t size = 0;
    if (!ReadTail(h, (uint64_t)fs.QuadPart, size)) { CloseHandle(h); return out; }
    LARGE_INTEGER pos;
    pos.QuadPart = (LONGLONG)((uint64_t)fs.QuadPart - 16 - size);
    if (!SetFilePointerEx(h, pos, nullptr, FILE_BEGIN) || size == 0) { CloseHandle(h); return out; }
    out.resize((size_t)size);
    size_t done = 0;
    while (done < out.size()) {
        DWORD chunk = (DWORD)std::min<size_t>(1024 * 1024, out.size() - done);
        DWORD got = 0;
        if (!ReadFile(h, out.data() + done, chunk, &got, nullptr) || got == 0) {
            out.clear();
            break;
        }
        done += got;
    }
    CloseHandle(h);
    return out;
}

static bool WriteFileBytes(const std::wstring &path, const std::vector<unsigned char> &data)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    size_t done = 0;
    while (done < data.size()) {
        DWORD chunk = (DWORD)std::min<size_t>(1024 * 1024, data.size() - done);
        DWORD written = 0;
        if (!WriteFile(h, data.data() + done, chunk, &written, nullptr) || written == 0) {
            ok = false;
            break;
        }
        done += written;
    }
    CloseHandle(h);
    return ok;
}

static bool FileSizeEquals(const std::wstring &path, uint64_t size)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER fs{};
    bool ok = GetFileSizeEx(h, &fs) && (uint64_t)fs.QuadPart == size;
    CloseHandle(h);
    return ok;
}

static std::wstring BuildChildCommandLine(const std::wstring &exe)
{
    std::wstring cmd = L"\"" + exe + L"\"";
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return cmd;
    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        std::wstring esc;
        for (wchar_t ch : a) {
            if (ch == L'"') esc += L'\\';
            esc += ch;
        }
        cmd += L" \"" + esc + L"\"";
    }
    LocalFree(argv);
    return cmd;
}

struct MonitorCtx {
    HICON icon;
    std::wstring target;
    HWND found;
};

static BOOL CALLBACK EnumProc(HWND hwnd, LPARAM lp)
{
    MonitorCtx *ctx = (MonitorCtx *)lp;
    if (!IsWindowVisible(hwnd)) return TRUE;

    wchar_t cls[64]{};
    GetClassNameW(hwnd, cls, 64);
    if (_wcsicmp(cls, L"TkTopLevel") != 0) return TRUE;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hp) return TRUE;
    wchar_t img[MAX_PATH]{};
    DWORD len = MAX_PATH;
    bool same = false;
    if (QueryFullProcessImageNameW(hp, 0, img, &len) && len > 0) {
        same = (_wcsicmp(img, ctx->target.c_str()) == 0);
    }
    CloseHandle(hp);
    if (!same) return TRUE;

    wchar_t title[256]{};
    GetWindowTextW(hwnd, title, 256);
    if (std::wstring(title).find(L"右键菜单") == std::wstring::npos) return TRUE;

    ctx->found = hwnd;
    return FALSE;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int)
{
    wchar_t selfBuf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, selfBuf, MAX_PATH);
    std::wstring self = selfBuf;

    std::vector<unsigned char> payload = ReadPayload(self);
    if (payload.empty()) {
        MessageBoxW(nullptr, L"启动壳未找到内嵌的原程序数据，文件可能已损坏。",
                    L"右键菜单管理", MB_ICONERROR);
        return 2;
    }

    wchar_t envBuf[MAX_PATH]{};
    DWORD envLen = ExpandEnvironmentStringsW(L"%LOCALAPPDATA%", envBuf, MAX_PATH);
    std::wstring dir = (envLen > 0 && envLen < MAX_PATH) ? envBuf : L"C:\\";
    dir += L"\\ContextMenuLauncher";
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);

    std::wstring target = dir + L"\\右键菜单管理_python.exe";
    if (!FileSizeEquals(target, payload.size())) {
        std::wstring tmp = target + L".tmp";
        if (!WriteFileBytes(tmp, payload) ||
            !MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            // 目标被占用时退化为带 PID 的独立副本，保证功能可用
            target = dir + L"\\右键菜单管理_python_" + std::to_wstring(GetCurrentProcessId()) + L".exe";
            if (!WriteFileBytes(target, payload)) {
                MessageBoxW(nullptr, L"无法释放内嵌的原程序，请检查临时目录权限。",
                            L"右键菜单管理", MB_ICONERROR);
                return 3;
            }
        }
    }

    std::wstring cmd = BuildChildCommandLine(target);
    STARTUPINFOW si{};
    PROCESS_INFORMATION pi{};
    si.cb = sizeof(si);
    if (!CreateProcessW(target.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0,
                        nullptr, nullptr, &si, &pi)) {
        MessageBoxW(nullptr, L"无法启动右键菜单管理程序。", L"右键菜单管理", MB_ICONERROR);
        return 4;
    }

    HICON icon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    MonitorCtx ctx{icon, target, nullptr};
    while (WaitForSingleObject(pi.hProcess, 0) != WAIT_OBJECT_0) {
        ctx.found = nullptr;
        EnumWindows(EnumProc, (LPARAM)&ctx);
        if (ctx.found && icon) {
            DWORD_PTR res = 0;
            SendMessageTimeoutW(ctx.found, WM_SETICON, ICON_SMALL, (LPARAM)icon,
                                SMTO_ABORTIFHUNG, 500, &res);
            SendMessageTimeoutW(ctx.found, WM_SETICON, ICON_BIG, (LPARAM)icon,
                                SMTO_ABORTIFHUNG, 500, &res);
        }
        Sleep(100);
    }

    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int)code;
}
