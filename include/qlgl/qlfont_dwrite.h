/**
 * @file    qlfont_dwrite.h
 * @brief   Windows DirectWrite 字体后端（可选；Windows 上的默认字体实现）。
 *
 * 和 FreeType 后端一样，按需把字形光栅化成 8bpp 灰度位图，缓存在
 * `QLFont.glyphs / glyph_bitmaps` 里。区别是不依赖外部库：
 *   - 字体来自系统字体集合（微软雅黑 / Segoe UI / Consolas …）；
 *   - 也支持直接打开 .ttf/.otf/.ttc 文件；
 *   - 字形位置/度量由 DirectWrite 的 glyph run analysis 给出。
 *
 * 用法：
 *     if (ql_font_dwrite_available()) {
 *         QLFont *f = ql_font_dwrite_load_family("Microsoft YaHei", 400, 0, 16);
 *     }
 *
 * 边界：`@font-face` / 自定义 `font-family` 文本栈仍由 FreeType 后端提供；
 * DirectWrite 负责默认字体、等宽字体和直接打开字体文件。
 *
 * 编译期由 CMake 定义 `QLGL_ENABLE_DWRITE`；非 Windows 构建本节不参与编译。
 */
#ifndef QLGL_FONT_DWRITE_H
#define QLGL_FONT_DWRITE_H

#include "qlgl.h"

#if defined(QLGL_ENABLE_DWRITE)

/* 后端是否可用（这份构建是否编了 DirectWrite） */
int ql_font_dwrite_available(void);

/*
 * 按系统字族取字体。family 为空时使用默认候选（微软雅黑 → Segoe UI → Arial）。
 * weight 是 CSS 字重（100..900，400 = 常规，700 = 粗体）；italic 非 0 = 斜体。
 * 返回的 QLFont 需要 `ql_font_destroy()` 释放；失败返回 NULL。
 */
QLFont *ql_font_dwrite_load_family(const char *family, int weight, int italic,
                                   int pixel_size);

/* 直接打开字体文件（.ttf/.otf/.ttc）；face_index < 0 = 0 号字面。 */
QLFont *ql_font_dwrite_load_file(const char *path, int face_index, int pixel_size);

/*
 * 设置"默认字体"（ql_font_default 用）与"等宽字体"（ql_font_mono 用）。
 * family 为空 / 找不到时返回 0，旧设置保持不变。
 */
int ql_font_dwrite_set_default_family(const char *family);
int ql_font_dwrite_set_default_file(const char *path, int face_index);
int ql_font_dwrite_set_mono_family(const char *family);

/*
 * `qlgl_init()` 调用：优先读 `QLGL_FONT`（路径或家族名），否则按
 * 微软雅黑 → Segoe UI → Arial 找一份；成功返回 1。
 */
int ql_font_dwrite_autoload(void);

/* `qlgl_shutdown()` 调用：释放 DirectWrite 工厂（字体对象由字体缓存先释放）。 */
void ql_font_dwrite_shutdown(void);

#else /* !QLGL_ENABLE_DWRITE */

static inline int ql_font_dwrite_available(void) { return 0; }

#endif /* QLGL_ENABLE_DWRITE */

#endif /* QLGL_FONT_DWRITE_H */
