/**
 * @file    qlfont_noft.c
 * @brief   没有 FreeType 时的字体 API 占位：保持函数符号存在。
 *
 * 只实现 `ql_font_set_default_file()`：测试/例程会无条件调它来固定位图字体，
 * 没有 FreeType 的构建不该因此编不过。其余 `qlfont_ft.h` 里的 API 仍然只在
 * `QLGL_ENABLE_FREETYPE` 下声明（真正用矢量字体的代码必须编译期裁掉）。
 */
#include <qlgl/qlgl.h>

#if !defined(QLGL_ENABLE_FREETYPE)

int ql_font_set_default_file(const char *path, int face_index)
{
    QL_UNUSED(path);
    QL_UNUSED(face_index);
    return 0;      /* 没有 FreeType：加载失败，调用方继续用内置位图字体 */
}

const char *ql_font_default_file(void)
{
    /* DirectWrite 的默认字体是系统字族，不是文件路径。 */
    return NULL;
}

#endif /* !QLGL_ENABLE_FREETYPE */
