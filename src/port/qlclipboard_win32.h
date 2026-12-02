/**
 * @file    qlclipboard_win32.h
 * @brief   Win32 剪贴板（CF_UNICODETEXT ↔ UTF-8）的极简实现。
 *
 * 放在头文件里是为了让 `qldisp_win32.c` 与 `test_win32.c` 共用同一段逻辑。
 * 只有两个函数：整段设置、整段读取；没有增量、没有多格式协商。
 */
#ifndef QLGL_PORT_QLCLIPBOARD_WIN32_H
#define QLGL_PORT_QLCLIPBOARD_WIN32_H

#include <windows.h>

#include <limits.h>
#include <string.h>

#include <qlgl/qlgl.h>

#include "qlinput_win32.h"

/* 把 UTF-8 文本写进系统剪贴板。成功返回 1。 */
static inline int ql_win32_clipboard_set(HWND hwnd, const char *utf8)
{
    if (utf8 == NULL)
        utf8 = "";

    const int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8,
                                         -1, NULL, 0);
    if (wlen <= 0)
        return 0;
    if (!OpenClipboard(hwnd))
        return 0;

    int ok = 0;
    if (EmptyClipboard()) {
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)wlen * sizeof(WCHAR));
        if (h != NULL) {
            WCHAR *p = (WCHAR *)GlobalLock(h);
            if (p != NULL) {
                if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1,
                                        p, wlen) == wlen) {
                    GlobalUnlock(h);
                    /* 成功后所有权归系统；失败才由我们释放 */
                    if (SetClipboardData(CF_UNICODETEXT, h) != NULL) {
                        ok = 1;
                        h = NULL;
                    }
                } else {
                    GlobalUnlock(h);
                }
            }
            if (h != NULL)
                GlobalFree(h);
        }
    }
    CloseClipboard();
    return ok;
}

/*
 * 读剪贴板并转成 UTF-8，保证 NUL 结尾。返回 1 表示读到内容
 * （空字符串也算成功）。`cap` 是字节容量，超长按完整码点截断。
 */
static inline int ql_win32_clipboard_get(HWND hwnd, char *buf, size_t cap)
{
    if (buf == NULL || cap == 0)
        return 0;
    buf[0] = '\0';

    if (!OpenClipboard(hwnd))
        return 0;

    int ok = 0;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h != NULL) {
        const SIZE_T bytes = GlobalSize(h);
        const WCHAR *p = (const WCHAR *)GlobalLock(h);
        if (p != NULL) {
            SIZE_T units_sz = (bytes >= sizeof(WCHAR)) ? (bytes / sizeof(WCHAR)) : 0;
            if (units_sz > (SIZE_T)INT_MAX)
                units_sz = (SIZE_T)INT_MAX;   /* 外来数据有界 */
            int units = (int)units_sz;
            /* 去掉末尾的 NUL，避免把空字符也当正文 */
            while (units > 0 && p[units - 1] == 0)
                units--;
            (void)ql_win32_utf16_to_utf8(p, units, buf, cap);
            GlobalUnlock(h);
            ok = 1;
        }
    }
    CloseClipboard();
    return ok;
}

#endif /* QLGL_PORT_QLCLIPBOARD_WIN32_H */
