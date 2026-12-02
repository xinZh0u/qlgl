/**
 * @file    main.c
 * @brief   多窗口：两个窗口、两棵界面树、两条输入队列互不干扰。
 *
 *   ./build/example/example_43_multi_window
 *
 * 点左边窗口的按钮，右边窗口不会跟着变；关掉一个只销毁它自己。
 */
#include <stdio.h>
#include <string.h>

#include <qlgl/qlgl.h>

#define W 260
#define H 160

typedef struct {
    const char *name;
    int         clicks;
    char        text[64];
} Counter;

static void on_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    Counter *c = (Counter *)user;
    c->clicks++;
    snprintf(c->text, sizeof(c->text), "%s: %d click%s", c->name, c->clicks,
             c->clicks == 1 ? "" : "s");
    (void)ql_ui_set_text(ui, node, c->text);
    printf("[%s] click #%d\n", c->name, c->clicks);
    fflush(stdout);
}

static QLUIRoot *make_ui(const char *title, const char *hint, Counter *counter)
{
    QLUIRoot *ui = ql_ui_load_html_file(QL_EX_DIR "/index.html",
                                       QL_EX_DIR "/style.css");
    if (ui == NULL)
        return NULL;

    QLUINodeRT *t = ql_ui_find_by_id(ui, "title");
    QLUINodeRT *h = ql_ui_find_by_id(ui, "hint");
    QLUINodeRT *btn = ql_ui_find_by_id(ui, "btn");
    if (t != NULL)
        (void)ql_ui_set_text(ui, t, title);
    if (h != NULL)
        (void)ql_ui_set_text(ui, h, hint);
    if (btn != NULL)
        (void)ql_ui_set_node_click_cb(ui, btn, on_click, counter);
    return ui;
}

int main(void)
{
    if (qlgl_init() != QL_OK)
        return 1;

    static Counter left  = { "left", 0, "" };
    static Counter right = { "right", 0, "" };

    QLUIRoot *ui_l = make_ui("Window A", "click me", &left);
    QLUIRoot *ui_r = make_ui("Window B", "click me", &right);
    if (ui_l == NULL || ui_r == NULL) {
        printf("界面编译失败：%s\n", ql_ui_text_last_error());
        ql_ui_free(ui_l);
        ql_ui_free(ui_r);
        qlgl_shutdown();
        return 1;
    }

    QLWindow *wl = ql_window_create("QLGL · A", W, H, QL_WINDOW_GL);
    QLWindow *wr = ql_window_create("QLGL · B", W, H, QL_WINDOW_GL);
    if (wl == NULL || wr == NULL) {
        printf("建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_window_destroy(wl);
        ql_window_destroy(wr);
        ql_ui_free(ui_l);
        ql_ui_free(ui_r);
        qlgl_shutdown();
        return 1;
    }

    (void)ql_window_bind_ui(wl, ui_l);
    (void)ql_window_bind_ui(wr, ui_r);

    while (wl != NULL || wr != NULL) {
        if (wl != NULL && !ql_window_poll(wl)) {
            ql_window_destroy(wl);
            wl = NULL;
            printf("window A closed\n");
        }
        if (wr != NULL && !ql_window_poll(wr)) {
            ql_window_destroy(wr);
            wr = NULL;
            printf("window B closed\n");
        }
    }

    ql_ui_free(ui_l);
    ql_ui_free(ui_r);
    qlgl_shutdown();
    printf("总计：left %d 次，right %d 次\n", left.clicks, right.clicks);
    return 0;
}
