/**
 * @file    main.c
 * @brief   第三方 Widget 包示例：评分（★）。
 *
 *   ./build/example/example_50_third_party_widget
 *
 * 这个控件**不在 core，也不在官方 Kit**：
 *   packages/rating/manifest.json → ql_widget_package() → C 表 + register()
 *   packages/rating/rating.c      → QLWidgetBehavior
 * 应用侧只写通用 API，和官方控件完全一样。
 */
#include <stdio.h>
#include <string.h>

#include <qlgl/qlgl.h>
#include "rating_manifest.h"

#ifndef QL_EX_DIR
#define QL_EX_DIR "example/50_third_party_widget"
#endif

static QLUIRoot   *g_ui;
static QLUINodeRT *g_label;
static char        g_msg[96];

static void set_label(const char *text)
{
    if (g_ui != NULL && g_label != NULL)
        (void)ql_ui_set_text_copy(g_ui, g_label, text);
}

static void on_rating(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    const int v = *(const int *)data;
    snprintf(g_msg, sizeof(g_msg), "第三方评分 → %d / 5", v);
    set_label(g_msg);
}

int main(void)
{
    if (qlgl_init() != QL_OK) {
        fprintf(stderr, "qlgl_init 失败\n");
        return 1;
    }

    /* 只注册这个第三方包；没有 ql_kit_register_all() */
    if (qlx_demo_rating_register() != QL_OK) {
        fprintf(stderr, "第三方 Widget 注册失败\n");
        qlgl_shutdown();
        return 1;
    }

    QLUIRoot *ui = ql_ui_load_html_file(QL_EX_DIR "/index.html",
                                       QL_EX_DIR "/style.css");
    if (ui == NULL) {
        fprintf(stderr, "界面载入失败：%s\n", ql_ui_text_last_error());
        qlgl_shutdown();
        return 1;
    }
    g_ui = ui;
    g_label = ql_ui_find_by_id(ui, "rating-label");

    QLWidget *rating = ql_widget_bind(ui, "rating");
    if (rating == NULL) {
        fprintf(stderr, "绑定失败：检查 .qlx-rating 模板\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    (void)ql_widget_set_int(rating, "value", 3);
    set_label("3 / 5");
    (void)ql_widget_on(rating, "change", on_rating, NULL);

    QLWindow *win = ql_window_create("Third-party Widget", 480, 320,
                                     QL_WINDOW_GL);
    if (win == NULL) {
        fprintf(stderr, "建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_widget_destroy(rating);
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    ql_window_bind_ui(win, ui);
    ql_window_run(win);

    ql_window_destroy(win);
    ql_widget_destroy(rating);
    ql_ui_free(ui);
    qlgl_shutdown();
    return 0;
}
