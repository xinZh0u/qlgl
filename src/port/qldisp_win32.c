/**
 * @file    qldisp_win32.c
 * @brief   Windows Win32 窗口显示后端（GDI + DIB 直绘）。
 *
 * 设计见 doc/Windows后端设计.md：
 *   - `CreateDIBSection` 的像素内存就是渲染器的帧缓冲（ARGB8888 = BGRA）；
 *   - `flush` 用 `BitBlt` 只推脏矩形，`WM_PAINT` 从常驻 DIB 补画；
 *   - 高 DPI 走 Per-Monitor V2，设备像素 = CSS px × scale；
 *   - 鼠标/键盘 → QLInputEvent，`WM_IME_*` → ql_ui_input_set_preedit()；
 *   - 剪贴板用 CF_UNICODETEXT ↔ UTF-8。
 */
#include <qlgl/qlgl.h>

#ifdef QLGL_ENABLE_WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <windowsx.h>
#include <imm.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qlinput_win32.h"
#include "qlclipboard_win32.h"

#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((HANDLE)(LONG_PTR)-4)
#endif
/* 老 SDK 的 winuser.h 可能没有这两条（Vista / 8.1 引入）。 */
#ifndef WM_MOUSEHWHEEL
#define WM_MOUSEHWHEEL 0x020E
#endif
#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

#define QL_WIN32_CLASS L"QLGLWin32"
#define QL_WIN32_IME_WCHARS 512      /* 一次组字/提交的 UTF-16 上限（有界） */

typedef struct QLDispWin32 {
    QLDispDriver base;
    HWND          hwnd;
    HDC           hdc;          /* 常驻窗口 DC */
    HDC           memdc;        /* DIB 的内存 DC */
    HBITMAP       bmp;
    HGDIOBJ       oldbmp;
    void         *bits;

    int           ready;        /* 初始 DIB 与 base 都就绪 */
    int           closed;
    int           shown;        /* 首帧上屏后才 ShowWindow */
    int           resize_pending;
    int           focused;
    int           tracking_leave;
    int           ime_composing;
    WCHAR         high_surrogate;   /* WM_CHAR 的代理对拼接 */

    int           wheel_acc;        /* 垂直滚轮余量 */
    int           hwheel_acc;       /* 水平滚轮余量 */

    QLInput      *in;           /* 每窗口输入实例；NULL = 进程默认 */
    QLUIRoot     *ui;           /* 只给 IME 预编辑用 */

    ql_coord_t    ime_x, ime_y, ime_h;
    int           ime_spot_valid;

    uint32_t      expose_count;
    uint32_t      flush_count;

    char          title[128];
} QLDispWin32;

/* ------------------------------ DPI ------------------------------ */

typedef BOOL (WINAPI *ql_SetProcessDpiCtxFn)(HANDLE);
typedef HRESULT (WINAPI *ql_SetProcessDpiFn)(int);
typedef UINT (WINAPI *ql_GetDpiForWindowFn)(HWND);
typedef UINT (WINAPI *ql_GetDpiForSystemFn)(void);
typedef BOOL (WINAPI *ql_AdjustRectForDpiFn)(LPRECT, DWORD, BOOL, DWORD, UINT);

static struct {
    int                     init;
    ql_SetProcessDpiCtxFn   set_ctx;
    ql_SetProcessDpiFn      set_awareness;
    ql_GetDpiForWindowFn    dpi_for_window;
    ql_GetDpiForSystemFn    dpi_for_system;
    ql_AdjustRectForDpiFn   adjust_rect;
} s_dpi;

static void win32_dpi_init(void)
{
    if (s_dpi.init)
        return;
    s_dpi.init = 1;

    HMODULE user = GetModuleHandleW(L"user32.dll");
    if (user == NULL)
        user = LoadLibraryW(L"user32.dll");

    if (user != NULL) {
        s_dpi.set_ctx = (ql_SetProcessDpiCtxFn)(void (*)(void))
            GetProcAddress(user, "SetProcessDpiAwarenessContext");
        s_dpi.dpi_for_window = (ql_GetDpiForWindowFn)(void (*)(void))
            GetProcAddress(user, "GetDpiForWindow");
        s_dpi.dpi_for_system = (ql_GetDpiForSystemFn)(void (*)(void))
            GetProcAddress(user, "GetDpiForSystem");
        s_dpi.adjust_rect = (ql_AdjustRectForDpiFn)(void (*)(void))
            GetProcAddress(user, "AdjustWindowRectExForDpi");
    }

    if (s_dpi.set_ctx != NULL &&
        s_dpi.set_ctx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
        return;

    HMODULE shcore = LoadLibraryW(L"shcore.dll");
    if (shcore != NULL) {
        s_dpi.set_awareness = (ql_SetProcessDpiFn)(void (*)(void))
            GetProcAddress(shcore, "SetProcessDpiAwareness");
        if (s_dpi.set_awareness != NULL && s_dpi.set_awareness(2) == 0)
            return;
    }

    /* 最后的兜底：System DPI aware（Vista+）。 */
    (void)SetProcessDPIAware();
}

static UINT win32_dpi_system(void)
{
    if (s_dpi.dpi_for_system != NULL) {
        const UINT dpi = s_dpi.dpi_for_system();
        if (dpi > 0)
            return dpi;
    }
    HDC dc = GetDC(NULL);
    UINT dpi = 96;
    if (dc != NULL) {
        const int v = GetDeviceCaps(dc, LOGPIXELSY);
        if (v > 0)
            dpi = (UINT)v;
        ReleaseDC(NULL, dc);
    }
    return dpi;
}

static UINT win32_dpi_window(HWND hwnd)
{
    if (s_dpi.dpi_for_window != NULL) {
        const UINT dpi = s_dpi.dpi_for_window(hwnd);
        if (dpi > 0)
            return dpi;
    }
    return win32_dpi_system();
}

static ql_coord_t win32_scale_from_dpi(UINT dpi)
{
    if (dpi == 0)
        dpi = 96;
    int64_t fx = ((int64_t)dpi * QL_SCALE_ONE + 48) / 96;
    if (fx < QL_SCALE_ONE)
        fx = QL_SCALE_ONE;
    if (fx > 8 * QL_SCALE_ONE)
        fx = 8 * QL_SCALE_ONE;
    return (ql_coord_t)fx;
}

/* 设备像素（四舍五入），用于创建窗口与 IME 定位 */
static int win32_dev_len(ql_coord_t css, ql_coord_t scale_fx)
{
    if (scale_fx <= 0)
        return (int)css;
    const int64_t fx = (int64_t)css * (int64_t)scale_fx;
    return (int)((fx + QL_SCALE_ONE / 2) >> QL_SCALE_SHIFT);
}

/* ------------------------------ 窗口类 ------------------------------ */

static int s_class_registered;

static LRESULT CALLBACK win32_wndproc(HWND hwnd, UINT msg, WPARAM wparam,
                                      LPARAM lparam);

static int win32_register_class(void)
{
    if (s_class_registered)
        return 1;

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = win32_wndproc;
    wc.hInstance     = GetModuleHandleW(NULL);
    wc.hCursor       = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));  /* IDC_ARROW */
    wc.hbrBackground = NULL;           /* 背景由 DIB 提供 */
    wc.lpszClassName = QL_WIN32_CLASS;

    if (RegisterClassExW(&wc) != 0) {
        s_class_registered = 1;
        return 1;
    }
    if (GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
        s_class_registered = 1;
        return 1;
    }
    QL_LOGE("win32: RegisterClassExW failed (%lu)", (unsigned long)GetLastError());
    return 0;
}

static void win32_utf8_to_wide(const char *src, WCHAR *dst, int cap)
{
    if (dst == NULL || cap <= 0)
        return;
    dst[0] = 0;
    if (src == NULL)
        return;
    if (MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, cap) <= 0)
        dst[0] = 0;
}

/* ------------------------------ 帧缓冲 ------------------------------ */

static int win32_flush(QLDispDriver *self, QLRect area);

static int win32_rebuild_fb(QLDispWin32 *x, int w, int h)
{
    if (x == NULL || x->hwnd == NULL || w <= 0 || h <= 0)
        return 0;

    HDC ref = (x->hdc != NULL) ? x->hdc : GetDC(x->hwnd);
    if (ref == NULL)
        return 0;
    const int release_ref = (x->hdc == NULL);

    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = w;
    bi.bmiHeader.biHeight      = -h;      /* 负数 = 自上而下 */
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void *bits = NULL;
    HBITMAP bmp = CreateDIBSection(ref, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (bmp == NULL || bits == NULL) {
        if (bmp != NULL)
            DeleteObject(bmp);
        if (release_ref)
            ReleaseDC(x->hwnd, ref);
        QL_LOGE("win32: CreateDIBSection %dx%d failed", w, h);
        return 0;
    }

    HDC memdc = CreateCompatibleDC(ref);
    if (memdc == NULL) {
        DeleteObject(bmp);
        if (release_ref)
            ReleaseDC(x->hwnd, ref);
        QL_LOGE("win32: CreateCompatibleDC failed");
        return 0;
    }
    HGDIOBJ old = SelectObject(memdc, bmp);
    if (old == NULL || old == HGDI_ERROR) {
        DeleteDC(memdc);
        DeleteObject(bmp);
        if (release_ref)
            ReleaseDC(x->hwnd, ref);
        QL_LOGE("win32: SelectObject(DIB) failed");
        return 0;
    }

    /* 先拆旧的，再换新的；像素内存归 DIB 所有，不能 ql_mem_free */
    if (x->memdc != NULL) {
        if (x->oldbmp != NULL)
            SelectObject(x->memdc, x->oldbmp);
        DeleteDC(x->memdc);
    }
    if (x->bmp != NULL)
        DeleteObject(x->bmp);

    x->memdc  = memdc;
    x->bmp    = bmp;
    x->oldbmp = old;
    x->bits   = bits;

    x->base.framebuffer = bits;
    x->base.stride      = (uint32_t)w * 4u;
    x->base.width       = (ql_coord_t)w;
    x->base.height      = (ql_coord_t)h;

    if (release_ref)
        ReleaseDC(x->hwnd, ref);
    return 1;
}

static int win32_flush(QLDispDriver *self, QLRect area)
{
    QLDispWin32 *x = (QLDispWin32 *)self;
    if (x == NULL || x->hwnd == NULL || x->memdc == NULL || x->hdc == NULL ||
        x->closed)
        return 0;
    if (ql_rect_is_empty(area))
        return 0;

    (void)BitBlt(x->hdc, area.x, area.y, area.w, area.h,
                 x->memdc, area.x, area.y, SRCCOPY);
    x->flush_count++;

    /* 首帧已经完整画进 DIB：这时候再显示，避免先闪一块空白。
     * 用 SW_SHOWNORMAL 而不是 SW_SHOW：后者只显示不激活，窗口从终端启动时
     * 键盘焦点还留在终端里，用户会以为"键盘输入坏了"。 */
    if (!x->shown) {
        ShowWindow(x->hwnd, SW_SHOWNORMAL);
        (void)SetForegroundWindow(x->hwnd);
        (void)SetFocus(x->hwnd);
        x->shown = 1;
    }
    return 0;
}

static int win32_flush_done(QLDispDriver *self)
{
    QL_UNUSED(self);
    GdiFlush();
    return 0;
}

/* ------------------------------ 输入 ------------------------------ */

static QLInput *win32_input(QLDispWin32 *x)
{
    return (x != NULL && x->in != NULL) ? x->in : ql_input_default();
}

/* 排查输入路由用：QLGL_WIN32_TRACE=1 时把消息打到 stderr。 */
static int win32_trace(void)
{
    static int on = -1;
    if (on < 0)
        on = (getenv("QLGL_WIN32_TRACE") != NULL) ? 1 : 0;
    return on;
}

static uint8_t win32_buttons(WPARAM wp)
{
    uint8_t b = 0;
    if (wp & MK_LBUTTON) b |= QL_BUTTON_BIT_LEFT;
    if (wp & MK_MBUTTON) b |= QL_BUTTON_BIT_MIDDLE;
    if (wp & MK_RBUTTON) b |= QL_BUTTON_BIT_RIGHT;
    return b;
}

static void win32_push_char(QLDispWin32 *x, uint32_t u)
{
    if (u >= 0xD800u && u <= 0xDBFFu) {
        x->high_surrogate = (WCHAR)u;
        return;
    }

    uint32_t cp = u;
    if (u >= 0xDC00u && u <= 0xDFFFu) {
        if (x->high_surrogate == 0)
            return;                    /* 孤立低代理项：丢弃 */
        cp = 0x10000u +
             (((uint32_t)x->high_surrogate - 0xD800u) << 10) + (u - 0xDC00u);
        x->high_surrogate = 0;
    } else if (x->high_surrogate != 0) {
        x->high_surrogate = 0;         /* 高代理项后面不是低代理项：丢弃 */
    }

    if (cp < 0x20u || cp == 0x7Fu)
        return;                        /* 控制字符不产生文本 */
    ql_win32_push_text_cp(win32_input(x), cp);
}

static int win32_ime_composing(QLDispWin32 *x)
{
    return x->ime_composing;
}

static void win32_ime_clear_preedit(QLDispWin32 *x)
{
    if (x != NULL && x->ui != NULL)
        ql_ui_input_set_preedit(x->ui, NULL, 0);
}

static void win32_ime_composition(QLDispWin32 *x, LPARAM lparam)
{
    HIMC imc = ImmGetContext(x->hwnd);
    if (imc == NULL)
        return;

    WCHAR wbuf[QL_WIN32_IME_WCHARS];
    char  ubuf[QL_CFG_UI_INPUT_LEN * 2];

    if (lparam & GCS_RESULTSTR) {
        LONG bytes = ImmGetCompositionStringW(imc, GCS_RESULTSTR, NULL, 0);
        if (bytes > 0) {
            const LONG cap = (LONG)(sizeof(wbuf) - sizeof(WCHAR));
            if (bytes > cap)
                bytes = cap;
            const LONG got = ImmGetCompositionStringW(imc, GCS_RESULTSTR, wbuf, bytes);
            if (got > 0)
                ql_win32_push_text_utf16(win32_input(x), wbuf,
                                         (int)(got / (LONG)sizeof(WCHAR)));
        }
        x->ime_composing = 0;
        x->high_surrogate = 0;
        win32_ime_clear_preedit(x);
    }

    if (lparam & GCS_COMPSTR) {
        LONG bytes = ImmGetCompositionStringW(imc, GCS_COMPSTR, NULL, 0);
        if (bytes < 0)
            bytes = 0;
        const LONG cap = (LONG)(sizeof(wbuf) - sizeof(WCHAR));
        if (bytes > cap)
            bytes = cap;

        int units = 0;
        if (bytes > 0) {
            const LONG got = ImmGetCompositionStringW(imc, GCS_COMPSTR, wbuf, bytes);
            if (got > 0)
                units = (int)(got / (LONG)sizeof(WCHAR));
        }

        if (units <= 0) {
            x->ime_composing = 0;
            win32_ime_clear_preedit(x);
        } else {
            wbuf[units] = 0;
            (void)ql_win32_utf16_to_utf8(wbuf, units, ubuf, sizeof(ubuf));
            const LONG caret = ImmGetCompositionStringW(imc, GCS_CURSORPOS, NULL, 0);
            const int caret_cp = (caret > 0)
                                     ? ql_win32_utf16_caret_to_cp(wbuf, units, (int)caret)
                                     : 0;
            if (x->ui != NULL)
                ql_ui_input_set_preedit(x->ui, ubuf, caret_cp);
            x->ime_composing = 1;
        }
    }

    ImmReleaseContext(x->hwnd, imc);
}

static void win32_ime_set_context(QLDispWin32 *x)
{
    if (x == NULL || x->hwnd == NULL || x->ui == NULL || !x->ime_spot_valid)
        return;
    HIMC imc = ImmGetContext(x->hwnd);
    if (imc == NULL)
        return;

    POINT pt;
    pt.x = (LONG)win32_dev_len(x->ime_x, x->base.scale_fx);
    pt.y = (LONG)win32_dev_len(x->ime_y + x->ime_h, x->base.scale_fx);
    (void)ClientToScreen(x->hwnd, &pt);

    CANDIDATEFORM cf;
    memset(&cf, 0, sizeof(cf));
    cf.dwIndex      = 0;
    cf.dwStyle      = CFS_CANDIDATEPOS;
    cf.ptCurrentPos = pt;
    (void)ImmSetCandidateWindow(imc, &cf);

    COMPOSITIONFORM comp;
    memset(&comp, 0, sizeof(comp));
    comp.dwStyle      = CFS_POINT;
    comp.ptCurrentPos = pt;
    (void)ImmSetCompositionWindow(imc, &comp);

    ImmReleaseContext(x->hwnd, imc);
}

/* ------------------------------ 窗口过程 ------------------------------ */

static LRESULT CALLBACK win32_wndproc(HWND hwnd, UINT msg, WPARAM wparam,
                                      LPARAM lparam)
{
    QLDispWin32 *x = (QLDispWin32 *)(LONG_PTR)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_NCCREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lparam;
        x = (cs != NULL) ? (QLDispWin32 *)cs->lpCreateParams : NULL;
        if (x != NULL) {
            x->hwnd = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)x);
        }
        /*
         * 交给 DefWindowProc：它会用 CREATESTRUCT::lpszName 设置窗口标题。
         * 这里若直接 return TRUE，标题会一直是空的（GetWindowText 读不到）。
         */
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }

    case WM_CREATE:
        return 0;

    case WM_ERASEBKGND:
        return 1;                      /* 背景由常驻 DIB 提供 */

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        if (x != NULL && x->memdc != NULL) {
            const RECT *r = &ps.rcPaint;
            const int w = (int)(r->right - r->left);
            const int h = (int)(r->bottom - r->top);
            if (w > 0 && h > 0)
                (void)BitBlt(dc, r->left, r->top, w, h,
                             x->memdc, r->left, r->top, SRCCOPY);
            x->expose_count++;
        }
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CLOSE:
        if (x != NULL)
            x->closed = 1;
        return 0;

    case WM_DESTROY:
        if (x != NULL)
            x->closed = 1;
        return 0;

    case WM_SIZE: {
        if (x == NULL || !x->ready || wparam == SIZE_MINIMIZED)
            return 0;
        RECT cr;
        if (!GetClientRect(hwnd, &cr))
            return 0;
        const int w = (int)(cr.right - cr.left);
        const int h = (int)(cr.bottom - cr.top);
        if (w <= 0 || h <= 0)
            return 0;
        const ql_coord_t scale = win32_scale_from_dpi(win32_dpi_window(hwnd));
        if (scale != x->base.scale_fx)
            ql_disp_set_scale(&x->base, scale);
        if (w != (int)x->base.width || h != (int)x->base.height) {
            if (win32_rebuild_fb(x, w, h))
                x->resize_pending = 1;
        }
        return 0;
    }

    case WM_DPICHANGED: {
        if (x == NULL)
            return 0;
        const UINT dpi = HIWORD(wparam);
        const RECT *r = (const RECT *)lparam;
        const ql_coord_t scale = win32_scale_from_dpi(dpi);
        if (scale != x->base.scale_fx)
            ql_disp_set_scale(&x->base, scale);
        if (r != NULL)
            (void)SetWindowPos(hwnd, NULL, r->left, r->top,
                               r->right - r->left, r->bottom - r->top,
                               SWP_NOZORDER | SWP_NOACTIVATE);
        x->resize_pending = 1;
        return 0;
    }

    case WM_SETFOCUS:
        if (x != NULL)
            x->focused = 1;
        return 0;

    case WM_KILLFOCUS:
        if (x != NULL) {
            x->focused = 0;
            x->ime_composing = 0;
            x->high_surrogate = 0;
            win32_ime_clear_preedit(x);
        }
        return 0;

    case WM_MOUSEMOVE: {
        if (x == NULL)
            return 0;
        if (!x->tracking_leave) {
            TRACKMOUSEEVENT tme;
            memset(&tme, 0, sizeof(tme));
            tme.cbSize    = sizeof(tme);
            tme.dwFlags   = TME_LEAVE;
            tme.hwndTrack = hwnd;
            if (TrackMouseEvent(&tme))
                x->tracking_leave = 1;
        }
        const int32_t px = ql_win32_css(GET_X_LPARAM(lparam), x->base.scale_fx);
        const int32_t py = ql_win32_css(GET_Y_LPARAM(lparam), x->base.scale_fx);
        if (win32_trace())
            fprintf(stderr, "[win32] move raw=%d,%d css=%d,%d\n",
                    (int)GET_X_LPARAM(lparam), (int)GET_Y_LPARAM(lparam),
                    (int)px, (int)py);
        (void)ql_input_push_move_ex(win32_input(x), px, py, win32_buttons(wparam));
        return 0;
    }

    case WM_MOUSELEAVE:
        if (x != NULL) {
            x->tracking_leave = 0;
            (void)ql_input_push_leave_ex(win32_input(x));
        }
        return 0;

    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP: {
        if (x == NULL)
            return 0;
        int button = QL_BUTTON_LEFT;
        if (msg == WM_MBUTTONDOWN || msg == WM_MBUTTONUP)
            button = QL_BUTTON_MIDDLE;
        else if (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP)
            button = QL_BUTTON_RIGHT;
        const int down = (msg == WM_LBUTTONDOWN || msg == WM_MBUTTONDOWN ||
                          msg == WM_RBUTTONDOWN);
        if (down)
            (void)SetCapture(hwnd);
        else if (GetCapture() == hwnd)
            (void)ReleaseCapture();

        const int32_t px = ql_win32_css(GET_X_LPARAM(lparam), x->base.scale_fx);
        const int32_t py = ql_win32_css(GET_Y_LPARAM(lparam), x->base.scale_fx);
        if (win32_trace())
            fprintf(stderr, "[win32] button msg=%u css=%d,%d down=%d\n",
                    (unsigned)msg, (int)px, (int)py, down);
        (void)ql_input_push_button_ex(win32_input(x), px, py, (uint8_t)button, down);
        return 0;
    }

    case WM_MOUSEWHEEL: {
        if (x == NULL)
            return 0;
        POINT pt;
        pt.x = GET_X_LPARAM(lparam);
        pt.y = GET_Y_LPARAM(lparam);
        (void)ScreenToClient(hwnd, &pt);
        const int delta = (int)(short)HIWORD(wparam);
        x->wheel_acc += delta;
        const int notch = x->wheel_acc / WHEEL_DELTA;
        x->wheel_acc -= notch * WHEEL_DELTA;
        if (notch != 0) {
            const int32_t px = ql_win32_css((int32_t)pt.x, x->base.scale_fx);
            const int32_t py = ql_win32_css((int32_t)pt.y, x->base.scale_fx);
            (void)ql_input_push_wheel_ex(win32_input(x), px, py, 0, -notch);
        }
        return 0;
    }

    case WM_MOUSEHWHEEL: {
        if (x == NULL)
            return 0;
        POINT pt;
        pt.x = GET_X_LPARAM(lparam);
        pt.y = GET_Y_LPARAM(lparam);
        (void)ScreenToClient(hwnd, &pt);
        const int delta = (int)(short)HIWORD(wparam);
        x->hwheel_acc += delta;
        const int notch = x->hwheel_acc / WHEEL_DELTA;
        x->hwheel_acc -= notch * WHEEL_DELTA;
        if (notch != 0) {
            const int32_t px = ql_win32_css((int32_t)pt.x, x->base.scale_fx);
            const int32_t py = ql_win32_css((int32_t)pt.y, x->base.scale_fx);
            (void)ql_input_push_wheel_ex(win32_input(x), px, py, notch, 0);
        }
        return 0;
    }

    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP: {
        if (x == NULL)
            return 0;
        if (win32_ime_composing(x) || wparam == VK_PROCESSKEY)
            return 0;
        const uint32_t key = ql_win32_key_from_vk((UINT)wparam);
        if (key != QL_KEY_NONE) {
            const int down = (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN);
            (void)ql_input_push_key_ex(win32_input(x), key, down, ql_win32_mods());
        }
        return 0;
    }

    case WM_CHAR:
    case WM_SYSCHAR:
        if (x == NULL)
            return 0;
        if (win32_ime_composing(x))
            return 0;
        if (msg == WM_CHAR && wparam != 0)
            win32_push_char(x, (uint32_t)wparam);
        return 0;

    case WM_UNICHAR:
        if (wparam == UNICODE_NOCHAR)
            return TRUE;
        if (x != NULL && !win32_ime_composing(x))
            win32_push_char(x, (uint32_t)wparam);
        return 0;

    case WM_IME_SETCONTEXT:
        /* 组字文本我们自己画；候选窗仍然由系统画。 */
        lparam &= ~(LPARAM)ISC_SHOWUICOMPOSITIONWINDOW;
        return DefWindowProcW(hwnd, msg, wparam, lparam);

    case WM_IME_STARTCOMPOSITION:
        if (x != NULL) {
            x->ime_composing = 1;
            x->high_surrogate = 0;
            win32_ime_clear_preedit(x);
        }
        return 0;

    case WM_IME_COMPOSITION:
        if (x != NULL)
            win32_ime_composition(x, lparam);
        return 0;

    case WM_IME_ENDCOMPOSITION:
        if (x != NULL) {
            x->ime_composing = 0;
            x->high_surrogate = 0;
            win32_ime_clear_preedit(x);
        }
        return 0;

    case WM_IME_CHAR:
        /* 结果串已经在 GCS_RESULTSTR 里提交过，不能再插一遍。 */
        return 0;

    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

/* ------------------------------ 公开 API ------------------------------ */

QLDispDriver *ql_disp_win32_create(const char *title, ql_coord_t width,
                                   ql_coord_t height, QLColorFormat format)
{
    if (width <= 0 || height <= 0) {
        QL_LOGE("win32: invalid size %dx%d", (int)width, (int)height);
        return NULL;
    }

    win32_dpi_init();
    if (!win32_register_class())
        return NULL;

    if (format != QL_COLOR_FORMAT_AUTO && format != QL_COLOR_ARGB8888)
        QL_LOGW("win32: requested %s; GDI window uses ARGB8888",
                ql_disp_format_name((uint8_t)format));

    QLDispWin32 *x = (QLDispWin32 *)ql_mem_calloc(1, sizeof(*x));
    if (x == NULL)
        return NULL;

    x->in = ql_input_default();
    x->ime_x = -1;
    x->ime_y = -1;
    x->ime_h = -1;
    strncpy(x->title, (title != NULL) ? title : "QLGL", sizeof(x->title) - 1);

    const UINT dpi = win32_dpi_system();
    const ql_coord_t scale = win32_scale_from_dpi(dpi);
    int dev_w = win32_dev_len(width, scale);
    int dev_h = win32_dev_len(height, scale);
    if (dev_w < 1) dev_w = 1;
    if (dev_h < 1) dev_h = 1;

    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rc;
    rc.left = 0;
    rc.top = 0;
    rc.right = dev_w;
    rc.bottom = dev_h;
    if (s_dpi.adjust_rect != NULL)
        (void)s_dpi.adjust_rect(&rc, style, FALSE, 0, dpi);
    else
        (void)AdjustWindowRect(&rc, style, FALSE);

    WCHAR wtitle[256];
    win32_utf8_to_wide(x->title, wtitle, (int)QL_ARRAY_SIZE(wtitle));

    HWND hwnd = CreateWindowExW(0, QL_WIN32_CLASS, wtitle, style,
                                CW_USEDEFAULT, CW_USEDEFAULT,
                                rc.right - rc.left, rc.bottom - rc.top,
                                NULL, NULL, GetModuleHandleW(NULL), x);
    if (hwnd == NULL) {
        QL_LOGE("win32: CreateWindowExW failed (%lu)", (unsigned long)GetLastError());
        ql_mem_free(x);
        return NULL;
    }

    x->hwnd = hwnd;
    x->hdc = GetDC(hwnd);
    if (x->hdc == NULL) {
        QL_LOGE("win32: GetDC failed");
        DestroyWindow(hwnd);
        ql_mem_free(x);
        return NULL;
    }

    RECT cr;
    if (!GetClientRect(hwnd, &cr)) {
        QL_LOGE("win32: GetClientRect failed");
        ReleaseDC(hwnd, x->hdc);
        DestroyWindow(hwnd);
        ql_mem_free(x);
        return NULL;
    }
    dev_w = (int)(cr.right - cr.left);
    dev_h = (int)(cr.bottom - cr.top);
    if (dev_w < 1) dev_w = 1;
    if (dev_h < 1) dev_h = 1;

    if (!win32_rebuild_fb(x, dev_w, dev_h)) {
        ReleaseDC(hwnd, x->hdc);
        DestroyWindow(hwnd);
        ql_mem_free(x);
        return NULL;
    }

    if (ql_disp_init_fb(&x->base, x->bits, x->base.stride, (ql_coord_t)dev_w,
                        (ql_coord_t)dev_h, QL_COLOR_ARGB8888, win32_flush) != QL_OK) {
        QL_LOGE("win32: ql_disp_init_fb failed");
        if (x->memdc != NULL) {
            SelectObject(x->memdc, x->oldbmp);
            DeleteDC(x->memdc);
        }
        if (x->bmp != NULL)
            DeleteObject(x->bmp);
        ReleaseDC(hwnd, x->hdc);
        DestroyWindow(hwnd);
        ql_mem_free(x);
        return NULL;
    }
    x->base.user_data  = x;
    x->base.flush_done = win32_flush_done;
    ql_disp_set_scale(&x->base, scale);
    x->ready = 1;

    if (ql_disp_set(&x->base) != QL_OK) {
        QL_LOGE("win32: ql_disp_set failed");
        ql_disp_win32_destroy(&x->base);
        return NULL;
    }

    QL_LOGI("win32: window \"%s\" %dx%d CSS (%.2fx) %s",
            x->title, (int)ql_disp_css_width(&x->base),
            (int)ql_disp_css_height(&x->base),
            (double)scale / (double)QL_SCALE_ONE, "ARGB8888");
    return &x->base;
}

int ql_disp_win32_poll(QLDispDriver *driver)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    if (x == NULL || x->hwnd == NULL || x->closed)
        return 0;

    /*
     * 必须清**整个线程队列**，不能只看本窗口：
     * 输入法 / TrackMouseEvent 等会在线程里挂 WM_TIMER（hwnd 不是 QL 窗口），
     * 按 hwnd 过滤时这条消息永远留队，后面的 MsgWaitForMultipleObjectsEx()
     * 每次都立即返回 → 静止界面也会把一个核跑满。
     * DispatchMessageW 会按 hwnd 路由，其它窗口/IME 的消息各自处理。
     */
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            x->closed = 1;
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return x->closed ? 0 : 1;
}

int ql_disp_win32_wait(QLDispDriver *driver, int timeout_ms)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    if (x == NULL || x->closed)
        return 0;

    const DWORD timeout = (timeout_ms < 0) ? INFINITE : (DWORD)timeout_ms;
    (void)MsgWaitForMultipleObjectsEx(0, NULL, timeout, QS_ALLINPUT,
                                      MWMO_INPUTAVAILABLE);
    return x->closed ? 0 : 1;
}

QLErr ql_disp_win32_resize(QLDispDriver *driver, ql_coord_t width,
                           ql_coord_t height)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    if (x == NULL || x->hwnd == NULL || width <= 0 || height <= 0)
        return QL_ERR_INVAL;

    const UINT dpi = win32_dpi_window(x->hwnd);
    const ql_coord_t scale = win32_scale_from_dpi(dpi);
    int dev_w = win32_dev_len(width, scale);
    int dev_h = win32_dev_len(height, scale);
    if (dev_w < 1) dev_w = 1;
    if (dev_h < 1) dev_h = 1;

    DWORD style = (DWORD)GetWindowLongPtrW(x->hwnd, GWL_STYLE);
    DWORD exstyle = (DWORD)GetWindowLongPtrW(x->hwnd, GWL_EXSTYLE);
    RECT rc;
    rc.left = 0;
    rc.top = 0;
    rc.right = dev_w;
    rc.bottom = dev_h;
    if (s_dpi.adjust_rect != NULL)
        (void)s_dpi.adjust_rect(&rc, style, FALSE, exstyle, dpi);
    else
        (void)AdjustWindowRectEx(&rc, style, FALSE, exstyle);

    if (!SetWindowPos(x->hwnd, NULL, 0, 0, rc.right - rc.left,
                      rc.bottom - rc.top,
                      SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE)) {
        QL_LOGW("win32: SetWindowPos failed (%lu)", (unsigned long)GetLastError());
        return QL_ERR_IO;
    }
    return QL_OK;
}

int ql_disp_win32_resize_pending(QLDispDriver *driver)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    if (x == NULL)
        return 0;
    const int p = x->resize_pending;
    x->resize_pending = 0;
    return p;
}

void ql_disp_win32_set_input(QLDispDriver *driver, QLInput *in)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    if (x != NULL)
        x->in = (in != NULL) ? in : ql_input_default();
}

static void win32_clip_set(const char *utf8, void *user)
{
    QLDispWin32 *x = (QLDispWin32 *)user;
    if (x != NULL)
        (void)ql_win32_clipboard_set(x->hwnd, utf8);
}

static int win32_clip_get(char *buf, size_t cap, void *user)
{
    QLDispWin32 *x = (QLDispWin32 *)user;
    return (x != NULL) ? ql_win32_clipboard_get(x->hwnd, buf, cap) : 0;
}

static const QLUIClipboard s_win32_clip = {
    .set_text = win32_clip_set,
    .get_text = win32_clip_get,
};

void ql_disp_win32_attach_clipboard(QLDispDriver *driver, QLUIRoot *ui)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    if (x == NULL || ui == NULL)
        return;
    ql_ui_set_clipboard(ui, &s_win32_clip, x);
}

void ql_disp_win32_attach_ime(QLDispDriver *driver, QLUIRoot *ui)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    if (x != NULL)
        x->ui = ui;
}

void ql_disp_win32_set_ime_spot(QLDispDriver *driver, ql_coord_t x_,
                                ql_coord_t y, ql_coord_t h)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    if (x == NULL || x->hwnd == NULL)
        return;
    if (x->ime_spot_valid && x_ == x->ime_x && y == x->ime_y && h == x->ime_h)
        return;
    x->ime_x = x_;
    x->ime_y = y;
    x->ime_h = h;
    x->ime_spot_valid = 1;
    win32_ime_set_context(x);
}

void ql_disp_win32_close(QLDispDriver *driver)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    if (x != NULL)
        x->closed = 1;
}

void ql_disp_win32_destroy(QLDispDriver *driver)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    if (x == NULL)
        return;

    ql_disp_unset(driver);

    if (x->memdc != NULL) {
        if (x->oldbmp != NULL)
            SelectObject(x->memdc, x->oldbmp);
        DeleteDC(x->memdc);
        x->memdc = NULL;
    }
    if (x->bmp != NULL) {
        DeleteObject(x->bmp);
        x->bmp = NULL;
    }
    if (x->hdc != NULL && x->hwnd != NULL) {
        ReleaseDC(x->hwnd, x->hdc);
        x->hdc = NULL;
    }
    if (x->hwnd != NULL && IsWindow(x->hwnd))
        DestroyWindow(x->hwnd);
    ql_mem_free(x);
}

const char *ql_disp_win32_title(QLDispDriver *driver)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    return (x != NULL) ? x->title : "";
}

uint32_t ql_disp_win32_expose_count(QLDispDriver *driver)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    return (x != NULL) ? x->expose_count : 0;
}

uint32_t ql_disp_win32_flush_count(QLDispDriver *driver)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    return (x != NULL) ? x->flush_count : 0;
}

void *ql_disp_win32_hwnd(QLDispDriver *driver)
{
    QLDispWin32 *x = (QLDispWin32 *)driver;
    return (x != NULL) ? (void *)x->hwnd : NULL;
}

#endif /* QLGL_ENABLE_WIN32 */
