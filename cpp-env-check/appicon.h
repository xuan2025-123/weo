/* ==================== 应用图标加载 ====================
 * 图标以标准 PE 资源嵌入：RT_ICON（每个尺寸一条）+ RT_GROUP_ICON（组目录）。
 * 用标准资源格式后，Explorer / 资源管理器能直接识别并显示文件图标；
 * 运行时用 LoadIcon / LoadImage 取用即可，无需手工解析组目录。
 *
 * 资源 ID 约定（与 ico_split.py 生成的 .rc 对应）：
 *   RT_ICON       : ID 1..N（每个尺寸一条）
 *   RT_GROUP_ICON : ID APP_ICON_GROUP_ID（一条，其 nID 指向各 RT_ICON）
 */
#ifndef APPICON_H
#define APPICON_H

#include <windows.h>

// 组图标资源 ID
#ifndef APP_ICON_GROUP_ID
#define APP_ICON_GROUP_ID 1
#endif

// 加载应用图标（组图标 ID）。句柄由系统管理，无需 DestroyIcon。
static inline HICON LoadAppIcon(HMODULE hInst, int groupId = APP_ICON_GROUP_ID)
{
    // LoadIcon 加载组图标，系统按需选取合适尺寸
    HICON h = LoadIconW(hInst, MAKEINTRESOURCEW(groupId));
    if (h) return h;
    // 退化：取第一张 RT_ICON
    h = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0,
                          LR_DEFAULTSIZE);
    return h;
}

// 把图标应用到窗口（大图标 + 小图标）
static inline void ApplyAppIcon(HWND hwnd, HMODULE hInst, int groupId = APP_ICON_GROUP_ID)
{
    HICON h = LoadAppIcon(hInst, groupId);
    if (!h) {
        h = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));  // 退回系统图标
        if (!h) return;
    }
    SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)h);
    SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)h);
}

#endif // APPICON_H
