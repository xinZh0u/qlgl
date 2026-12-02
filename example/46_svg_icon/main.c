/**
 * @file    main.c
 * @brief   SVG 图标：`<img src="*.svg">` + `mask-image` 染色。
 *
 *   ./build/example/example_46_svg_icon
 *
 * 两条路径共用一张资源表：
 *   - 多色 logo 当普通 `<img>` 画；
 *   - 单色 star 同时被 `mask-image: url(star.svg)` 引用，靠 alpha 跟随主题色。
 *
 * SVG 是运行期解码的：`ql_ui_register_image_file()` 读文件、注册资源名，
 * 之后按元素尺寸/DPR 自动重栅格化。
 */
#include <stdio.h>

#include <qlgl/qlgl.h>

#define W 640
#define H 420

int main(void)
{
    if (qlgl_init() != QL_OK)
        return 1;

    QLUIRoot *ui = ql_ui_load_html_file(QL_EX_DIR "/index.html",
                                        QL_EX_DIR "/style.css");
    if (ui == NULL) {
        printf("界面编译失败：%s\n", ql_ui_text_last_error());
        qlgl_shutdown();
        return 1;
    }

    if (ql_ui_register_image_file(ui, "logo.svg",
                                  QL_EX_DIR "/assets/logo.svg") != QL_OK ||
        ql_ui_register_image_file(ui, "star.svg",
                                  QL_EX_DIR "/assets/star.svg") != QL_OK) {
        printf("SVG 加载失败：%s\n",
               ql_image_last_error() != NULL ? ql_image_last_error()
                                             : "本构建可能没有 SVG 支持");
    }

    QLWindow *win = ql_window_create("QLGL · 46 SVG 图标", W, H, QL_WINDOW_GL);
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
