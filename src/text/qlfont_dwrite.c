/**
 * @file    qlfont_dwrite.c
 * @brief   Windows DirectWrite 字体后端：系统字体 + 按需光栅化 + 有序字形缓存。
 *
 * 数据结构与 FreeType 后端相同：每个动态字体一份 glyphs[] / glyph_bitmaps[]，
 * 按 codepoint 升序（保证 ql_font_find_glyph 的二分可用），字形位图是 8bpp 灰度。
 *
 * 光栅化走 DirectWrite 的 glyph run analysis：
 *   - `GetGlyphIndices` 把码位映射到字形下标；
 *   - `GetDesignGlyphMetrics` 给出设计单位下的 advance；
 *   - `CreateGlyphRunAnalysis` + `CreateAlphaTexture(CLEARTYPE_3x1)` 得到
 *     亚像素覆盖率，三个子像素取平均后就是本库要的 8bpp 灰度。
 *
 * 不初始化 COM：实测 `DWriteCreateFactory` 在未 `CoInitialize` 的线程上也能
 * 成功（Windows 10/11），这样不会改变宿主的 apartment 模型。
 */
#include <qlgl/qlgl.h>

#if defined(QLGL_ENABLE_DWRITE)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <dwrite.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define QL_DW_DEFAULT_CACHE 2048
#define QL_DW_NAME_MAX      128

/*
 * 不引用 libuuid 里的 IID_IDWriteFactory（MinGW 的 libdwrite 不带这个符号），
 * 直接写 GUID 常量。
 */
static const GUID ql_IID_IDWriteFactory = {
    0xb859ee5a, 0xd838, 0x4b5b,
    { 0xa2, 0xe8, 0x1a, 0xdc, 0x7d, 0x93, 0xdb, 0x48 }
};

typedef struct {
    IDWriteFontFace *face;
    uint8_t          warned_full;
    char             name[QL_DW_NAME_MAX];
} QLDWFont;

static IDWriteFactory        *s_factory;
static IDWriteFontCollection *s_system_fonts;
static uint32_t               s_cache_limit = QL_DW_DEFAULT_CACHE;

static char s_default_family[QL_DW_NAME_MAX];
static char s_default_file[512];
static int  s_default_face = -1;
static int  s_default_kind;          /* 0 = 无, 1 = 家族, 2 = 文件 */
static char s_mono_family[QL_DW_NAME_MAX];

static const QLGlyph *dw_ensure_glyph(QLFont *font, uint32_t codepoint);
static const QLGlyph *dw_ensure_glyph_id(QLFont *font, uint32_t glyph_id);
static void dw_destroy(QLFont *font);

static const QLFontBackend s_dw_backend = {
    .ensure_glyph = dw_ensure_glyph,
    .ensure_glyph_id = dw_ensure_glyph_id,
    .destroy = dw_destroy,
};

/* ------------------------------ 基础工具 ------------------------------ */

static IDWriteFactory *dw_factory(void)
{
    if (s_factory != NULL)
        return s_factory;

    IUnknown *unknown = NULL;
    const HRESULT hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                                           &ql_IID_IDWriteFactory, &unknown);
    if (FAILED(hr) || unknown == NULL) {
        QL_LOGE("font: DWriteCreateFactory failed (0x%08lx)", (unsigned long)hr);
        if (unknown != NULL)
            unknown->lpVtbl->Release(unknown);
        return NULL;
    }
    s_factory = (IDWriteFactory *)unknown;
    return s_factory;
}

static IDWriteFontCollection *dw_system_fonts(void)
{
    if (s_system_fonts != NULL)
        return s_system_fonts;
    IDWriteFactory *fac = dw_factory();
    if (fac == NULL)
        return NULL;
    if (FAILED(fac->lpVtbl->GetSystemFontCollection(fac, &s_system_fonts, FALSE)) ||
        s_system_fonts == NULL) {
        s_system_fonts = NULL;
        QL_LOGE("font: GetSystemFontCollection failed");
        return NULL;
    }
    return s_system_fonts;
}

static int dw_utf8_to_wide(const char *src, WCHAR *dst, int cap)
{
    if (src == NULL || dst == NULL || cap <= 0)
        return 0;
    dst[0] = 0;
    return MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, cap) > 0;
}

static void dw_set_name(char dst[QL_DW_NAME_MAX], const char *src)
{
    if (src == NULL)
        src = "dwrite";
    size_t n = strlen(src);
    if (n >= QL_DW_NAME_MAX)
        n = QL_DW_NAME_MAX - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static int dw_is_path(const char *s)
{
    if (s == NULL)
        return 0;
    if (strchr(s, '\\') != NULL || strchr(s, '/') != NULL)
        return 1;
    const size_t n = strlen(s);
    return (n > 4 && (strstr(s, ".ttf") != NULL || strstr(s, ".otf") != NULL ||
                      strstr(s, ".ttc") != NULL));
}

static int dw_i8(int v, int *out)
{
    if (v < -128 || v > 127)
        return 0;
    *out = v;
    return 1;
}

/* ------------------------------ 字形缓存 ------------------------------ */

static int grow_cache(QLFont *font)
{
    const uint16_t old_cap = font->glyph_capacity;
    uint16_t new_cap = (uint16_t)((old_cap == 0) ? 128 : old_cap * 2);
    if (new_cap > 8192)
        return 0;

    QLGlyph *new_glyphs = (QLGlyph *)ql_mem_alloc((size_t)new_cap * sizeof(QLGlyph));
    const uint8_t **new_bitmaps =
        (const uint8_t **)ql_mem_alloc((size_t)new_cap * sizeof(uint8_t *));
    if (new_glyphs == NULL || new_bitmaps == NULL) {
        ql_mem_free(new_glyphs);
        ql_mem_free(new_bitmaps);
        return 0;
    }

    if (font->glyphs != NULL && font->glyph_count > 0) {
        memcpy(new_glyphs, font->glyphs, (size_t)font->glyph_count * sizeof(QLGlyph));
        memcpy(new_bitmaps, font->glyph_bitmaps,
               (size_t)font->glyph_count * sizeof(uint8_t *));
    }

    ql_mem_free((void *)font->glyphs);
    ql_mem_free((void *)font->glyph_bitmaps);
    font->glyphs = new_glyphs;
    font->glyph_bitmaps = (const uint8_t *const *)new_bitmaps;
    font->glyph_capacity = new_cap;
    return 1;
}

static const QLGlyph *insert_glyph(QLFont *font, uint32_t codepoint, QLGlyph glyph,
                                   uint8_t *bitmap)
{
    if ((uint32_t)font->glyph_count + 1u > font->glyph_capacity) {
        if (!grow_cache(font))
            return NULL;
    }

    uint32_t lo = 0, hi = font->glyph_count;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2;
        if (font->glyphs[mid].codepoint < codepoint)
            lo = mid + 1;
        else
            hi = mid;
    }

    QLGlyph *dest = (QLGlyph *)(uintptr_t)font->glyphs;
    const uint8_t **bmp_dest = (const uint8_t **)(uintptr_t)font->glyph_bitmaps;

    if (lo < font->glyph_count) {
        memmove(&dest[lo + 1], &dest[lo],
                (size_t)(font->glyph_count - lo) * sizeof(QLGlyph));
        memmove(&bmp_dest[lo + 1], &bmp_dest[lo],
                (size_t)(font->glyph_count - lo) * sizeof(uint8_t *));
    }
    dest[lo] = glyph;
    bmp_dest[lo] = bitmap;
    ((QLFont *)(uintptr_t)font)->glyph_count++;
    return &dest[lo];
}

/* ------------------------------ 字体对象 ------------------------------ */

static QLFont *dw_font_create(IDWriteFontFace *face, int pixel_size, const char *name,
                              int is_bold, int is_italic)
{
    if (face == NULL || pixel_size <= 0) {
        if (face != NULL)
            face->lpVtbl->Release(face);
        return NULL;
    }

    DWRITE_FONT_METRICS fm;
    face->lpVtbl->GetMetrics(face, &fm);
    if (fm.designUnitsPerEm == 0) {
        face->lpVtbl->Release(face);
        return NULL;
    }

    QLDWFont *dw = (QLDWFont *)ql_mem_calloc(1, sizeof(*dw));
    QLFont *font = (QLFont *)ql_mem_calloc(1, sizeof(*font));
    if (dw == NULL || font == NULL) {
        ql_mem_free(dw);
        ql_mem_free(font);
        face->lpVtbl->Release(face);
        return NULL;
    }

    dw->face = face;
    dw_set_name(dw->name, name);

    const float scale = (float)pixel_size / (float)fm.designUnitsPerEm;
    int ascent = (int)((float)fm.ascent * scale + 0.5f);
    int descent = (int)((float)fm.descent * scale + 0.5f);
    int line_gap = (int)((float)fm.lineGap * scale + 0.5f);
    if (ascent < 1) ascent = 1;
    if (descent < 0) descent = 0;
    if (line_gap < 0) line_gap = 0;

    int line_height = ascent + descent + line_gap;
    if (line_height < ascent + descent)
        line_height = ascent + descent;

    font->name = dw->name;
    font->bpp = 8;
    font->ascent = (int16_t)ascent;
    font->descent = (int16_t)descent;
    font->line_height = (int16_t)line_height;
    font->backend = &s_dw_backend;
    font->impl = dw;
    font->pixel_size = (uint16_t)pixel_size;
    font->is_bold = (uint8_t)(is_bold ? 1 : 0);
    font->is_italic = (uint8_t)(is_italic ? 1 : 0);

    (void)dw_ensure_glyph(font, ' ');
    return font;
}

/* ------------------------------ 系统字体选择 ------------------------------ */

static int dw_face_from_family(const char *family, int weight, int italic,
                               IDWriteFontFace **out_face, int *out_bold,
                               int *out_italic)
{
    if (out_face != NULL)
        *out_face = NULL;
    if (out_bold != NULL) *out_bold = 0;
    if (out_italic != NULL) *out_italic = 0;
    if (family == NULL || family[0] == '\0')
        return 0;

    if (dw_factory() == NULL)
        return 0;

    WCHAR wfam[QL_DW_NAME_MAX];
    if (!dw_utf8_to_wide(family, wfam, (int)QL_ARRAY_SIZE(wfam)))
        return 0;

    IDWriteFontCollection *coll = dw_system_fonts();
    IDWriteFontFamily *fam = NULL;
    IDWriteFont *font = NULL;
    IDWriteFontFace *face = NULL;
    int ok = 0;

    if (coll == NULL)
        return 0;

    UINT32 index = 0;
    BOOL exists = FALSE;
    if (FAILED(coll->lpVtbl->FindFamilyName(coll, wfam, &index, &exists)) ||
        !exists)
        goto done;
    if (FAILED(coll->lpVtbl->GetFontFamily(coll, index, &fam)) || fam == NULL)
        goto done;

    const DWRITE_FONT_WEIGHT dw_weight =
        (DWRITE_FONT_WEIGHT)((weight < 1) ? 400 : weight);
    const DWRITE_FONT_STYLE dw_style =
        italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;

    if (FAILED(fam->lpVtbl->GetFirstMatchingFont(fam, dw_weight,
                                                 DWRITE_FONT_STRETCH_NORMAL,
                                                 dw_style, &font)) ||
        font == NULL)
        goto done;

    if (out_bold != NULL)
        *out_bold = (font->lpVtbl->GetWeight(font) >= DWRITE_FONT_WEIGHT_SEMI_BOLD);
    if (out_italic != NULL)
        *out_italic = (font->lpVtbl->GetStyle(font) != DWRITE_FONT_STYLE_NORMAL);

    if (FAILED(font->lpVtbl->CreateFontFace(font, &face)) || face == NULL)
        goto done;

    *out_face = face;
    face = NULL;
    ok = 1;

done:
    if (face != NULL) face->lpVtbl->Release(face);
    if (font != NULL) font->lpVtbl->Release(font);
    if (fam != NULL) fam->lpVtbl->Release(fam);
    return ok;
}

static int dw_face_from_file(const char *path, int face_index,
                             IDWriteFontFace **out_face)
{
    if (out_face != NULL)
        *out_face = NULL;
    if (path == NULL || path[0] == '\0')
        return 0;

    IDWriteFactory *fac = dw_factory();
    if (fac == NULL)
        return 0;

    WCHAR wpath[512];
    if (!dw_utf8_to_wide(path, wpath, (int)QL_ARRAY_SIZE(wpath)))
        return 0;

    IDWriteFontFile *file = NULL;
    IDWriteFontFace *face = NULL;
    int ok = 0;

    if (FAILED(fac->lpVtbl->CreateFontFileReference(fac, wpath, NULL, &file)) ||
        file == NULL)
        return 0;

    const size_t n = strlen(path);
    const int is_ttc = (n > 4 && _stricmp(path + n - 4, ".ttc") == 0);
    const UINT32 index = (face_index < 0) ? 0 : (UINT32)face_index;

    DWRITE_FONT_FACE_TYPE types[2];
    int type_count = 0;
    types[type_count++] = is_ttc ? DWRITE_FONT_FACE_TYPE_TRUETYPE_COLLECTION
                                 : DWRITE_FONT_FACE_TYPE_TRUETYPE;
    if (!is_ttc)
        types[type_count++] = DWRITE_FONT_FACE_TYPE_CFF;

    for (int i = 0; i < type_count && !ok; i++) {
        if (SUCCEEDED(fac->lpVtbl->CreateFontFace(fac, types[i], 1, &file, index,
                                                  DWRITE_FONT_SIMULATIONS_NONE,
                                                  &face)) &&
            face != NULL) {
            *out_face = face;
            face = NULL;
            ok = 1;
        }
    }

    if (face != NULL) face->lpVtbl->Release(face);
    file->lpVtbl->Release(file);
    return ok;
}

static int dw_family_exists(const char *family)
{
    IDWriteFontFace *face = NULL;
    if (!dw_face_from_family(family, 400, 0, &face, NULL, NULL))
        return 0;
    face->lpVtbl->Release(face);
    return 1;
}

QLFont *ql_font_dwrite_load_family(const char *family, int weight, int italic,
                                   int pixel_size)
{
    if (pixel_size <= 0)
        return NULL;

    static const char *const fallback[] = {
        "Microsoft YaHei UI",
        "Microsoft YaHei",
        "Segoe UI",
        "Arial",
    };

    const int use_fallback = (family == NULL || family[0] == '\0');
    const int count = use_fallback ? (int)QL_ARRAY_SIZE(fallback) : 1;
    for (int i = 0; i < count; i++) {
        const char *name = use_fallback ? fallback[i] : family;
        IDWriteFontFace *face = NULL;
        int actual_bold = 0, actual_italic = 0;
        if (!dw_face_from_family(name, weight, italic, &face, &actual_bold,
                                 &actual_italic))
            continue;
        QLFont *font = dw_font_create(face, pixel_size, name, actual_bold,
                                      actual_italic);
        if (font != NULL)
            return font;
    }
    return NULL;
}

QLFont *ql_font_dwrite_load_file(const char *path, int face_index, int pixel_size)
{
    if (path == NULL || path[0] == '\0' || pixel_size <= 0)
        return NULL;

    IDWriteFontFace *face = NULL;
    if (!dw_face_from_file(path, face_index, &face))
        return NULL;

    const char *base = path;
    for (const char *p = path; *p != '\0'; p++)
        if (*p == '\\' || *p == '/')
            base = p + 1;
    return dw_font_create(face, pixel_size, base, 0, 0);
}

/* ------------------------------ 光栅化 ------------------------------ */

static const QLGlyph *dw_rasterize(QLFont *font, uint32_t key, UINT16 glyph_id)
{
    QLDWFont *dw = (QLDWFont *)font->impl;
    IDWriteFactory *fac = dw_factory();
    if (dw == NULL || dw->face == NULL || fac == NULL)
        return NULL;

    if ((uint32_t)font->glyph_count >= s_cache_limit) {
        if (!dw->warned_full) {
            QL_LOGW("font \"%s\": glyph cache full (%u), further glyphs are dropped",
                    font->name != NULL ? font->name : "?", (unsigned)s_cache_limit);
            dw->warned_full = 1;
        }
        return NULL;
    }

    DWRITE_FONT_METRICS fm;
    dw->face->lpVtbl->GetMetrics(dw->face, &fm);
    if (fm.designUnitsPerEm == 0)
        return NULL;

    DWRITE_GLYPH_METRICS gm;
    if (FAILED(dw->face->lpVtbl->GetDesignGlyphMetrics(dw->face, &glyph_id, 1, &gm,
                                                       FALSE)))
        return NULL;

    const float scale = (float)font->pixel_size / (float)fm.designUnitsPerEm;
    float advance = (float)gm.advanceWidth * scale;
    if (advance < 0.0f)
        advance = 0.0f;

    DWRITE_GLYPH_OFFSET offset;
    offset.advanceOffset = 0.0f;
    offset.ascenderOffset = 0.0f;

    DWRITE_GLYPH_RUN run;
    memset(&run, 0, sizeof(run));
    run.fontFace = dw->face;
    run.fontEmSize = (float)font->pixel_size;
    run.glyphCount = 1;
    run.glyphIndices = &glyph_id;
    run.glyphAdvances = &advance;
    run.glyphOffsets = &offset;
    run.isSideways = FALSE;
    run.bidiLevel = 0;

    IDWriteGlyphRunAnalysis *analysis = NULL;
    HRESULT hr = fac->lpVtbl->CreateGlyphRunAnalysis(
        fac, &run, 1.0f, NULL, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
        DWRITE_MEASURING_MODE_NATURAL, 0.0f, 0.0f, &analysis);
    if (FAILED(hr) || analysis == NULL) {
        analysis = NULL;
        hr = fac->lpVtbl->CreateGlyphRunAnalysis(
            fac, &run, 1.0f, NULL, DWRITE_RENDERING_MODE_GDI_CLASSIC,
            DWRITE_MEASURING_MODE_GDI_CLASSIC, 0.0f, 0.0f, &analysis);
    }
    if (FAILED(hr) || analysis == NULL)
        return NULL;

    RECT bounds;
    memset(&bounds, 0, sizeof(bounds));
    hr = analysis->lpVtbl->GetAlphaTextureBounds(analysis,
                                                 DWRITE_TEXTURE_CLEARTYPE_3x1,
                                                 &bounds);
    if (FAILED(hr)) {
        analysis->lpVtbl->Release(analysis);
        return NULL;
    }

    QLGlyph glyph;
    memset(&glyph, 0, sizeof(glyph));
    glyph.codepoint = key;
    glyph.adv_w = (int16_t)(advance + 0.5f);

    int box_w = (int)(bounds.right - bounds.left);
    int box_h = (int)(bounds.bottom - bounds.top);
    if (box_w < 0) box_w = 0;
    if (box_h < 0) box_h = 0;

    uint8_t *bitmap = NULL;
    int ofs_x = 0, ofs_y = 0;
    if (box_w > 0 && box_h > 0) {
        if (box_w > 255 || box_h > 255 ||
            !dw_i8((int)bounds.left, &ofs_x) ||
            !dw_i8((int)bounds.top, &ofs_y)) {
            QL_LOGW("font \"%s\": glyph %u too large/offset out of range",
                    font->name != NULL ? font->name : "?", (unsigned)glyph_id);
            box_w = 0;
            box_h = 0;
        } else {
            const size_t pixels = (size_t)box_w * (size_t)box_h;
            uint8_t *sub = (uint8_t *)ql_mem_alloc(pixels * 3u);
            bitmap = (uint8_t *)ql_mem_alloc(pixels);
            if (sub != NULL && bitmap != NULL) {
                hr = analysis->lpVtbl->CreateAlphaTexture(
                    analysis, DWRITE_TEXTURE_CLEARTYPE_3x1, &bounds, sub,
                    (UINT32)(pixels * 3u));
                if (FAILED(hr)) {
                    ql_mem_free(bitmap);
                    bitmap = NULL;
                    box_w = 0;
                    box_h = 0;
                } else {
                    for (size_t i = 0; i < pixels; i++) {
                        const unsigned a = (unsigned)sub[i * 3u + 0] +
                                           (unsigned)sub[i * 3u + 1] +
                                           (unsigned)sub[i * 3u + 2];
                        bitmap[i] = (uint8_t)((a + 1u) / 3u);
                    }
                }
            } else {
                ql_mem_free(bitmap);
                bitmap = NULL;
                box_w = 0;
                box_h = 0;
            }
            ql_mem_free(sub);
        }
    }

    glyph.box_w = (uint8_t)box_w;
    glyph.box_h = (uint8_t)box_h;
    glyph.ofs_x = (int8_t)ofs_x;
    glyph.ofs_y = (int8_t)ofs_y;

    analysis->lpVtbl->Release(analysis);

    const QLGlyph *inserted = insert_glyph(font, key, glyph, bitmap);
    if (inserted == NULL) {
        ql_mem_free(bitmap);
        return NULL;
    }
    return inserted;
}

static const QLGlyph *dw_ensure_glyph(QLFont *font, uint32_t codepoint)
{
    QLDWFont *dw = (QLDWFont *)font->impl;
    if (dw == NULL || dw->face == NULL)
        return NULL;

    UINT16 glyph_id = 0;
    if (FAILED(dw->face->lpVtbl->GetGlyphIndices(dw->face, &codepoint, 1,
                                                 &glyph_id)) ||
        glyph_id == 0)
        return NULL;
    return dw_rasterize(font, codepoint, glyph_id);
}

static const QLGlyph *dw_ensure_glyph_id(QLFont *font, uint32_t glyph_id)
{
    if (font == NULL || font->impl == NULL)
        return NULL;
    if (glyph_id > 0xFFFFu)
        return NULL;
    return dw_rasterize(font, QL_GLYPH_ID_BASE + glyph_id, (UINT16)glyph_id);
}

static void dw_destroy(QLFont *font)
{
    if (font == NULL)
        return;

    if (font->glyph_bitmaps != NULL) {
        const uint8_t **bm = (const uint8_t **)(uintptr_t)font->glyph_bitmaps;
        for (uint16_t i = 0; i < font->glyph_count; i++)
            ql_mem_free((void *)bm[i]);
        ql_mem_free(bm);
    }
    ql_mem_free((void *)font->glyphs);

    if (font->is_chain_wrapper) {
        ql_mem_free(font);
        return;
    }

    QLDWFont *dw = (QLDWFont *)font->impl;
    if (dw != NULL) {
        if (dw->face != NULL)
            dw->face->lpVtbl->Release(dw->face);
        ql_mem_free(dw);
    }
    ql_mem_free(font);
}

/* ------------------------------ 默认字体配置 ------------------------------ */

static QLFont *default_factory(int pixel_size)
{
    if (s_default_kind == 2)
        return ql_font_dwrite_load_file(s_default_file, s_default_face, pixel_size);
    if (s_default_kind == 1)
        return ql_font_dwrite_load_family(s_default_family, 400, 0, pixel_size);
    return NULL;
}

static QLFont *mono_factory(int pixel_size)
{
    if (s_mono_family[0] == '\0')
        return NULL;
    return ql_font_dwrite_load_family(s_mono_family, 400, 0, pixel_size);
}

int ql_font_dwrite_set_default_family(const char *family)
{
    if (family == NULL || family[0] == '\0')
        return 0;
    if (!dw_family_exists(family))
        return 0;

    dw_set_name(s_default_family, family);
    s_default_file[0] = '\0';
    s_default_face = -1;
    s_default_kind = 1;
    ql_font_set_default_factory(default_factory);
    return 1;
}

int ql_font_dwrite_set_default_file(const char *path, int face_index)
{
    if (path == NULL || path[0] == '\0')
        return 0;

    IDWriteFontFace *face = NULL;
    if (!dw_face_from_file(path, face_index, &face))
        return 0;
    face->lpVtbl->Release(face);

    size_t n = strlen(path);
    if (n >= sizeof(s_default_file))
        n = sizeof(s_default_file) - 1;
    memcpy(s_default_file, path, n);
    s_default_file[n] = '\0';
    s_default_face = face_index;
    s_default_family[0] = '\0';
    s_default_kind = 2;
    ql_font_set_default_factory(default_factory);
    return 1;
}

int ql_font_dwrite_set_mono_family(const char *family)
{
    if (family == NULL || family[0] == '\0')
        return 0;
    if (!dw_family_exists(family))
        return 0;

    dw_set_name(s_mono_family, family);
    ql_font_set_mono_factory(mono_factory);
    return 1;
}

int ql_font_dwrite_autoload(void)
{
    if (dw_factory() == NULL)
        return 0;

    const char *env = getenv("QLGL_FONT");
    if (env != NULL && env[0] != '\0') {
        int ok = 0;
        if (dw_is_path(env)) {
            ok = ql_font_dwrite_set_default_file(env, -1);
            if (!ok)
                QL_LOGW("font: QLGL_FONT=\"%s\" 打不开，改用系统字体", env);
        } else {
            ok = ql_font_dwrite_set_default_family(env);
            if (!ok)
                QL_LOGW("font: QLGL_FONT=\"%s\" 不是系统字体，改用默认候选", env);
        }
    }

    if (s_default_kind == 0) {
        static const char *const candidates[] = {
            "Microsoft YaHei UI",
            "Microsoft YaHei",
            "Segoe UI",
            "Arial",
        };
        for (size_t i = 0; i < QL_ARRAY_SIZE(candidates); i++) {
            if (ql_font_dwrite_set_default_family(candidates[i])) {
                QL_LOGI("font: DirectWrite default family = %s", candidates[i]);
                break;
            }
        }
    }

    if (s_default_kind == 0) {
        QL_LOGE("font: DirectWrite 找不到可用的系统字体");
        return 0;
    }

    if (s_mono_family[0] == '\0') {
        static const char *const mono[] = {
            "Consolas",
            "Cascadia Mono",
            "Courier New",
        };
        for (size_t i = 0; i < QL_ARRAY_SIZE(mono); i++) {
            if (ql_font_dwrite_set_mono_family(mono[i])) {
                QL_LOGI("font: DirectWrite mono family = %s", mono[i]);
                break;
            }
        }
    }

    /*
     * 即使 `s_default_kind` 已经是 1/2（例如测试框架先把 factory 关掉了），
     * 也要把工厂重新挂上，否则 ql_font_default() 会继续用内置位图字体。
     */
    ql_font_set_default_factory(default_factory);
    if (s_mono_family[0] != '\0')
        ql_font_set_mono_factory(mono_factory);
    return 1;
}

void ql_font_dwrite_shutdown(void)
{
    if (s_system_fonts != NULL) {
        s_system_fonts->lpVtbl->Release(s_system_fonts);
        s_system_fonts = NULL;
    }
    if (s_factory != NULL) {
        s_factory->lpVtbl->Release(s_factory);
        s_factory = NULL;
    }
    s_default_kind = 0;
    s_default_family[0] = '\0';
    s_default_file[0] = '\0';
    s_default_face = -1;
    s_mono_family[0] = '\0';
}

int ql_font_dwrite_available(void)
{
    return 1;
}

#endif /* QLGL_ENABLE_DWRITE */
