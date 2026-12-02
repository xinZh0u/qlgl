/**
 * @file    main.c
 * @brief   Widget Kit 示例：11 个控件 + 运行期换主题。
 *
 *   ./build/example/example_47_widget_kit
 *
 * 两件事：
 *   1. 官方控件和第三方一样，只走 `ql_widget_bind / set / on`
 *      （Button / Switch / Tabs / Input / Select / FormField / Dialog / Toast /
 *       Accordion / Stepper / Pagination）；
 *   2. “夜间模式”真的会把界面换成 dark.css —— 演示 `ql_ui_load_html_file()`
 *      重新加载文档、再按 id 迁移状态（Tab、开关、日志），不是假开关。
 *
 * 换主题必须在事件回调**之后**做：回调里销毁 Widget 会踩到正在派发的
 * 输入绑定。所以这里用 `ql_window_set_frame_cb()` 把切换延后一帧。
 */
#include <stdio.h>
#include <string.h>

#include <qlgl/qlgl.h>
#include "ql_kit.h"

#ifndef QL_EX_DIR
#define QL_EX_DIR "example/47_widget_kit"
#endif

typedef struct {
    QLWidget *tabs;
    QLWidget *night;
    QLWidget *wrap;
    QLWidget *off;
    QLWidget *save;
    QLWidget *in_name;
    QLWidget *sel_theme;
    QLWidget *ff_name;
    QLWidget *ff_theme;
    QLWidget *open_dlg;
    QLWidget *dlg;
    QLWidget *dlg_ok;
    QLWidget *dlg_cancel;
    QLWidget *toast;
    QLWidget *acc;
    QLWidget *step;
    QLWidget *pager;
} KitWidgets;

static QLUIRoot   *g_ui;
static QLUINodeRT *g_log;
static KitWidgets  g_w;
static int         g_dark;
static int         g_pending_dark = -1;
static uint32_t    g_toast_until;
static char        g_log_text[160] = "就绪";
static char        g_msg[192];

static void set_log(const char *text)
{
    snprintf(g_log_text, sizeof(g_log_text), "%s", text);
    if (g_ui != NULL && g_log != NULL)
        (void)ql_ui_set_text_copy(g_ui, g_log, g_log_text);
}

/* ------------------------------ 事件 ------------------------------ */

static void on_tab(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    snprintf(g_msg, sizeof(g_msg), "Tabs.change → selected=%d", *(const int *)data);
    set_log(g_msg);
}

static void on_wrap(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    snprintf(g_msg, sizeof(g_msg), "自动换行 → %s",
             (*(const int *)data) ? "开" : "关");
    set_log(g_msg);
}

static void on_night(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    const int on = *(const int *)data;
    snprintf(g_msg, sizeof(g_msg), "夜间模式 → %s（重新载入 %s）",
             on ? "开" : "关", on ? "dark.css" : "light.css");
    set_log(g_msg);
    g_pending_dark = on ? 1 : 0;   /* 真正切换放到下一帧 */
}

static void on_name(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    const char *v = (data != NULL) ? (const char *)data : "";
    snprintf(g_msg, sizeof(g_msg), "昵称 → %s", (v[0] != '\0') ? v : "（空）");
    set_log(g_msg);
    if (g_w.ff_name != NULL)
        (void)ql_widget_set_text(g_w.ff_name, "error",
                                 (v[0] != '\0') ? "" : "昵称不能为空");
}

static void on_theme_color(QLWidget *w, const char *event, void *data,
                           void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    snprintf(g_msg, sizeof(g_msg), "主题色 → %s", (const char *)data);
    set_log(g_msg);
}

static void on_save(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    QL_UNUSED(user);

    const char *name = "";
    if (g_w.in_name != NULL)
        (void)ql_widget_get_text(g_w.in_name, "value", &name);
    if (name == NULL || name[0] == '\0') {
        if (g_w.ff_name != NULL)
            (void)ql_widget_set_text(g_w.ff_name, "error", "昵称不能为空");
        set_log("保存失败：昵称不能为空");
        return;
    }
    set_log("Button.click → 已保存");

    /* Toast 由应用决定显示多久；点一下也会 dismiss */
    if (g_w.toast != NULL) {
        (void)ql_widget_set_text(g_w.toast, "text", "已保存");
        (void)ql_widget_set_bool(g_w.toast, "open", 1);
        g_toast_until = ql_anim_now_ms() + 2000u;
    }
}

static void on_open_dialog(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    QL_UNUSED(user);
    (void)ql_widget_set_bool(g_w.dlg, "open", 1);
}

static void on_more(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    snprintf(g_msg, sizeof(g_msg), "%s → %d", (const char *)user,
             *(const int *)data);
    set_log(g_msg);
}

static void on_dialog_change(QLWidget *w, const char *event, void *data,
                             void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    snprintf(g_msg, sizeof(g_msg), "Dialog → %s",
             (*(const int *)data) ? "打开" : "关闭");
    set_log(g_msg);
}

static void on_dialog_ok(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    QL_UNUSED(user);
    (void)ql_widget_set_bool(g_w.dlg, "open", 0);
    set_log("Dialog → 确定");
}

static void on_dialog_cancel(QLWidget *w, const char *event, void *data,
                             void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    QL_UNUSED(user);
    (void)ql_widget_set_bool(g_w.dlg, "open", 0);
    set_log("Dialog → 取消");
}

static void on_toast_dismiss(QLWidget *w, const char *event, void *data,
                             void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(data);
    QL_UNUSED(user);
    g_toast_until = 0;
    (void)ql_widget_set_bool(g_w.toast, "open", 0);
}

/* ------------------------------ 绑定 ------------------------------ */

static void subscribe_widgets(void)
{
    (void)ql_widget_on(g_w.tabs, "change", on_tab, NULL);
    (void)ql_widget_on(g_w.night, "change", on_night, NULL);
    (void)ql_widget_on(g_w.wrap, "change", on_wrap, NULL);
    (void)ql_widget_on(g_w.save, "click", on_save, NULL);
    (void)ql_widget_on(g_w.in_name, "change", on_name, NULL);
    (void)ql_widget_on(g_w.sel_theme, "change", on_theme_color, NULL);
    (void)ql_widget_on(g_w.open_dlg, "click", on_open_dialog, NULL);
    (void)ql_widget_on(g_w.dlg, "change", on_dialog_change, NULL);
    (void)ql_widget_on(g_w.dlg_ok, "click", on_dialog_ok, NULL);
    (void)ql_widget_on(g_w.dlg_cancel, "click", on_dialog_cancel, NULL);
    (void)ql_widget_on(g_w.toast, "dismiss", on_toast_dismiss, NULL);
    (void)ql_widget_on(g_w.acc, "change", on_more, (void *)"Accordion");
    (void)ql_widget_on(g_w.step, "change", on_more, (void *)"音量");
    (void)ql_widget_on(g_w.pager, "change", on_more, (void *)"页码");
}

static int bind_widgets(int subscribe)
{
    g_w.tabs = ql_widget_bind(g_ui, "tabs");
    g_w.night = ql_widget_bind(g_ui, "sw-night");
    g_w.wrap = ql_widget_bind(g_ui, "sw-wrap");
    g_w.off = ql_widget_bind(g_ui, "sw-off");
    g_w.save = ql_widget_bind(g_ui, "btn-save");
    g_w.in_name = ql_widget_bind(g_ui, "in-name");
    g_w.sel_theme = ql_widget_bind(g_ui, "sel-theme");
    g_w.ff_name = ql_widget_bind(g_ui, "ff-name");
    g_w.ff_theme = ql_widget_bind(g_ui, "ff-theme");
    g_w.open_dlg = ql_widget_bind(g_ui, "open-dlg");
    g_w.dlg = ql_widget_bind(g_ui, "dlg");
    g_w.dlg_ok = ql_widget_bind(g_ui, "dlg-ok");
    g_w.dlg_cancel = ql_widget_bind(g_ui, "dlg-cancel");
    g_w.toast = ql_widget_bind(g_ui, "toast");
    g_w.acc = ql_widget_bind(g_ui, "acc");
    g_w.step = ql_widget_bind(g_ui, "step");
    g_w.pager = ql_widget_bind(g_ui, "pager");

    if (g_w.tabs == NULL || g_w.night == NULL || g_w.wrap == NULL ||
        g_w.off == NULL || g_w.save == NULL || g_w.in_name == NULL ||
        g_w.sel_theme == NULL || g_w.ff_name == NULL || g_w.ff_theme == NULL ||
        g_w.open_dlg == NULL || g_w.dlg == NULL || g_w.dlg_ok == NULL ||
        g_w.dlg_cancel == NULL || g_w.toast == NULL || g_w.acc == NULL ||
        g_w.step == NULL || g_w.pager == NULL)
        return 0;

    if (subscribe)
        subscribe_widgets();
    return 1;
}

static void unbind_widgets(void)
{
    ql_widget_destroy(g_w.pager);
    ql_widget_destroy(g_w.step);
    ql_widget_destroy(g_w.acc);
    ql_widget_destroy(g_w.toast);
    ql_widget_destroy(g_w.dlg_cancel);
    ql_widget_destroy(g_w.dlg_ok);
    ql_widget_destroy(g_w.dlg);
    ql_widget_destroy(g_w.open_dlg);
    ql_widget_destroy(g_w.ff_theme);
    ql_widget_destroy(g_w.ff_name);
    ql_widget_destroy(g_w.sel_theme);
    ql_widget_destroy(g_w.in_name);
    ql_widget_destroy(g_w.save);
    ql_widget_destroy(g_w.off);
    ql_widget_destroy(g_w.wrap);
    ql_widget_destroy(g_w.night);
    ql_widget_destroy(g_w.tabs);
    memset(&g_w, 0, sizeof(g_w));
}

/* ------------------------------ 换主题 ------------------------------ */

static void apply_theme(QLWindow *win, int dark)
{
    int tab = 0, night = 0, wrap = 0, theme = 0;
    int acc_open = -1, volume = 0, page = 0;
    (void)ql_widget_get_int(g_w.tabs, "selected", &tab);
    (void)ql_widget_get_bool(g_w.night, "checked", &night);
    (void)ql_widget_get_bool(g_w.wrap, "checked", &wrap);
    (void)ql_widget_get_int(g_w.sel_theme, "selected", &theme);
    (void)ql_widget_get_int(g_w.acc, "open", &acc_open);
    (void)ql_widget_get_int(g_w.step, "value", &volume);
    (void)ql_widget_get_int(g_w.pager, "page", &page);

    /* 输入框的值是借用指针，旧 root 释放后失效：先拷出来 */
    char name[64] = "";
    {
        const char *v = "";
        (void)ql_widget_get_text(g_w.in_name, "value", &v);
        snprintf(name, sizeof(name), "%s", (v != NULL) ? v : "");
    }

    const char *css = dark ? (QL_EX_DIR "/dark.css") : (QL_EX_DIR "/light.css");
    g_toast_until = 0;             /* 新树里 Toast 是收起的 */

    QLUIRoot *next = ql_ui_load_html_file(QL_EX_DIR "/index.html", css);
    if (next == NULL) {
        set_log("主题载入失败，保留当前主题");
        return;
    }

    /* 顺序：Widget → 窗口换 root → 释放旧 root → 重新绑定并迁移状态 */
    unbind_widgets();
    (void)ql_window_set_ui(win, next);
    ql_ui_free(g_ui);
    g_ui = next;
    g_log = ql_ui_find_by_id(g_ui, "log");

    /* 迁移期间关掉过渡：否则新树的开关会把"默认 → 迁移值"再滑一遍 */
    ql_ui_set_transitions_enabled(g_ui, 0);
    if (!bind_widgets(0)) {
        ql_ui_set_transitions_enabled(g_ui, 1);
        g_dark = dark;
        set_log("Widget 绑定失败");
        return;
    }

    /* 先写状态、再订阅：迁移过程不应该产生 change 事件 */
    (void)ql_widget_set_int(g_w.tabs, "selected", tab);
    (void)ql_widget_set_bool(g_w.night, "checked", night);
    (void)ql_widget_set_bool(g_w.wrap, "checked", wrap);
    (void)ql_widget_set_bool(g_w.off, "disabled", 1);
    (void)ql_widget_set_text(g_w.in_name, "value", name);
    (void)ql_widget_set_int(g_w.sel_theme, "selected", theme);
    (void)ql_widget_set_int(g_w.acc, "open", acc_open);
    (void)ql_widget_set_int(g_w.step, "value", volume);
    (void)ql_widget_set_int(g_w.pager, "page", page);
    if (name[0] == '\0')
        (void)ql_widget_set_text(g_w.ff_name, "error", "昵称不能为空");
    subscribe_widgets();
    ql_ui_set_transitions_enabled(g_ui, 1);

    g_dark = dark;
    set_log(g_log_text);
}

static int on_frame(QLUIRoot *ui, QLWindow *win, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(user);
    int dirty = 0;

    /* Toast 的存活时间由应用控制：Widget 不内置计时器 */
    if (g_toast_until != 0 && ql_anim_now_ms() >= g_toast_until) {
        g_toast_until = 0;
        (void)ql_widget_set_bool(g_w.toast, "open", 0);
        dirty = 1;
    }

    if (g_pending_dark >= 0 && g_pending_dark != g_dark) {
        const int dark = g_pending_dark;
        g_pending_dark = -1;
        apply_theme(win, dark);
        dirty = 1;
    }
    return dirty;                  /* 1 = 请求整帧重绘 */
}

/* ------------------------------ main ------------------------------ */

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
                                       QL_EX_DIR "/light.css");
    if (ui == NULL) {
        fprintf(stderr, "界面载入失败：%s\n", ql_ui_text_last_error());
        qlgl_shutdown();
        return 1;
    }
    g_ui = ui;
    g_log = ql_ui_find_by_id(ui, "log");

    /* 首次绑定也关掉过渡：禁用态等初始状态不该在启动时滑一遍 */
    ql_ui_set_transitions_enabled(g_ui, 0);
    if (!bind_widgets(1)) {
        fprintf(stderr, "Widget 绑定失败（检查模板 class 与 kit 注册）\n");
        unbind_widgets();
        ql_ui_free(g_ui);
        qlgl_shutdown();
        return 1;
    }
    (void)ql_widget_set_bool(g_w.off, "disabled", 1);
    ql_ui_set_transitions_enabled(g_ui, 1);

    QLWindow *win = ql_window_create("Widget Kit", 640, 420, QL_WINDOW_GL);
    if (win == NULL) {
        fprintf(stderr, "建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        unbind_widgets();
        ql_ui_free(g_ui);
        qlgl_shutdown();
        return 1;
    }

    ql_window_set_frame_cb(win, on_frame, NULL);
    ql_window_bind_ui(win, g_ui);
    ql_window_run(win);

    /* 顺序：窗口 → Widget → 界面 → 库 */
    ql_window_destroy(win);
    unbind_widgets();
    ql_ui_free(g_ui);
    qlgl_shutdown();
    return 0;
}
