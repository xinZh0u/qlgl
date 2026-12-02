/**
 * @file    qldisp_win32.h
 * @brief   Windows Win32 窗口显示后端（GDI / DIB 直绘）。
 *
 * 渲染器直接写 `CreateDIBSection` 的像素内存，`flush` 时用 `BitBlt`
 * 只把脏矩形推到窗口。像素格式固定为 `QL_COLOR_ARGB8888`（内存里是 BGRA，
 * 与 GDI 的 32bpp `BI_RGB` 逐字节兼容）。
 *
 * 用法与 X11 后端一致：
 *
 *     QLDispDriver *d = ql_disp_win32_create("QLGL Demo", 320, 240,
 *                                            QL_COLOR_FORMAT_AUTO);
 *     if (d == NULL) { 无窗口环境，降级到内存驱动 }
 *     QLCanvas cv;
 *     ql_canvas_from_disp(&cv, d);
 *     while (ql_disp_win32_poll(d)) {
 *         ql_input_dispatch();
 *         ql_ui_render_canvas(ui, &cv);
 *     }
 *     ql_disp_win32_destroy(d);
 *
 * 编译期由 CMake 定义 `QLGL_ENABLE_WIN32`；非 Windows 构建本节不参与编译。
 */
#ifndef QLGL_DISP_WIN32_H
#define QLGL_DISP_WIN32_H

#include "qlgl.h"
#include "qldisp.h"

#if defined(QLGL_ENABLE_WIN32)

/* title 可为 NULL（默认 "QLGL"）。成功后驱动已是活动显示。 */
QLDispDriver *ql_disp_win32_create(const char *title, ql_coord_t width,
                                   ql_coord_t height, QLColorFormat format);

/* 处理挂起事件并返回是否继续：1 = 继续，0 = 窗口已关闭 */
int ql_disp_win32_poll(QLDispDriver *driver);

/* 阻塞等事件或超时（毫秒）；返回 1 = 继续，0 = 已关闭 */
int ql_disp_win32_wait(QLDispDriver *driver, int timeout_ms);

/* 请求窗口尺寸（CSS px，异步）；WM_SIZE 里重建 DIB 并置 resize_pending */
QLErr ql_disp_win32_resize(QLDispDriver *driver, ql_coord_t width,
                           ql_coord_t height);

/*
 * 尺寸/缩放变过没有（取一次清零）。返回 1 时调用方必须：
 *
 *     ql_canvas_from_disp(&canvas, driver);   // 重新取一份
 *     ql_ui_layout(ui, ql_disp_css_width(driver), ql_disp_css_height(driver));
 */
int ql_disp_win32_resize_pending(QLDispDriver *driver);

/* 绑定每窗口输入实例（多窗口）；NULL = 进程默认 */
void ql_disp_win32_set_input(QLDispDriver *driver, QLInput *in);

/* 把系统剪贴板（CF_UNICODETEXT）接到界面（Ctrl+C/V） */
void ql_disp_win32_attach_clipboard(QLDispDriver *driver, QLUIRoot *ui);

/* 把 WM_IME_* 的组字文本接到界面（画在输入框里） */
void ql_disp_win32_attach_ime(QLDispDriver *driver, QLUIRoot *ui);

/*
 * 告诉输入法光标位置（候选窗/组字窗定位）。x/y/h 是 CSS px、客户区坐标。
 * 值没变时不发 Win32 调用。
 */
void ql_disp_win32_set_ime_spot(QLDispDriver *driver, ql_coord_t x,
                                ql_coord_t y, ql_coord_t h);

void ql_disp_win32_destroy(QLDispDriver *driver);

/* 请求关闭窗口：下一次 poll 返回 0 */
void ql_disp_win32_close(QLDispDriver *driver);

/* 窗口名（调试用），未创建返回 "" */
const char *ql_disp_win32_title(QLDispDriver *driver);

/* 已经处理过的 WM_PAINT 次数，测试/调试用 */
uint32_t ql_disp_win32_expose_count(QLDispDriver *driver);

/* 已经执行的 BitBlt 次数，测试/调试用 */
uint32_t ql_disp_win32_flush_count(QLDispDriver *driver);

/* 原生窗口句柄（HWND），测试/嵌入用；CPU 之外的后端没有意义 */
void *ql_disp_win32_hwnd(QLDispDriver *driver);

#endif /* QLGL_ENABLE_WIN32 */

#endif /* QLGL_DISP_WIN32_H */
