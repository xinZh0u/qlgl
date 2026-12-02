/**
 * @file    main.c
 * @brief   M1 最小 Kit 示例：Checkbox / Radio / Textarea / List /
 *          Progress / IconButton / Tooltip / Card / Badge / Divider / Spinner。
 *
 *   ./build/example/example_49_m1_kit
 */
#include <stdio.h>
#include <string.h>

#include <qlgl/qlgl.h>
#include "ql_kit.h"

#ifndef QL_EX_DIR
#define QL_EX_DIR "example/49_m1_kit"
#endif

static QLUIRoot   *g_ui;
static QLUINodeRT *g_log;
static QLWidget   *g_pg;
static char        g_msg[128];

static void set_log(const char *text)
{
    if (g_ui != NULL && g_log != NULL)
        (void)ql_ui_set_text_copy(g_ui, g_log, text);
}

static void on_check(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    snprintf(g_msg, sizeof(g_msg), "记住我 → %s",
             (*(const int *)data) ? "开" : "关");
    set_log(g_msg);
}

static void on_radio(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    snprintf(g_msg, sizeof(g_msg), "主题 → %s",
             (const char *)user);
    (void)data;
    set_log(g_msg);
}

static void on_note(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    snprintf(g_msg, sizeof(g_msg), "备注 → %s", (const char *)data);
    set_log(g_msg);
}

static void on_list(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(user);
    snprintf(g_msg, sizeof(g_msg), "列表 → 第 %d 项（%s）",
             *(const int *)data + 1, event);
    set_log(g_msg);
}

static void on_plus(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    QL_UNUSED(user);
    int v = 0;
    (void)ql_widget_get_int(g_pg, "value", &v);
    v = (v >= 100) ? 0 : v + 10;
    (void)ql_widget_set_int(g_pg, "value", v);
    snprintf(g_msg, sizeof(g_msg), "进度 → %d", v);
    set_log(g_msg);
}

int main(void)
{
    if (qlgl_init() != QL_OK) {
        fprintf(stderr, "qlgl_init 失败\n");
        return 1;
    }
    if (ql_kit_register_all() != QL_OK) {
        fprintf(stderr, "Widget Kit 注册失败\n");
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
    g_log = ql_ui_find_by_id(ui, "log");

    QLWidget *check = ql_widget_bind(ui, "cb");
    QLWidget *light = ql_widget_bind(ui, "r-light");
    QLWidget *dark = ql_widget_bind(ui, "r-dark");
    QLWidget *note = ql_widget_bind(ui, "ta");
    QLWidget *list = ql_widget_bind(ui, "list");
    QLWidget *pg = ql_widget_bind(ui, "pg");
    QLWidget *plus = ql_widget_bind(ui, "ib");
    QLWidget *tip = ql_widget_bind(ui, "tip");
    g_pg = pg;
    if (check == NULL || light == NULL || dark == NULL || note == NULL ||
        list == NULL || pg == NULL || plus == NULL || tip == NULL) {
        fprintf(stderr, "Widget 绑定失败（检查模板 class）\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    (void)ql_widget_set_bool(check, "checked", 1);
    (void)ql_widget_set_bool(light, "checked", 1);
    (void)ql_widget_set_int(pg, "value", 30);
    (void)ql_widget_set_int(list, "selected", 0);
    (void)ql_widget_set_text(tip, "text", "hover 显示，移开隐藏");

    (void)ql_widget_on(check, "change", on_check, NULL);
    (void)ql_widget_on(light, "change", on_radio, (void *)"浅色");
    (void)ql_widget_on(dark, "change", on_radio, (void *)"深色");
    (void)ql_widget_on(note, "change", on_note, NULL);
    (void)ql_widget_on(list, "change", on_list, NULL);
    (void)ql_widget_on(list, "activate", on_list, NULL);
    (void)ql_widget_on(plus, "click", on_plus, NULL);

    QLWindow *win = ql_window_create("M1 Kit", 560, 460, QL_WINDOW_GL);
    if (win == NULL) {
        fprintf(stderr, "建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_widget_destroy(tip);
        ql_widget_destroy(plus);
        ql_widget_destroy(pg);
        ql_widget_destroy(list);
        ql_widget_destroy(note);
        ql_widget_destroy(dark);
        ql_widget_destroy(light);
        ql_widget_destroy(check);
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    ql_window_bind_ui(win, ui);
    ql_window_run(win);

    ql_window_destroy(win);
    ql_widget_destroy(tip);
    ql_widget_destroy(plus);
    ql_widget_destroy(pg);
    ql_widget_destroy(list);
    ql_widget_destroy(note);
    ql_widget_destroy(dark);
    ql_widget_destroy(light);
    ql_widget_destroy(check);
    ql_ui_free(ui);
    qlgl_shutdown();
    return 0;
}
