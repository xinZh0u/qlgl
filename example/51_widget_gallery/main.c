/**
 * @file    main.c
 * @brief   Widget Gallery：25 个官方控件的一页式交互目录。
 *
 *   ./build/example/example_51_widget_gallery
 *
 * 顶部 Tabs 切四类：基础 / 表单 / 数据 / 反馈。每个 demo 都是 Card，
 * 所有交互写到下方日志；Dialog / Toast / Tooltip 也在这里。
 */
#include <stdio.h>
#include <string.h>

#include <qlgl/qlgl.h>
#include "ql_kit.h"

#ifndef QL_EX_DIR
#define QL_EX_DIR "example/51_widget_gallery"
#endif

static QLUIRoot   *g_ui;
static QLUINodeRT *g_log;
static QLWidget   *g_dlg;
static QLWidget   *g_toast;
static QLWidget   *g_pg;
static QLWidget   *g_ff;
static char        g_msg[128];
static uint32_t    g_toast_until;

static void set_log(const char *text)
{
    if (g_ui != NULL && g_log != NULL)
        (void)ql_ui_set_text_copy(g_ui, g_log, text);
}

static void on_int(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    snprintf(g_msg, sizeof(g_msg), "%s → %d", (const char *)user,
             *(const int *)data);
    set_log(g_msg);
}

static void on_click(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    snprintf(g_msg, sizeof(g_msg), "%s 被点击", (const char *)user);
    set_log(g_msg);
}

static void on_text(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    snprintf(g_msg, sizeof(g_msg), "%s → %s", (const char *)user,
             (const char *)data);
    set_log(g_msg);
}

static void on_name(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    const char *v = (data != NULL) ? (const char *)data : "";
    snprintf(g_msg, sizeof(g_msg), "昵称 → %s", (v[0] != '\0') ? v : "（空）");
    set_log(g_msg);
    if (g_ff != NULL)
        (void)ql_widget_set_text(g_ff, "error",
                                 (v[0] != '\0') ? "" : "昵称不能为空");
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

static void on_dialog(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    snprintf(g_msg, sizeof(g_msg), "Dialog → %s",
             (*(const int *)data) ? "打开" : "关闭");
    set_log(g_msg);
}

static void on_dialog_open(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    QL_UNUSED(user);
    (void)ql_widget_set_bool(g_dlg, "open", 1);
}

static void on_dialog_close(QLWidget *w, const char *event, void *data,
                            void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    snprintf(g_msg, sizeof(g_msg), "Dialog → %s", (const char *)user);
    (void)ql_widget_set_bool(g_dlg, "open", 0);
    set_log(g_msg);
}

static void on_toast_show(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    QL_UNUSED(user);
    (void)ql_widget_set_text(g_toast, "text", "已保存");
    (void)ql_widget_set_bool(g_toast, "open", 1);
    g_toast_until = ql_anim_now_ms() + 2000u;
    set_log("Toast → 已显示（2 秒）");
}

static void on_toast_dismiss(QLWidget *w, const char *event, void *data,
                             void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    QL_UNUSED(user);
    g_toast_until = 0;
    (void)ql_widget_set_bool(g_toast, "open", 0);
    set_log("Toast → 已关闭");
}

static int on_frame(QLUIRoot *ui, QLWindow *win, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(win);
    QL_UNUSED(user);
    if (g_toast_until != 0 && ql_anim_now_ms() >= g_toast_until) {
        g_toast_until = 0;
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

    QLWidget *tabs = ql_widget_bind(ui, "tabs");
    QLWidget *sw = ql_widget_bind(ui, "sw");
    QLWidget *cb = ql_widget_bind(ui, "cb");
    QLWidget *r1 = ql_widget_bind(ui, "r1");
    QLWidget *r2 = ql_widget_bind(ui, "r2");
    QLWidget *acc = ql_widget_bind(ui, "acc");
    QLWidget *tip = ql_widget_bind(ui, "tip");
    QLWidget *input = ql_widget_bind(ui, "in-name");
    QLWidget *ta = ql_widget_bind(ui, "ta");
    QLWidget *sel = ql_widget_bind(ui, "sel");
    QLWidget *step = ql_widget_bind(ui, "step");
    QLWidget *slider = ql_widget_bind(ui, "slider");
    QLWidget *pager = ql_widget_bind(ui, "pager");
    QLWidget *menu = ql_widget_bind(ui, "menu");
    QLWidget *tbl = ql_widget_bind(ui, "tbl");
    QLWidget *list = ql_widget_bind(ui, "list");
    QLWidget *pg = ql_widget_bind(ui, "pg");
    QLWidget *plus = ql_widget_bind(ui, "plus");
    QLWidget *dlg_open = ql_widget_bind(ui, "dlg-open");
    QLWidget *dlg_ok = ql_widget_bind(ui, "dlg-ok");
    QLWidget *dlg_cancel = ql_widget_bind(ui, "dlg-cancel");
    QLWidget *toast_show = ql_widget_bind(ui, "toast-show");
    QLWidget *btn = ql_widget_bind(ui, "btn-demo");
    QLWidget *icon = ql_widget_bind(ui, "icon-demo");
    g_dlg = ql_widget_bind(ui, "dlg");
    g_toast = ql_widget_bind(ui, "toast");
    g_ff = ql_widget_bind(ui, "ff-name");
    g_pg = pg;

    if (tabs == NULL || sw == NULL || cb == NULL || r1 == NULL || r2 == NULL ||
        acc == NULL || tip == NULL || input == NULL || ta == NULL ||
        sel == NULL || step == NULL || slider == NULL || pager == NULL ||
        menu == NULL || tbl == NULL || list == NULL || pg == NULL ||
        plus == NULL || dlg_open == NULL || dlg_ok == NULL ||
        dlg_cancel == NULL || toast_show == NULL || btn == NULL ||
        icon == NULL || g_dlg == NULL || g_toast == NULL || g_ff == NULL) {
        fprintf(stderr, "Widget 绑定失败（检查模板 class）\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    /* 初始状态：先设值再订阅，日志保持“就绪” */
    (void)ql_widget_set_bool(cb, "checked", 1);
    (void)ql_widget_set_bool(r1, "checked", 1);
    (void)ql_widget_set_int(step, "value", 3);
    (void)ql_widget_set_int(slider, "value", 40);
    (void)ql_widget_set_int(pager, "page", 0);
    (void)ql_widget_set_int(tbl, "selected", 0);
    (void)ql_widget_set_int(list, "selected", 0);
    (void)ql_widget_set_int(pg, "value", 30);
    (void)ql_widget_set_text(input, "value", "gzx");

    (void)ql_widget_on(tabs, "change", on_int, (void *)"分类");
    (void)ql_widget_on(sw, "change", on_int, (void *)"夜间模式");
    (void)ql_widget_on(cb, "change", on_int, (void *)"记住我");
    (void)ql_widget_on(r1, "change", on_int, (void *)"浅色");
    (void)ql_widget_on(r2, "change", on_int, (void *)"深色");
    (void)ql_widget_on(acc, "change", on_int, (void *)"Accordion");
    (void)ql_widget_on(input, "change", on_name, NULL);
    (void)ql_widget_on(ta, "change", on_text, (void *)"备注");
    (void)ql_widget_on(sel, "change", on_text, (void *)"主题色");
    (void)ql_widget_on(step, "change", on_int, (void *)"音量");
    (void)ql_widget_on(slider, "change", on_int, (void *)"亮度");
    (void)ql_widget_on(pager, "change", on_int, (void *)"页码");
    (void)ql_widget_on(menu, "select", on_int, (void *)"菜单");
    (void)ql_widget_on(tbl, "change", on_int, (void *)"表格选中");
    (void)ql_widget_on(tbl, "activate", on_int, (void *)"表格激活");
    (void)ql_widget_on(list, "change", on_int, (void *)"列表选中");
    (void)ql_widget_on(list, "activate", on_int, (void *)"列表激活");
    (void)ql_widget_on(plus, "click", on_plus, NULL);
    (void)ql_widget_on(dlg_open, "click", on_dialog_open, NULL);
    (void)ql_widget_on(g_dlg, "change", on_dialog, NULL);
    (void)ql_widget_on(dlg_ok, "click", on_dialog_close, (void *)"确定");
    (void)ql_widget_on(dlg_cancel, "click", on_dialog_close, (void *)"取消");
    (void)ql_widget_on(toast_show, "click", on_toast_show, NULL);
    (void)ql_widget_on(g_toast, "dismiss", on_toast_dismiss, NULL);
    (void)ql_widget_on(btn, "click", on_click, (void *)"Button");
    (void)ql_widget_on(icon, "click", on_click, (void *)"IconButton");

    QLWindow *win = ql_window_create("Widget Gallery", 760, 620,
                                     QL_WINDOW_GL);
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
