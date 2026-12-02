/**
 * @file    main.c
 * @brief   换皮肤：同一份 HTML，换一份 CSS 重新编译。
 *
 *   ./build/example/example_06_theme              # 默认浅色
 *   ./build/example/example_06_theme dark.css     # 换一套外观
 *
 * 目录里的文件：
 *   index.html            结构（三套皮肤共用，一个字都不改）
 *   dark/light/warm.css   三套外观
 *
 * 这是"运行期编译"最实用的场景：界面结构不变，只是外观变。
 * 换皮肤就是换一个 CSS 文件，再 `ql_ui_load_html_file()` 一次。
 */
#include <stdio.h>

#include <qlgl/qlgl.h>

#define W 260
#define H 140

int main(int argc, char **argv)
{
    const char *css = (argc > 1) ? argv[1] : "light.css";
    char path[1024];

    if (css[0] == '/')
        snprintf(path, sizeof(path), "%s", css);
    else
        snprintf(path, sizeof(path), "%s/%s", QL_EX_DIR, css);

    if (qlgl_init() != QL_OK)
        return 1;

    QLUIRoot *ui = ql_ui_load_html_file(QL_EX_DIR "/index.html", path);
    if (ui == NULL) {
        printf("界面编译失败：%s\n", ql_ui_text_last_error());
        qlgl_shutdown();
        return 1;
    }

    QLWindow *win = ql_window_create("QLGL · 06 theme", W, H, QL_WINDOW_GL);
    if (win == NULL) {
        printf("建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    ql_window_bind_ui(win, ui);
    const int rc = ql_window_run(win);

    ql_window_destroy(win);
    ql_ui_free(ui);
    qlgl_shutdown();
    return rc;
}
