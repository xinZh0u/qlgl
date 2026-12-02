/**
 * @file    qlgl.c
 * @brief   库初始化：按生成表注册内置类，并校验 id 与枚举一致。
 */
#include <stdarg.h>
#include <stdio.h>

#include <qlgl/qlgl.h>

/* 由 qlgen 生成 */
extern const QLBuiltinClass ql_builtin_class_table[];
extern const uint16_t ql_builtin_class_count;

void ql_class_reset(void);

static int s_initialized;

const char *qlgl_version(void)
{
    return "0.1.0";
}

void ql_log(int level, const char *fmt, ...)
{
    if (level > QL_CFG_LOG_LEVEL || fmt == NULL)
        return;

    static const char *const tags[] = { "NONE", "ERROR", "WARN", "INFO", "DEBUG" };
    const char *tag = ((unsigned)level < QL_ARRAY_SIZE(tags)) ? tags[level] : "?";

    va_list args;
    va_start(args, fmt);
    fprintf(stderr, "[QLGL][%s] ", tag);
    vfprintf(stderr, fmt, args);
    fputc('\n', stderr);
    va_end(args);
}

QLErr qlgl_init(void)
{
    if (s_initialized)
        return QL_OK;

    if (ql_builtin_class_count == 0)
        return QL_ERR_NOT_INIT;

    ql_mem_reset_stats();
    ql_event_pool_init();
    ql_input_reset();
    ql_anim_reset();
    ql_class_reset();

    for (uint16_t i = 0; i < ql_builtin_class_count; i++) {
        const QLBuiltinClass *entry = &ql_builtin_class_table[i];
        QLType type = ql_class_register(entry->klass, entry->parent_type, entry->setup);

        if (type == QL_TYPE_NONE) {
            QL_LOGE("qlgl_init: failed to register %s", entry->name);
            return QL_ERR_INVAL;
        }
        if (type != entry->type) {
            QL_LOGE("qlgl_init: type id mismatch for %s (got %u, expected %u); "
                    "please rerun tools/qlgen",
                    entry->name, (unsigned)type, (unsigned)entry->type);
            return QL_ERR_INVAL;
        }
    }

    s_initialized = 1;
    /*
     * 图像后端按编译能力自动挂：应用不再写
     *     #if QL_FEAT_IMG_LIBJPEG
     *     ql_image_set_platform_backend(ql_image_backend_libjpeg());
     *     #endif
     * 已有后端（应用自己指定）不会被覆盖。
     */
    ql_image_backend_auto_init();
#if defined(QLGL_ENABLE_DWRITE)
    /*
     * Windows：DirectWrite 是默认字体实现（系统自带微软雅黑/Segoe UI）。
     * 只有它完全不可用时才退回 FreeType（如果这份构建也带了 FreeType）。
     */
    if (!ql_font_dwrite_autoload()) {
        QL_LOGW("font: DirectWrite autoload failed; trying FreeType fallback");
#if defined(QLGL_ENABLE_FREETYPE)
        ql_font_autoload_system();
#endif
    }
#elif defined(QLGL_ENABLE_FREETYPE)
    /* 桌面：没有指定字体时找一份系统字体；MCU 构建不会进这里 */
    ql_font_autoload_system();
#endif
#if QL_FEAT_IMG_SVG_THORVG
    /*
     * SVG <text>：ThorVG 需要单独加载字体。默认字体可用时延迟挂上
     * （第一次真正解码 SVG 才加载；没有默认字体也不影响其它 SVG）。
     */
    {
        const char *font = ql_font_default_file();
        if (font != NULL)
            ql_image_svg_set_default_font(font);
    }
#endif
    QL_LOGI("QLGL %s ready, %u builtin classes", qlgl_version(),
            (unsigned)ql_builtin_class_count);
    return QL_OK;
}

void qlgl_shutdown(void)
{
    /*
     * 顺序要紧：整形句柄引用字形面 → 先放整形缓存；字体注册表里的字体
     * 引用 FreeType face → 再放注册表；最后才放默认字体缓存。
     */
    ql_text_shape_reset();
#if QL_FEAT_CSS_FONT_STACK
    ql_font_family_reset();
#endif
    ql_font_reset_defaults();
#if defined(QLGL_ENABLE_DWRITE)
    ql_font_dwrite_shutdown();
#endif
    ql_event_pool_init();
    ql_input_reset();
    ql_anim_reset();
    ql_class_reset();
    /* 下次 qlgl_init() 重新按编译能力挂后端 */
    ql_image_set_platform_backend(NULL);
    ql_mem_reset_stats();
    s_initialized = 0;
}
