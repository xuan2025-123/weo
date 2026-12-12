/* Python 版闹钟 AlarmClock 的单文件启动壳
 *
 * 目的：PyInstaller + Tk 窗口不会读取 EXE 资源图标，标题栏始终显示 Tk 默认羽毛图标。
 * 本启动壳内嵌「已替换 PE 图标的 Python EXE」与新图标；运行时释放原程序并启动，
 * 然后向其 Tk 顶层窗口持续发送 WM_SETICON，使标题栏显示新图标。
 *
 * 文件布局（overlay）：[启动壳 PE] [原始 Python EXE 字节] [16 字节尾部索引]
 * 尾部索引：uint64 magic + uint64 payload_size（小端）
 */
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

static const uint64_t PAYLOAD_MAGIC = 0x4B434C414B4C414DULL;  // "MALKOOLA" 闹钟专用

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

// Python 程序用 sys.executable 写自启动，经启动壳包装后它拿到的是临时释放的
// 裸 Python exe 路径。这里在启动时把 RUN 项校正为稳定的启动壳自身路径，
// 并清掉 Windows「设置→启动应用」里的禁用标记，保证开关显示为开且真正自启。
static void EnsureAutostartTarget(const std::wstring &shellPath)
{
    HKEY hk = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_READ | KEY_WRITE, &hk) != ERROR_SUCCESS) return;
    wchar_t val[2048]{};
    DWORD siz = sizeof(val), typ = 0;
    LONG r = RegQueryValueExW(hk, L"MyAlarmClock", nullptr, &typ,
                              (BYTE *)val, &siz);
    if (r == ERROR_SUCCESS) {
        std::wstring cur(val);
        std::wstring want = L"\"" + shellPath + L"\"";
        // 只要值存在但不等于当前启动壳路径，就校正（用户从设置里关掉时
        // Windows 会删除该值，此处不会写回，尊重用户的关闭操作）。
        if (cur != want) {
            RegSetValueExW(hk, L"MyAlarmClock", 0, REG_SZ,
                           (const BYTE *)want.c_str(),
                           (DWORD)((want.size() + 1) * sizeof(wchar_t)));
            HKEY hk2 = nullptr;
            if (RegOpenKeyExW(HKEY_CURRENT_USER,
                              L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run",
                              0, KEY_WRITE, &hk2) == ERROR_SUCCESS) {
                RegDeleteValueW(hk2, L"MyAlarmClock");  // 删除禁用标记=默认启用
                RegCloseKey(hk2);
            }
        }
    }
    RegCloseKey(hk);
}

struct MonitorCtx {
    HICON icon;
    std::wstring target;
    std::vector<HWND> found;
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

    // 不再按标题过滤：主窗口"闹钟"与到点弹窗"时间到"都是同一进程的
    // TkTopLevel 窗口，只要进程匹配就注入图标，覆盖提示弹窗。
    // 继续枚举以收集全部顶层窗口（主窗口 + 弹窗可能同时存在）。
    ctx->found.push_back(hwnd);
    return TRUE;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int)
{
    wchar_t selfBuf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, selfBuf, MAX_PATH);
    std::wstring self = selfBuf;

    std::vector<unsigned char> payload = ReadPayload(self);
    if (payload.empty()) {
        MessageBoxW(nullptr, L"启动壳未找到内嵌的原程序数据，文件可能已损坏。",
                    L"闹钟", MB_ICONERROR);
        return 2;
    }

    wchar_t envBuf[MAX_PATH]{};
    DWORD envLen = ExpandEnvironmentStringsW(L"%LOCALAPPDATA%", envBuf, MAX_PATH);
    std::wstring dir = (envLen > 0 && envLen < MAX_PATH) ? envBuf : L"C:\\";
    dir += L"\\AlarmClockLauncher";
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);

    std::wstring target = dir + L"\\闹钟_python.exe";
    if (!FileSizeEquals(target, payload.size())) {
        std::wstring tmp = target + L".tmp";
        if (!WriteFileBytes(tmp, payload) ||
            !MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            target = dir + L"\\闹钟_python_" + std::to_wstring(GetCurrentProcessId()) + L".exe";
            if (!WriteFileBytes(target, payload)) {
                MessageBoxW(nullptr, L"无法释放内嵌的原程序，请检查临时目录权限。",
                            L"闹钟", MB_ICONERROR);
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
        MessageBoxW(nullptr, L"无法启动闹钟程序。", L"闹钟", MB_ICONERROR);
        return 4;
    }

    // 校正自启动项：Python 写入的临时路径 -> 启动壳自身稳定路径
    EnsureAutostartTarget(self);

    HICON icon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    MonitorCtx ctx{icon, target, {}};
    while (WaitForSingleObject(pi.hProcess, 0) != WAIT_OBJECT_0) {
        ctx.found.clear();
        EnumWindows(EnumProc, (LPARAM)&ctx);
        for (HWND w : ctx.found) {
            if (!icon) break;
            DWORD_PTR res = 0;
            SendMessageTimeoutW(w, WM_SETICON, ICON_SMALL, (LPARAM)icon,
                                SMTO_ABORTIFHUNG, 500, &res);
            SendMessageTimeoutW(w, WM_SETICON, ICON_BIG, (LPARAM)icon,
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
