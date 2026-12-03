/**
 * @file    main.c
 * @brief   P2：运行期建删。一行是模板，添加/删除/上移都不重新编译页面。
 *
 *   ./build/example/example_53_dynamic_list
 *
 * 关键点：
 *   - ql_ui_node_create() 复制整棵模板子树；预留槽位，已有节点地址不变；
 *   - ql_ui_node_destroy() 只摘这一支，节点级点击回调一起清掉；
 *   - ql_ui_node_move() 只改树链，模板指针仍然有效（repeat 会失效）；
 *   - 结构变化后调用 ql_ui_layout()，再用 ql_ui_invalidate() 让窗口重画。
 */
#include <stdio.h>

#include <qlgl/qlgl.h>

#ifndef QL_EX_DIR
#define QL_EX_DIR "example/53_dynamic_list"
#endif

#define WIN_W 520
#define WIN_H 420

static QLUIRoot   *g_ui;
static QLUINodeRT *g_list;
static QLUINodeRT *g_tpl;
static QLUINodeRT *g_sel;
static QLUINodeRT *g_log;
static int         g_next = 2;

static void set_log(const char *text)
{
    if (g_ui != NULL && g_log != NULL)
        (void)ql_ui_set_text_copy(g_ui, g_log, text);
}

static void relayout(void)
{
    ql_ui_layout(g_ui, WIN_W, WIN_H);
    ql_ui_invalidate(g_ui, g_list);
}

static void select_row(QLUINodeRT *row, const char *why)
{
    if (g_sel != NULL && ql_ui_node_alive(g_sel))
        (void)ql_ui_node_set_state(g_ui, g_sel, QL_UI_STATE_CHECKED, 0);
    g_sel = row;
    if (row != NULL) {
        (void)ql_ui_node_set_state(g_ui, row, QL_UI_STATE_CHECKED, 1);
        char buf[96];
        snprintf(buf, sizeof(buf), "%s：%s", why, ql_ui_node_text(row));
        set_log(buf);
    }
}

static void on_row_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    (void)ui;
    (void)user;
    select_row(node, "选中");
}

static void bind_row(QLUINodeRT *row)
{
    (void)ql_ui_set_node_click_cb(g_ui, row, on_row_click, NULL);
}

static QLUINodeRT *last_row(void)
{
    QLUINodeRT *c = (g_list != NULL) ? g_list->first_child : NULL;
    if (c == NULL)
        return NULL;
    while (c->next_sibling != NULL)
        c = c->next_sibling;
    return c;
}

static void on_add(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    (void)ui;
    (void)node;
    (void)user;

    QLUINodeRT *row = ql_ui_node_create(g_ui, g_tpl, g_list, NULL);
    if (row == NULL) {
        set_log("添加失败：预留槽位用完（QL_CFG_UI_DYNAMIC_NODE_MAX）");
        return;
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "第 %d 项", g_next++);
    (void)ql_ui_set_text_copy(g_ui, row, buf);
    bind_row(row);
    select_row(row, "已添加并选中");
    relayout();
}

static void on_del(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    (void)ui;
    (void)node;
    (void)user;

    QLUINodeRT *row = last_row();
    if (row == NULL || row == g_tpl) {
        set_log("至少保留模板这一行");
        return;
    }
    char buf[96];
    snprintf(buf, sizeof(buf), "已删除：%s", ql_ui_node_text(row));
    if (g_sel == row)
        g_sel = NULL;
    if (ql_ui_node_destroy(g_ui, row) != QL_OK) {
        set_log("删除失败");
        return;
    }
    set_log(buf);
    relayout();
}

static void on_up(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    (void)ui;
    (void)node;
    (void)user;

    if (g_sel == NULL || !ql_ui_node_alive(g_sel)) {
        set_log("先点一行选中");
        return;
    }
    QLUINodeRT *prev = NULL;
    for (QLUINodeRT *c = g_list->first_child; c != NULL && c != g_sel;
         c = c->next_sibling)
        prev = c;
    if (prev == NULL) {
        set_log("已经是第一行");
        return;
    }
    if (ql_ui_node_move(g_ui, g_sel, g_list, prev) != QL_OK) {
        set_log("上移失败");
        return;
    }
    set_log("已上移（模板指针仍然有效）");
    relayout();
}

int main(void)
{
    if (qlgl_init() != QL_OK) {
        fprintf(stderr, "qlgl_init 失败\n");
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
    g_list = ql_ui_find_by_id(ui, "list");
    g_log = ql_ui_find_by_id(ui, "log");
    g_tpl = (g_list != NULL) ? g_list->first_child : NULL;
    QLUINodeRT *add = ql_ui_find_by_id(ui, "add");
    QLUINodeRT *del = ql_ui_find_by_id(ui, "del");
    QLUINodeRT *up = ql_ui_find_by_id(ui, "up");

    if (g_list == NULL || g_tpl == NULL || g_log == NULL ||
        add == NULL || del == NULL || up == NULL) {
        fprintf(stderr, "模板/按钮缺失\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }
    if (!ql_ui_dynamic_tree_supported()) {
        fprintf(stderr, "这个构建没有开 QL_FEAT_UI_DYNAMIC_TREE\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    bind_row(g_tpl);
    (void)ql_ui_set_node_click_cb(ui, add, on_add, NULL);
    (void)ql_ui_set_node_click_cb(ui, del, on_del, NULL);
    (void)ql_ui_set_node_click_cb(ui, up, on_up, NULL);
    select_row(g_tpl, "就绪");
    ql_ui_layout(ui, WIN_W, WIN_H);

    QLWindow *win = ql_window_create("Dynamic List", WIN_W, WIN_H,
                                     QL_WINDOW_GL);
    if (win == NULL) {
        fprintf(stderr, "建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    ql_window_bind_ui(win, ui);
    ql_window_run(win);

    ql_window_destroy(win);
    ql_ui_free(ui);
    qlgl_shutdown();
    return 0;
}
