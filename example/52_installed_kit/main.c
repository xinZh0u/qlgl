/**
 * @file    main.c
 * @brief   源码树外的 qlgl 消费方：只 find_package，不引用 qlgl 源码。
 *
 *   cmake -S example/52_installed_kit -B build52 \
 *         -DCMAKE_PREFIX_PATH=/usr/local
 *   cmake --build build52 -j6
 *   ./build52/installed_kit
 *
 * 两件事同时验证：
 *   1. qlgl::qlkit 已安装、可直接链接，模板里写官方 class 就能 bind；
 *   2. ql_widget_package() 由 qlglConfig.cmake 带入，能用安装后的
 *      qlwidget.py 给本地 packages/pill 生成 manifest。
 */
#include <stdio.h>

#include <qlgl/qlgl.h>
#include <ql_kit.h>
#include "pill_manifest.h"      /* 由 ql_widget_package() 生成 */

#ifndef QL_EX_DIR
#define QL_EX_DIR "example/52_installed_kit"
#endif

static QLWidget *g_toast;
static int       g_auto_hide = 1;
static uint32_t  g_hide_at;

static void on_show(QLWidget *w, const char *event, void *data, void *user)
{
    (void)w;
    (void)event;
    (void)data;
    (void)user;
    (void)ql_widget_set_text(g_toast, "text", "来自安装后的 qlkit");
    (void)ql_widget_set_bool(g_toast, "open", 1);
    g_hide_at = ql_anim_now_ms() + 2000u;
}

static void on_auto(QLWidget *w, const char *event, void *data, void *user)
{
    (void)w;
    (void)event;
    (void)user;
    g_auto_hide = *(const int *)data;
}

static int on_frame(QLUIRoot *ui, QLWindow *win, void *user)
{
    (void)ui;
    (void)win;
    (void)user;
    if (g_auto_hide && g_hide_at != 0 && ql_anim_now_ms() >= g_hide_at) {
        g_hide_at = 0;
        (void)ql_widget_set_bool(g_toast, "open", 0);
        return 1;
    }
    return 0;
}

int main(void)
{
    if (qlgl_init() != QL_OK) {
        fprintf(stderr, "qlgl_init 失败\n");
        return 1;
    }
    if (ql_kit_register_all() != QL_OK) {
        fprintf(stderr, "ql_kit_register_all 失败\n");
        qlgl_shutdown();
        return 1;
    }
    /* 本地的模板型包：只注册 manifest，没有 C 行为 */
    if (qlx_demo_pill_register() != QL_OK) {
        fprintf(stderr, "Pill 包注册失败\n");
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

    QLWidget *btn = ql_widget_bind(ui, "hello");
    QLWidget *sw = ql_widget_bind(ui, "auto");
    g_toast = ql_widget_bind(ui, "toast");
    if (btn == NULL || sw == NULL || g_toast == NULL) {
        fprintf(stderr, "Widget 绑定失败（检查模板 class）\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    (void)ql_widget_set_bool(sw, "checked", 1);
    (void)ql_widget_on(btn, "click", on_show, NULL);
    (void)ql_widget_on(sw, "change", on_auto, NULL);

    QLWindow *win = ql_window_create("Installed Kit", 520, 300, QL_WINDOW_GL);
    if (win == NULL) {
        fprintf(stderr, "建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_widget_reset();
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    ql_window_set_frame_cb(win, on_frame, NULL);
    ql_window_bind_ui(win, ui);
    ql_window_run(win);

    ql_window_destroy(win);
    ql_widget_reset();
    ql_ui_free(ui);
    qlgl_shutdown();
    return 0;
}
