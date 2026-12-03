/**
 * @file    main.c
 * @brief   M2 控件 + 官方主题：Tree / DatePicker / Popover / VirtualList /
 *          ImageViewer / Form 校验。
 *
 *   ./build/example/example_55_m2_kit
 *
 * 主题 CSS 从 widgets/ql_kit_light.css 读入，再和页面布局 style.css 拼接，
 * 所以应用自己的 CSS 只需要写布局，不用再抄一套控件样式。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <qlgl/qlgl.h>
#include "ql_kit.h"

#ifndef QL_EX_DIR
#define QL_EX_DIR "example/55_m2_kit"
#endif
#ifndef QL_KIT_THEME
#define QL_KIT_THEME "widgets/ql_kit_light.css"
#endif

static QLUIRoot   *g_ui;
static QLUINodeRT *g_log;
static QLWidget   *g_tree;
static QLWidget   *g_dp;
static QLWidget   *g_pop;
static QLWidget   *g_vl;
static QLWidget   *g_iv;
static QLWidget   *g_form;
static QLWidget   *g_tp;
static QLWidget   *g_cmd;
static char        g_msg[128];

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    const long n = ftell(f);
    if (n < 0) {
        fclose(f);
        return NULL;
    }
    rewind(f);
    char *buf = (char *)malloc((size_t)n + 1u);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }
    const size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[got] = '\0';
    return buf;
}

static void set_log(const char *text)
{
    if (g_ui != NULL && g_log != NULL)
        (void)ql_ui_set_text_copy(g_ui, g_log, text);
}

static void on_tree(QLWidget *w, const char *event, void *data, void *user)
{
    (void)event;
    (void)data;
    (void)user;
    int sel = 0;
    (void)ql_widget_get_int(w, "selected", &sel);
    snprintf(g_msg, sizeof(g_msg), "Tree → 第 %d 项", sel);
    set_log(g_msg);
}

static void on_dp(QLWidget *w, const char *event, void *data, void *user)
{
    (void)event;
    (void)data;
    (void)user;
    int v = 0;
    (void)ql_widget_get_int(w, "value", &v);
    snprintf(g_msg, sizeof(g_msg), "DatePicker → %04d-%02d-%02d",
             v / 10000, (v / 100) % 100, v % 100);
    set_log(g_msg);
}

static void on_pop(QLWidget *w, const char *event, void *data, void *user)
{
    (void)event;
    (void)data;
    (void)user;
    int open = 0;
    (void)ql_widget_get_bool(w, "open", &open);
    set_log(open ? "Popover → 打开" : "Popover → 关闭");
}

static void on_vl(QLWidget *w, const char *event, void *data, void *user)
{
    (void)event;
    (void)data;
    (void)user;
    int sel = 0;
    (void)ql_widget_get_int(w, "selected", &sel);
    snprintf(g_msg, sizeof(g_msg), "VirtualList → #%d", sel);
    set_log(g_msg);
}

static void on_iv(QLWidget *w, const char *event, void *data, void *user)
{
    (void)event;
    (void)data;
    (void)user;
    int idx = 0;
    (void)ql_widget_get_int(w, "index", &idx);
    snprintf(g_msg, sizeof(g_msg), "ImageViewer → 第 %d 张", idx + 1);
    set_log(g_msg);
}

static void on_tp(QLWidget *w, const char *event, void *data, void *user)
{
    (void)event;
    (void)data;
    (void)user;
    int v = 0;
    (void)ql_widget_get_int(w, "value", &v);
    snprintf(g_msg, sizeof(g_msg), "TimePicker → %02d:%02d", v / 100, v % 100);
    set_log(g_msg);
}

static void on_cmd(QLWidget *w, const char *event, void *data, void *user)
{
    (void)w;
    (void)event;
    (void)user;
    const int idx = (data != NULL) ? *(const int *)data : -1;
    snprintf(g_msg, sizeof(g_msg), "CommandPalette → run #%d", idx);
    set_log(g_msg);
}

static void on_submit(QLWidget *w, const char *event, void *data, void *user)
{
    (void)w;
    (void)event;
    (void)data;
    (void)user;
    set_log("Form → 校验通过，已提交");
}

static void on_invalid(QLWidget *w, const char *event, void *data, void *user)
{
    (void)w;
    (void)event;
    (void)user;
    const int rule = (data != NULL) ? *(const int *)data : -1;
    snprintf(g_msg, sizeof(g_msg), "Form → 第 %d 条规则失败", rule + 1);
    set_log(g_msg);
}

static void on_save(QLWidget *w, const char *event, void *data, void *user)
{
    (void)w;
    (void)event;
    (void)data;
    (void)user;
    static const QLKitRule rules[] = {
        { "in-name", "f-name", QL_KIT_RULE_REQUIRED, 0, NULL, "昵称不能为空" },
        { "in-name", "f-name", QL_KIT_RULE_MIN_LEN, 2, NULL, "至少 2 个字符" },
        { "in-mail", "f-mail", QL_KIT_RULE_REQUIRED, 0, NULL, "邮箱不能为空" },
        { "in-mail", "f-mail", QL_KIT_RULE_MIN_LEN, 5, NULL, "邮箱至少 5 个字符" },
    };
    int bad = -1;
    (void)ql_kit_form_validate(g_form, rules,
                               (int)(sizeof(rules) / sizeof(rules[0])), &bad);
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

    char *html = slurp(QL_EX_DIR "/index.html");
    char *theme = slurp(QL_KIT_THEME);
    char *app = slurp(QL_EX_DIR "/style.css");
    if (html == NULL || theme == NULL || app == NULL) {
        fprintf(stderr, "读取 HTML/CSS 失败\n");
        free(html);
        free(theme);
        free(app);
        qlgl_shutdown();
        return 1;
    }
    char *css = (char *)malloc(strlen(theme) + strlen(app) + 2u);
    if (css == NULL) {
        free(html);
        free(theme);
        free(app);
        qlgl_shutdown();
        return 1;
    }
    strcpy(css, theme);
    strcat(css, "\n");
    strcat(css, app);

    QLUIDoc *doc = ql_ui_load_html(html, css);
    free(html);
    free(theme);
    free(app);
    free(css);
    if (doc == NULL) {
        fprintf(stderr, "界面编译失败：%s\n", ql_ui_text_last_error());
        qlgl_shutdown();
        return 1;
    }
    QLUIRoot *ui = ql_ui_build(doc);
    if (ui == NULL) {
        fprintf(stderr, "界面构建失败\n");
        ql_ui_doc_free(doc);
        qlgl_shutdown();
        return 1;
    }
    g_ui = ui;
    g_log = ql_ui_find_by_id(ui, "log");

    (void)ql_ui_register_image_file(ui, "a.svg", QL_EX_DIR "/assets/a.svg");
    (void)ql_ui_register_image_file(ui, "b.svg", QL_EX_DIR "/assets/b.svg");

    g_tree = ql_widget_bind(ui, "tree");
    g_dp = ql_widget_bind(ui, "dp");
    g_pop = ql_widget_bind(ui, "pop");
    g_vl = ql_widget_bind(ui, "vl");
    g_iv = ql_widget_bind(ui, "iv");
    g_form = ql_widget_bind(ui, "form");
    g_tp = ql_widget_bind(ui, "tp");
    g_cmd = ql_widget_bind(ui, "cmd");
    QLWidget *in_name = ql_widget_bind(ui, "in-name");
    QLWidget *in_mail = ql_widget_bind(ui, "in-mail");
    QLWidget *save = ql_widget_bind(ui, "submit");

    if (g_tree == NULL || g_dp == NULL || g_pop == NULL || g_vl == NULL ||
        g_iv == NULL || g_form == NULL || g_tp == NULL || g_cmd == NULL ||
        in_name == NULL || in_mail == NULL || save == NULL) {
        fprintf(stderr, "Widget 绑定失败（检查模板 class）\n");
        ql_widget_reset();
        ql_ui_free(ui);
        ql_ui_doc_free(doc);
        qlgl_shutdown();
        return 1;
    }

    (void)ql_widget_set_int(g_dp, "value", 20261203);
    (void)ql_widget_set_int(g_vl, "count", 40);
    (void)ql_widget_set_int(g_vl, "first", 0);
    (void)ql_widget_set_int(g_vl, "selected", 0);
    (void)ql_widget_set_int(g_iv, "index", 0);
    (void)ql_widget_set_int(g_tp, "value", 1230);

    (void)ql_widget_on(g_tree, "change", on_tree, NULL);
    (void)ql_widget_on(g_dp, "change", on_dp, NULL);
    (void)ql_widget_on(g_pop, "change", on_pop, NULL);
    (void)ql_widget_on(g_vl, "change", on_vl, NULL);
    (void)ql_widget_on(g_iv, "change", on_iv, NULL);
    (void)ql_widget_on(g_tp, "change", on_tp, NULL);
    (void)ql_widget_on(g_form, "submit", on_submit, NULL);
    (void)ql_widget_on(g_form, "invalid", on_invalid, NULL);
    (void)ql_widget_on(g_cmd, "run", on_cmd, NULL);
    (void)ql_widget_on(save, "click", on_save, NULL);

    ql_ui_layout(ui, 780, 1120);

    QLWindow *win = ql_window_create("M2 Widgets", 780, 1120, QL_WINDOW_GL);
    if (win == NULL) {
        fprintf(stderr, "建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_widget_reset();
        ql_ui_free(ui);
        ql_ui_doc_free(doc);
        qlgl_shutdown();
        return 1;
    }

    ql_window_bind_ui(win, ui);
    ql_window_run(win);

    ql_window_destroy(win);
    ql_widget_reset();
    ql_ui_free(ui);
    ql_ui_doc_free(doc);
    qlgl_shutdown();
    return 0;
}
