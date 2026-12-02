/**
 * @file    main.c
 * @brief   Table / Menu / Slider 示例。
 *
 *   ./build/example/example_48_widget_data
 *
 * 三个控件都走统一 API：
 *   - Table：静态行，Widget 管选中与键盘；change / activate
 *   - Menu：按钮开合面板；select 给条目下标
 *   - Slider：拖动/点击/键盘改值，<progress> 画填充
 */
#include <stdio.h>
#include <string.h>

#include <qlgl/qlgl.h>
#include "ql_kit.h"

#ifndef QL_EX_DIR
#define QL_EX_DIR "example/48_widget_data"
#endif

static QLUIRoot   *g_ui;
static QLUINodeRT *g_log;
static QLUINodeRT *g_vol_val;
static char        g_msg[128];

static const char *const kMenu[] = { "新建", "打开", "保存", "退出" };

static void set_log(const char *text)
{
    if (g_ui != NULL && g_log != NULL)
        (void)ql_ui_set_text_copy(g_ui, g_log, text);
}

static void on_menu(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    const int idx = *(const int *)data;
    if (idx >= 0 && idx < (int)QL_ARRAY_SIZE(kMenu))
        snprintf(g_msg, sizeof(g_msg), "菜单 → %s", kMenu[idx]);
    else
        snprintf(g_msg, sizeof(g_msg), "菜单 → #%d", idx);
    set_log(g_msg);
}

static void on_slider(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    const int v = *(const int *)data;
    snprintf(g_msg, sizeof(g_msg), "音量 → %d", v);
    set_log(g_msg);

    char buf[16];
    snprintf(buf, sizeof(buf), "%d", v);
    if (g_ui != NULL && g_vol_val != NULL)
        (void)ql_ui_set_text_copy(g_ui, g_vol_val, buf);
}

static void on_table(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(user);
    snprintf(g_msg, sizeof(g_msg), "表格 → 第 %d 行（%s）", *(const int *)data + 1,
             event);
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
    g_vol_val = ql_ui_find_by_id(ui, "vol-val");

    QLWidget *menu = ql_widget_bind(ui, "menu");
    QLWidget *vol = ql_widget_bind(ui, "vol");
    QLWidget *tbl = ql_widget_bind(ui, "tbl");
    if (menu == NULL || vol == NULL || tbl == NULL) {
        fprintf(stderr, "Widget 绑定失败（检查模板 class）\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    /* 初始状态：先设值再订阅，避免启动就刷一条日志 */
    (void)ql_widget_set_int(vol, "value", 40);
    (void)ql_widget_set_int(tbl, "selected", 0);

    (void)ql_widget_on(menu, "select", on_menu, NULL);
    (void)ql_widget_on(vol, "change", on_slider, NULL);
    (void)ql_widget_on(tbl, "change", on_table, NULL);
    (void)ql_widget_on(tbl, "activate", on_table, NULL);

    QLWindow *win = ql_window_create("Table / Menu / Slider", 560, 420,
                                     QL_WINDOW_GL);
    if (win == NULL) {
        fprintf(stderr, "建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_widget_destroy(tbl);
        ql_widget_destroy(vol);
        ql_widget_destroy(menu);
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    ql_window_bind_ui(win, ui);
    ql_window_run(win);

    ql_window_destroy(win);
    ql_widget_destroy(tbl);
    ql_widget_destroy(vol);
    ql_widget_destroy(menu);
    ql_ui_free(ui);
    qlgl_shutdown();
    return 0;
}
