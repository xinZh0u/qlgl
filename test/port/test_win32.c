/**
 * @file    test_win32.c
 * @brief   Windows Win32/GDI 后端验收：开窗、出图、脏区、输入、剪贴板、缩放。
 *
 * 只在 Windows 构建里注册（CMakeLists 里跳过其它平台）。
 * 不需要人盯着窗口：默认隐藏创建，首帧上屏后才 ShowWindow；
 * `--dump` 路径本身对隐藏窗口也成立。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "../ql_test.h"

#if defined(QLGL_ENABLE_WIN32) && QLGL_ENABLE_WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <qlgl/qlwindow.h>
#include <qlgl/qldisp_win32.h>

#include "../../src/port/qlinput_win32.h"
#include "../../src/port/qlclipboard_win32.h"

static int g_clicks;
static void on_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    QL_UNUSED(user);
    g_clicks++;
}

/* 读 P6 PPM：只用于断言尺寸与中心像素 */
static int ppm_load(const char *path, int *out_w, int *out_h,
                    unsigned char **out_px)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
        return 0;
    char magic[3] = { 0 };
    int w = 0, h = 0, maxv = 0;
    if (fscanf(fp, "%2s %d %d %d", magic, &w, &h, &maxv) != 4 ||
        strcmp(magic, "P6") != 0 || w <= 0 || h <= 0 || maxv != 255) {
        fclose(fp);
        return 0;
    }
    /* fscanf 停在 maxval 之后的空白前，吃掉那一个字节 */
    (void)fgetc(fp);
    const size_t bytes = (size_t)w * (size_t)h * 3u;
    unsigned char *px = (unsigned char *)malloc(bytes);
    if (px == NULL) {
        fclose(fp);
        return 0;
    }
    if (fread(px, 1, bytes, fp) != bytes) {
        free(px);
        fclose(fp);
        return 0;
    }
    fclose(fp);
    *out_w = w;
    *out_h = h;
    *out_px = px;
    return 1;
}

static int ppm_pixel(const unsigned char *px, int w, int x, int y,
                     int *r, int *g, int *b)
{
    if (px == NULL || x < 0 || y < 0 || x >= w)
        return 0;
    const unsigned char *p = px + ((size_t)y * (size_t)w + (size_t)x) * 3u;
    *r = p[0];
    *g = p[1];
    *b = p[2];
    return 1;
}

static long lparam_at(HWND hwnd, int css_x, int css_y, ql_coord_t scale)
{
    POINT p;
    p.x = (LONG)ql_scale_len(css_x, scale);
    p.y = (LONG)ql_scale_len(css_y, scale);
    (void)ClientToScreen(hwnd, &p);
    (void)ScreenToClient(hwnd, &p);
    return (long)MAKELPARAM(p.x, p.y);
}

QL_TEST_BEGIN("win32 backend");

static const char kHtml[] =
    "<body id='root'>"
    "<div id='box'>box</div>"
    "<input id='inp'>"
    "</body>";

static const char kCss[] =
    "body{margin:0;height:100%;background:#0969DA;}"
    "#box{position:absolute;left:10px;top:10px;width:60px;height:30px;"
    "background:#FFFFFF;}"
    "#box:hover{background:#FF0000;}"
    "#inp{position:absolute;left:100px;top:100px;width:120px;height:30px;"
    "background:#FFFFFF;color:#000000;font-size:14px;}";

QLUIDoc *doc = ql_ui_load_text(kHtml, kCss);
QL_CHECK(doc != NULL);
if (doc == NULL) {
    printf("  parser: %s\n", ql_ui_text_last_error());
    qlgl_shutdown();
    return 1;
}

QLUIRoot *ui = ql_ui_build(doc);
QL_CHECK(ui != NULL);
if (ui == NULL) {
    ql_ui_doc_free(doc);
    qlgl_shutdown();
    return 1;
}

QLWindow *win = ql_window_create("QLGL Win32 Test", 320, 240, QL_WINDOW_CPU);
QL_CHECK(win != NULL);
if (win == NULL) {
    ql_ui_free(ui);
    ql_ui_doc_free(doc);
    qlgl_shutdown();
    return 1;
}

QL_CHECK_EQ(ql_window_bind_ui(win, ui), QL_OK);

ql_coord_t w = 0, h = 0;
ql_window_size(win, &w, &h);
QL_CHECK(w >= 318 && w <= 322);
QL_CHECK(h >= 238 && h <= 242);

/* 首帧：整屏渲染 + 截图 */
ql_window_render(win);
const char *dump = "test_win32_frame.ppm";
QL_CHECK(ql_window_dump_ppm(win, dump) == 1);

int pw = 0, ph = 0;
unsigned char *px = NULL;
QL_CHECK(ppm_load(dump, &pw, &ph, &px));
if (px != NULL) {
    ql_coord_t dw = 0, dh = 0;
    ql_window_size(win, &dw, &dh);
    const ql_coord_t scale = ql_disp_get() != NULL ? ql_disp_get()->scale_fx : QL_SCALE_ONE;
    /* 设备像素 → CSS px 的取整方向可能因 DPI 舍入差 1，不要求逐像素相等 */
    QL_CHECK((int)ql_unscale_len(pw, scale) == (int)dw ||
             (int)ql_unscale_len_ceil(pw, scale) == (int)dw);
    QL_CHECK((int)ql_unscale_len(ph, scale) == (int)dh ||
             (int)ql_unscale_len_ceil(ph, scale) == (int)dh);

    int r = 0, g = 0, b = 0;
    /* 避开左上角的 box 和 input，取左下方的 body 背景 */
    QL_CHECK(ppm_pixel(px, pw, pw / 8, ph - 10, &r, &g, &b));
    QL_CHECK_EQ(r, 0x09);
    QL_CHECK_EQ(g, 0x69);
    QL_CHECK_EQ(b, 0xDA);
    free(px);
}
remove(dump);

/* 输入：hover 触发脏区局部重绘 */
HWND hwnd = (HWND)ql_disp_win32_hwnd(ql_disp_get());
QL_CHECK(hwnd != NULL);
/* 创建时的标题必须真的写进窗口（WM_NCCREATE 要走 DefWindowProc） */
WCHAR wtitle[128] = { 0 };
QL_CHECK(GetWindowTextW(hwnd, wtitle, 128) > 0);
QL_CHECK(wcscmp(wtitle, L"QLGL Win32 Test") == 0);
const ql_coord_t scale = ql_disp_get() != NULL ? ql_disp_get()->scale_fx : QL_SCALE_ONE;
const uint32_t flush0 = ql_disp_win32_flush_count(ql_disp_get());



QL_CHECK(PostMessageW(hwnd, WM_MOUSEMOVE, 0,
                      (LPARAM)lparam_at(hwnd, 30, 20, scale)) != 0);
for (int i = 0; i < 8; i++)
    (void)ql_window_poll(win);
QL_CHECK(ql_disp_win32_flush_count(ql_disp_get()) > flush0);

/* 点击：节点回调只触发一次 */
QLUINodeRT *box = ql_ui_find_by_id(ui, "box");
QL_CHECK(box != NULL);
if (box != NULL)
    QL_CHECK_EQ(ql_ui_set_node_click_cb(ui, box, on_click, NULL), QL_OK);
g_clicks = 0;
QL_CHECK(PostMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON,
                      (LPARAM)lparam_at(hwnd, 30, 20, scale)) != 0);
QL_CHECK(PostMessageW(hwnd, WM_LBUTTONUP, 0,
                      (LPARAM)lparam_at(hwnd, 30, 20, scale)) != 0);
for (int i = 0; i < 8; i++)
    (void)ql_window_poll(win);
QL_CHECK_EQ(g_clicks, 1);

/* 键盘：点进 <input>，WM_CHAR 进值，退格删掉 */
QLUINodeRT *inp = ql_ui_find_by_id(ui, "inp");
QL_CHECK(inp != NULL);
if (inp != NULL) {
    QL_CHECK(PostMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON,
                          (LPARAM)lparam_at(hwnd, 110, 110, scale)) != 0);
    QL_CHECK(PostMessageW(hwnd, WM_LBUTTONUP, 0,
                          (LPARAM)lparam_at(hwnd, 110, 110, scale)) != 0);
    QL_CHECK(PostMessageW(hwnd, WM_CHAR, 'a', 0) != 0);
    for (int i = 0; i < 8; i++)
        (void)ql_window_poll(win);
    QL_CHECK_STR(ql_ui_input_value(ui, inp), "a");

    QL_CHECK(PostMessageW(hwnd, WM_KEYDOWN, VK_BACK, 0) != 0);
    QL_CHECK(PostMessageW(hwnd, WM_KEYUP, VK_BACK, 0) != 0);
    for (int i = 0; i < 8; i++)
        (void)ql_window_poll(win);
    QL_CHECK_STR(ql_ui_input_value(ui, inp), "");
}

/* WM_PAINT 从常驻 DIB 补画：计数增加，画面不要求重绘 */
const uint32_t expose0 = ql_disp_win32_expose_count(ql_disp_get());
QL_CHECK(InvalidateRect(hwnd, NULL, TRUE) != 0);
for (int i = 0; i < 4; i++)
    (void)ql_window_poll(win);
QL_CHECK(ql_disp_win32_expose_count(ql_disp_get()) > expose0);

/* 剪贴板：UTF-8 往返 */
char clip[64];
QL_CHECK(ql_win32_clipboard_set(hwnd, "\xE4\xBD\xA0\xE5\xA5\xBD") == 1);
QL_CHECK(ql_win32_clipboard_get(hwnd, clip, sizeof(clip)) == 1);
QL_CHECK_STR(clip, "\xE4\xBD\xA0\xE5\xA5\xBD");

/* UTF-16 代理对与光标换算 */
{
    char u8[16];
    const WCHAR emoji[] = { (WCHAR)0xD83D, (WCHAR)0xDE00, 0 };
    QL_CHECK_EQ(ql_win32_utf16_to_utf8(emoji, -1, u8, sizeof(u8)), 4);
    QL_CHECK_EQ((unsigned char)u8[0], 0xF0);
    QL_CHECK_EQ((unsigned char)u8[1], 0x9F);
    QL_CHECK_EQ((unsigned char)u8[2], 0x98);
    QL_CHECK_EQ((unsigned char)u8[3], 0x80);

    const WCHAR lone[] = { (WCHAR)0xD83D, 0 };
    QL_CHECK_EQ(ql_win32_utf16_to_utf8(lone, -1, u8, sizeof(u8)), 3);

    QL_CHECK_EQ(ql_win32_utf16_caret_to_cp(emoji, 2, 2), 1);
    QL_CHECK_EQ(ql_win32_utf16_caret_to_cp(emoji, 2, 1), 1);
}

/* VK 映射 */
QL_CHECK_EQ(ql_win32_key_from_vk(VK_LEFT), QL_KEY_LEFT);
QL_CHECK_EQ(ql_win32_key_from_vk(VK_F1), QL_KEY_F1);
QL_CHECK_EQ(ql_win32_key_from_vk('A'), 'a');
QL_CHECK_EQ(ql_win32_key_from_vk('0'), '0');
QL_CHECK_EQ(ql_win32_key_from_vk(VK_OEM_1), QL_KEY_NONE);

/*
 * 线程队列里属于其它窗口的消息也必须清掉：
 * 旧实现按 QL hwnd 过滤 PeekMessage，输入法留下的 WM_TIMER 会永远滞留，
 * 后面的 MsgWaitForMultipleObjectsEx() 每次都立即返回 → 静止界面忙等 100%。
 */
{
    HWND dummy = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 1, 1, NULL, NULL,
                                 NULL, NULL);
    QL_CHECK(dummy != NULL);
    if (dummy != NULL) {
        QL_CHECK(PostMessageW(dummy, WM_APP + 1, 0, 0) != 0);
        (void)ql_window_poll(win);
        MSG m;
        QL_CHECK(PeekMessageW(&m, dummy, WM_APP + 1, WM_APP + 1, PM_REMOVE) == 0);
        (void)DestroyWindow(dummy);
    }
}

/* 缩放：异步 SetWindowPos -> WM_SIZE -> resize_pending -> 重排 */
QL_CHECK_EQ(ql_window_resize(win, 400, 300), QL_OK);
for (int i = 0; i < 32; i++)
    (void)ql_window_poll(win);
ql_window_size(win, &w, &h);
QL_CHECK(w >= 398 && w <= 402);
QL_CHECK(h >= 298 && h <= 302);

/*
 * 整帧重绘不能被上一帧的局部裁剪困住。
 * 先制造一个小脏区（hover），再换一整页背景色；远离脏区的像素也必须变。
 * 回归：Win32 CPU 路径换主题时只有上半部分变色。
 */
QL_CHECK(PostMessageW(hwnd, WM_MOUSEMOVE, 0,
                      (LPARAM)lparam_at(hwnd, 110, 110, scale)) != 0);
for (int i = 0; i < 4; i++)
    (void)ql_window_poll(win);
QL_CHECK(PostMessageW(hwnd, WM_MOUSEMOVE, 0,
                      (LPARAM)lparam_at(hwnd, 30, 20, scale)) != 0);
for (int i = 0; i < 4; i++)
    (void)ql_window_poll(win);

static const char kHtml2[] = "<body id='root'></body>";
static const char kCss2[] =
    "body{margin:0;height:100%;background:#00C853;}";
QLUIDoc *doc2 = ql_ui_load_text(kHtml2, kCss2);
QL_CHECK(doc2 != NULL);
QLUIRoot *ui2 = (doc2 != NULL) ? ql_ui_build(doc2) : NULL;
QL_CHECK(ui2 != NULL);
if (ui2 != NULL) {
    QL_CHECK_EQ(ql_window_set_ui(win, ui2), QL_OK);
    (void)ql_window_poll(win);
    QLDispDriver *disp2 = ql_disp_get();
    QL_CHECK(disp2 != NULL && disp2->framebuffer != NULL);
    const int px = disp2->width - 5;
    const int py = disp2->height - 5;
    const uint8_t *p = (const uint8_t *)disp2->framebuffer +
                       (size_t)py * disp2->stride + (size_t)px * 4u;
    QL_CHECK(p[1] > 0xB0);                /* G */
    QL_CHECK(p[2] < 0x20);                /* R */
    QL_CHECK(p[0] > 0x20 && p[0] < 0x80); /* B */
}

/* 关闭：WM_CLOSE -> poll 返回 0 */
QL_CHECK(PostMessageW(hwnd, WM_CLOSE, 0, 0) != 0);
QL_CHECK_EQ(ql_window_poll(win), 0);

ql_window_destroy(win);
ql_ui_free(ui2);
ql_ui_doc_free(doc2);
ql_ui_free(ui);
ql_ui_doc_free(doc);

QL_TEST_END();

#else

QL_TEST_BEGIN("win32 backend (skipped)");
printf("  [SKIP] QLGL_ENABLE_WIN32 未定义\n");
QL_TEST_END();

#endif
