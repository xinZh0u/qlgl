/**
 * @file    test_font_dwrite.c
 * @brief   Windows DirectWrite 字体后端：系统字体加载、中文/拉丁字形、度量与缓存。
 *
 * 只在 Windows + QLGL_ENABLE_DWRITE 构建里真正执行；其它平台只打印 SKIP。
 */
#include "../ql_test.h"

#if defined(QLGL_ENABLE_DWRITE)

static int glyph_has_ink(const QLFont *font, uint32_t cp)
{
    const QLGlyph *g = ql_font_find_glyph(font, cp);
    if (g == NULL || g->box_w == 0 || g->box_h == 0)
        return 0;
    for (int y = 0; y < g->box_h; y++)
        for (int x = 0; x < g->box_w; x++)
            if (ql_font_glyph_alpha(font, g, x, y) != 0)
                return 1;
    return 0;
}

QL_TEST_BEGIN("font_dwrite")

    QL_CHECK_EQ(ql_font_dwrite_available(), 1);
    /* 测试框架统一关了默认字体（改成内置位图），这份测试需要重新装回 DWrite。 */
    QL_CHECK_EQ(ql_font_dwrite_autoload(), 1);

    /* qlgl_init 已把 DirectWrite 装成默认字体；这里直接取 16px 验证。 */
    const QLFont *def = ql_font_default(16);
    QL_CHECK(def != NULL);
    if (def != NULL) {
        QL_CHECK(def->backend != NULL);
        QL_CHECK(def->pixel_size == 16);
        QL_CHECK(def->ascent > 0);
        QL_CHECK(def->descent >= 0);
        QL_CHECK(def->line_height >= def->ascent + def->descent);

        const QLGlyph *a = ql_font_find_glyph(def, 'A');
        QL_CHECK(a != NULL);
        if (a != NULL) {
            QL_CHECK(a->adv_w > 0);
            QL_CHECK_EQ(ql_font_glyph_alpha(def, a, -1, 0), 0);
        }
        QL_CHECK(glyph_has_ink(def, 'A'));

        /* 系统字体必须带中文：微软雅黑 / Segoe UI 回退都应该能画出「中」。 */
        const QLGlyph *zh = ql_font_find_glyph(def, 0x4E2Du);
        QL_CHECK(zh != NULL);
        if (zh != NULL) {
            QL_CHECK(zh->adv_w > 0);
            QL_CHECK(zh->box_w > 0 && zh->box_h > 0);
        }
        QL_CHECK(glyph_has_ink(def, 0x4E2Du));
    }

    /* 按家族名直接加载一个字体，验证公开 API + 销毁路径。 */
    QLFont *segoe = ql_font_dwrite_load_family("Segoe UI", 400, 0, 20);
    QL_CHECK(segoe != NULL);
    if (segoe != NULL) {
        QL_CHECK(segoe->backend != NULL);
        QL_CHECK(segoe->pixel_size == 20);
        QL_CHECK(ql_font_find_glyph(segoe, 'W') != NULL);
        ql_font_destroy(segoe);
    }

    /* 直接打开系统字体文件（TTC 也走同一条路）。没有这个文件就跳过。 */
    {
        const char *ttc = "C:\\Windows\\Fonts\\msyh.ttc";
        FILE *f = fopen(ttc, "rb");
        if (f != NULL) {
            fclose(f);
            QLFont *file_font = ql_font_dwrite_load_file(ttc, 0, 16);
            QL_CHECK(file_font != NULL);
            if (file_font != NULL) {
                QL_CHECK(ql_font_find_glyph(file_font, 'A') != NULL);
                ql_font_destroy(file_font);
            }
        }
    }

    /* 不存在的字族明确失败，不要静默换字体。 */
    QL_CHECK(ql_font_dwrite_load_family("QLGL No Such Family", 400, 0, 16) == NULL);

    /* 不存在的码位返回 NULL（由上层画 .notdef / 替换字符）。 */
    {
        const QLFont *f = ql_font_default(16);
        QL_CHECK(f != NULL);
        if (f != NULL)
            QL_CHECK(ql_font_find_glyph(f, 0x10FFFDu) == NULL);
    }

QL_TEST_END()

#else

QL_TEST_BEGIN("font_dwrite (skipped)");
    printf("  [SKIP] QLGL_ENABLE_DWRITE 未定义\n");
QL_TEST_END()

#endif
