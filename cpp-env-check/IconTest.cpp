// 独立验证：从 EXE 资源中还原图标
#include <windows.h>
#include <stdio.h>

#include "appicon.h"

int main()
{
    // 加载自身（编译时把图标资源链进来）
    HMODULE h = GetModuleHandleW(nullptr);
    printf("module = %p\n", (void*)h);

    HRSRC hg = FindResourceW(h, MAKEINTRESOURCEW(900), (LPCWSTR)RT_RCDATA);
    printf("FindResource(900) = %p\n", (void*)hg);
    if (!hg) {
        printf("!! 组目录资源未找到\n");
        return 1;
    }
    HGLOBAL gg = LoadResource(h, hg);
    const APP_GRPICONDIR *p = (const APP_GRPICONDIR *)(const void *)LockResource(gg);
    printf("idType=%u idCount=%u\n", p->idType, p->idCount);
    for (int i = 0; i < p->idCount; ++i) {
        const GRPICONDIRENTRY &e = p->idEntries[i];
        printf("  [%d] %dx%d bpp=%u bytes=%u nID=%u\n", i,
               e.bWidth ? e.bWidth : 256, e.bHeight ? e.bHeight : 256,
               e.wBitCount, e.dwBytesInRes, e.nID);
    }

    for (int i = 0; i < p->idCount; ++i) {
        int idx = LookupIconIdFromDirectoryEx((PBYTE)(const void *)p, TRUE,
                                              p->idEntries[i].bWidth ? p->idEntries[i].bWidth : 256,
                                              p->idEntries[i].bHeight ? p->idEntries[i].bHeight : 256, 0);
        printf("  LookupIconIdFromDirectoryEx(size=%d) = %d\n",
               p->idEntries[i].bWidth ? p->idEntries[i].bWidth : 256, idx);
    }

    HICON ic = LoadAppIcon(h);
    printf("LoadAppIcon = %p\n", (void*)ic);
    if (!ic) return 1;

    ICONINFO ii;
    memset(&ii, 0, sizeof(ii));
    if (GetIconInfo(ic, &ii)) {
        printf("  hbmColor=%p hbmMask=%p fIcon=%d\n",
               (void*)ii.hbmColor, (void*)ii.hbmMask, ii.fIcon);
    }
    printf("OK\n");
    return 0;
}
