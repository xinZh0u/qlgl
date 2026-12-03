/**
 * @file    test_kit_m2.c
 * @brief   M2 控件：Tree / DatePicker / Popover / VirtualList /
 *          ImageViewer / Form 校验。
 */
#include <stdio.h>
#include <string.h>

#include "../ql_test.h"
#include "ql_kit.h"
#include "ql_kit_internal.h"

static QLUIDoc *s_doc;
static QLUIRoot *s_ui;

static QLUIRoot *build(const char *html, const char *css)
{
    s_doc = ql_ui_load_text(html, css);
    if (s_doc == NULL) {
        printf("  编译失败：%s\n", ql_ui_text_last_error());
        return NULL;
    }
    s_ui = ql_ui_build(s_doc);
    if (s_ui == NULL) {
        ql_ui_doc_free(s_doc);
        s_doc = NULL;
    }
    return s_ui;
}

static void release(void)
{
    if (s_ui != NULL) {
        ql_ui_free(s_ui);
        s_ui = NULL;
    }
    if (s_doc != NULL) {
        ql_ui_doc_free(s_doc);
        s_doc = NULL;
    }
}

static void click_node(QLUIRoot *ui, QLUINodeRT *node)
{
    for (uint8_t i = 0; i < ui->click_bind_count; i++) {
        if (ui->click_binds[i].node == node) {
            ui->click_binds[i].cb(ui, node, ui->click_binds[i].user_data);
            return;
        }
    }
    printf("  没有 click 绑定\n");
}

static void value_node(QLUIRoot *ui, QLUINodeRT *node, const char *value)
{
    for (uint8_t i = 0; i < ui->value_bind_count; i++) {
        if (ui->value_binds[i].node == node) {
            ui->value_binds[i].cb(ui, node, value, ui->value_binds[i].user_data);
            return;
        }
    }
    printf("  没有 value 绑定\n");
}

static void key_node(QLUIRoot *ui, QLUINodeRT *node, uint32_t key)
{
    ql_ui_set_focus_node(ui, node);
    QLInputEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = QL_INPUT_KEY_DOWN;
    ev.key = key;
    ql_ui_input_event(ui, &ev);
    ev.type = QL_INPUT_KEY_UP;
    ql_ui_input_event(ui, &ev);
}

static int on_int;
static void on_change(QLWidget *w, const char *event, void *data, void *user)
{
    (void)w;
    (void)event;
    (void)data;
    (void)user;
    on_int++;
}

static int submit_count;
static int invalid_count;
static int run_count;
static void on_run(QLWidget *w, const char *event, void *data, void *user)
{
    (void)w;
    (void)event;
    (void)data;
    (void)user;
    run_count++;
}
static void on_submit(QLWidget *w, const char *event, void *data, void *user)
{
    (void)w;
    (void)event;
    (void)data;
    (void)user;
    submit_count++;
}
static void on_invalid(QLWidget *w, const char *event, void *data, void *user)
{
    (void)w;
    (void)event;
    (void)data;
    (void)user;
    invalid_count++;
}

QL_TEST_BEGIN("kit_m2")
    QL_CHECK_EQ(ql_kit_register_all(), QL_OK);

    const char *html = "<div id=top>"
 "  <div id=tree class=ql-tree>"
 "    <div class=ql-tree-node><div class=ql-tree-item>Root</div>"
 "      <div class=ql-tree-children>"
 "        <div class=ql-tree-node><div class=ql-tree-item>Child</div></div>"
 "      </div>"
 "    </div>"
 "  </div>"
 "  <div id=dp class=ql-datepicker>"
 "    <div class=ql-datepicker-head><div class=ql-datepicker-prev>&lt;</div>"
 "      <div class=ql-datepicker-title></div>"
 "      <div class=ql-datepicker-next>&gt;</div></div>"
 "    <div class=ql-datepicker-grid><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div><div class=ql-datepicker-cell></div></div>"
 "  </div>"
 "  <div id=pop class=ql-popover>"
 "    <div class=ql-popover-trigger>open</div>"
 "    <div class=ql-popover-content>panel</div>"
 "  </div>"
 "  <div id=vl class=ql-virtual-list>"
 "    <div class=ql-virtual-item></div><div class=ql-virtual-item></div>"
 "    <div class=ql-virtual-item></div><div class=ql-virtual-item></div>"
 "  </div>"
 "  <div id=iv class=ql-image-viewer>"
 "    <img class=ql-iv-image src=a><img class=ql-iv-image src=b>"
 "    <div class=ql-iv-prev>&lt;</div><div class=ql-iv-next>&gt;</div>"
 "    <div class=ql-iv-caption></div>"
 "  </div>"
 "  <div id=tp class=ql-timepicker>"
 "    <div class=ql-time-col><div class=ql-time-up>+</div>"
 "      <div class=ql-time-value>12</div><div class=ql-time-down>-</div></div>"
 "    <div class=ql-time-col><div class=ql-time-up>+</div>"
 "      <div class=ql-time-value>00</div><div class=ql-time-down>-</div></div>"
 "  </div>"
 "  <div id=cmd class=ql-command-palette>"
 "    <input id=cmd-input class=ql-cmd-input value=\"\">"
 "    <div class=ql-cmd-item>Open File</div>"
 "    <div class=ql-cmd-item>Save</div>"
 "    <div class=ql-cmd-item>Close</div>"
 "  </div>"
 "  <div id=form class=ql-form>"
 "    <div id=f-name class=ql-form-field>"
 "      <div class=ql-form-label>Name</div>"
 "      <div id=in-name class=ql-input><input class=ql-input-control value=\"\"></div>"
 "      <div class=ql-form-error></div>"
 "    </div>"
 "  </div>"
 "</div>";
    const char *css =
        ".ql-tree-item{height:20px}.ql-datepicker-cell{width:20px;height:20px}"
        ".ql-virtual-item{height:20px}.ql-iv-caption{height:16px}";

    QL_CHECK(build(html, css) != NULL);

    if (s_ui != NULL) {
        QLUIRoot *ui = s_ui;

        /* ---------------- Tree ---------------- */
        QLWidget *tree = ql_widget_bind(ui, "tree");
        QL_CHECK(tree != NULL);
        if (tree != NULL) {
            on_int = 0;
            (void)ql_widget_on(tree, "change", on_change, NULL);
            int sel = -1;
            QL_CHECK_EQ(ql_widget_get_int(tree, "selected", &sel), QL_OK);
            QL_CHECK_EQ(sel, 0);
            QLUINodeRT *root = ql_ui_find_by_id(ui, "tree");
            QLUINodeRT *item0 = ql_ui_find_by_class(ui, QL_KIT_TREE_ITEM, 0);
            QLUINodeRT *item1 = ql_ui_find_by_class(ui, QL_KIT_TREE_ITEM, 1);
            QL_CHECK(item0 != NULL && item1 != NULL);
            if (item1 != NULL) {
                click_node(ui, item1);
                QL_CHECK_EQ(ql_widget_get_int(tree, "selected", &sel), QL_OK);
                QL_CHECK_EQ(sel, 1);
            }
            QLUINodeRT *children = ql_kit_find_desc(ui, root, QL_KIT_TREE_CHILDREN);
            QL_CHECK(children != NULL);
            if (children != NULL) {
                QL_CHECK_EQ(ql_widget_set_int(tree, "selected", 0), QL_OK);
                key_node(ui, root, QL_KEY_LEFT);
                QL_CHECK_EQ(ql_ui_node_hidden(ui, children), 1);
                key_node(ui, root, QL_KEY_RIGHT);
                QL_CHECK_EQ(ql_ui_node_hidden(ui, children), 0);
            }
            ql_widget_destroy(tree);
        }

        /* ---------------- DatePicker ---------------- */
        QLWidget *dp = ql_widget_bind(ui, "dp");
        QL_CHECK(dp != NULL);
        if (dp != NULL) {
            QL_CHECK_EQ(ql_widget_set_int(dp, "value", 20260215), QL_OK);
            int v = 0;
            QL_CHECK_EQ(ql_widget_get_int(dp, "value", &v), QL_OK);
            QL_CHECK_EQ(v, 20260215);
            QLUINodeRT *dp_root = ql_ui_find_by_id(ui, "dp");
            QLUINodeRT *title = ql_kit_find_desc(ui, dp_root, QL_KIT_DP_TITLE);
            QL_CHECK(title != NULL);
            if (title != NULL)
                QL_CHECK(strcmp(ql_ui_node_text(title), "2026-02") == 0);
            QLUINodeRT *cell20 = NULL;
            for (QLUINodeRT *c = ql_ui_node_first_child(dp_root); c != NULL;
                 c = ql_ui_node_next_sibling(c)) {
                if (ql_ui_node_has_class(ui, c, QL_KIT_DP_CELL) &&
                    strcmp(ql_ui_node_text(c), "20") == 0)
                    cell20 = c;
                for (QLUINodeRT *g = ql_ui_node_first_child(c); g != NULL;
                     g = ql_ui_node_next_sibling(g))
                    if (ql_ui_node_has_class(ui, g, QL_KIT_DP_CELL) &&
                        strcmp(ql_ui_node_text(g), "20") == 0)
                        cell20 = g;
            }
            QL_CHECK(cell20 != NULL);
            if (cell20 != NULL) {
                click_node(ui, cell20);
                QL_CHECK_EQ(ql_widget_get_int(dp, "value", &v), QL_OK);
                QL_CHECK_EQ(v, 20260220);
                key_node(ui, dp_root, QL_KEY_RIGHT);
                QL_CHECK_EQ(ql_widget_get_int(dp, "value", &v), QL_OK);
                QL_CHECK_EQ(v, 20260221);
            }
            ql_widget_destroy(dp);
        }

        /* ---------------- Popover ---------------- */
        QLWidget *pop = ql_widget_bind(ui, "pop");
        QL_CHECK(pop != NULL);
        if (pop != NULL) {
            QLUINodeRT *pop_root = ql_ui_find_by_id(ui, "pop");
            QLUINodeRT *content = ql_kit_find_desc(ui, pop_root, QL_KIT_POPOVER_CONTENT);
            QLUINodeRT *trigger = ql_kit_find_desc(ui, pop_root, QL_KIT_POPOVER_TRIGGER);
            QL_CHECK(content != NULL && trigger != NULL);
            if (content != NULL && trigger != NULL) {
                QL_CHECK_EQ(ql_ui_node_hidden(ui, content), 1);
                QL_CHECK_EQ(ql_widget_set_bool(pop, "open", 1), QL_OK);
                QL_CHECK_EQ(ql_ui_node_hidden(ui, content), 0);
                click_node(ui, trigger);
                QL_CHECK_EQ(ql_ui_node_hidden(ui, content), 1);
                QL_CHECK_EQ(ql_widget_set_bool(pop, "open", 1), QL_OK);
                key_node(ui, pop_root, QL_KEY_ESCAPE);
                QL_CHECK_EQ(ql_ui_node_hidden(ui, content), 1);
            }
            ql_widget_destroy(pop);
        }

        /* ---------------- VirtualList ---------------- */
        QLWidget *vl = ql_widget_bind(ui, "vl");
        QL_CHECK(vl != NULL);
        if (vl != NULL) {
            QL_CHECK_EQ(ql_widget_set_int(vl, "count", 20), QL_OK);
            QL_CHECK_EQ(ql_widget_set_int(vl, "first", 0), QL_OK);
            QL_CHECK_EQ(ql_widget_set_int(vl, "selected", 0), QL_OK);
            QLUINodeRT *vl_root = ql_ui_find_by_id(ui, "vl");
            QLUINodeRT *row0 = ql_kit_find_desc(ui, vl_root, QL_KIT_VLIST_ITEM);
            QL_CHECK(row0 != NULL);
            if (row0 != NULL)
                QL_CHECK(strcmp(ql_ui_node_text(row0), "Item 1") == 0);
            QL_CHECK_EQ(ql_widget_set_int(vl, "first", 8), QL_OK);
            if (row0 != NULL)
                QL_CHECK(strcmp(ql_ui_node_text(row0), "Item 9") == 0);
            key_node(ui, vl_root, QL_KEY_PAGE_DOWN);
            int first = 0;
            QL_CHECK_EQ(ql_widget_get_int(vl, "first", &first), QL_OK);
            QL_CHECK_EQ(first, 12);
            ql_widget_destroy(vl);
        }

        /* ---------------- ImageViewer ---------------- */
        QLWidget *iv = ql_widget_bind(ui, "iv");
        QL_CHECK(iv != NULL);
        if (iv != NULL) {
            QLUINodeRT *iv_root = ql_ui_find_by_id(ui, "iv");
            QLUINodeRT *imgs[2];
            int n = 0;
            for (QLUINodeRT *c = ql_ui_node_first_child(iv_root); c != NULL;
                 c = ql_ui_node_next_sibling(c))
                if (ql_ui_node_has_class(ui, c, QL_KIT_IVIEWER_IMAGE) && n < 2)
                    imgs[n++] = c;
            QL_CHECK_EQ(n, 2);
            if (n == 2) {
                QL_CHECK_EQ(ql_ui_node_hidden(ui, imgs[0]), 0);
                QL_CHECK_EQ(ql_ui_node_hidden(ui, imgs[1]), 1);
                QL_CHECK_EQ(ql_widget_set_int(iv, "index", 1), QL_OK);
                QL_CHECK_EQ(ql_ui_node_hidden(ui, imgs[0]), 1);
                QL_CHECK_EQ(ql_ui_node_hidden(ui, imgs[1]), 0);
                QLUINodeRT *next = ql_kit_find_desc(ui, iv_root, QL_KIT_IVIEWER_NEXT);
                QL_CHECK(next != NULL);
                if (next != NULL) {
                    click_node(ui, next);
                    QL_CHECK_EQ(ql_ui_node_hidden(ui, imgs[0]), 0);
                }
            }
            ql_widget_destroy(iv);
        }

        /* ---------------- TimePicker ---------------- */
        QLWidget *tp = ql_widget_bind(ui, "tp");
        QL_CHECK(tp != NULL);
        if (tp != NULL) {
            QL_CHECK_EQ(ql_widget_set_int(tp, "value", 935), QL_OK);
            int tv = 0;
            QL_CHECK_EQ(ql_widget_get_int(tp, "value", &tv), QL_OK);
            QL_CHECK_EQ(tv, 935);
            QLUINodeRT *up0 = ql_ui_find_by_class(ui, QL_KIT_TP_UP, 0);
            QL_CHECK(up0 != NULL);
            if (up0 != NULL) {
                click_node(ui, up0);
                QL_CHECK_EQ(ql_widget_get_int(tp, "value", &tv), QL_OK);
                QL_CHECK_EQ(tv, 1035);
                key_node(ui, ql_ui_find_by_id(ui, "tp"), QL_KEY_RIGHT);
                QL_CHECK_EQ(ql_widget_get_int(tp, "value", &tv), QL_OK);
                QL_CHECK_EQ(tv, 1135);
            }
            ql_widget_destroy(tp);
        }

        /* ---------------- CommandPalette ---------------- */
        QLWidget *cmd = ql_widget_bind(ui, "cmd");
        QL_CHECK(cmd != NULL);
        if (cmd != NULL) {
            QL_CHECK_EQ(ql_widget_on(cmd, "run", on_run, NULL), QL_OK);
            QLUINodeRT *input = ql_ui_find_by_id(ui, "cmd-input");
            QLUINodeRT *open_item = ql_ui_find_by_class(ui, QL_KIT_CMD_ITEM, 0);
            QLUINodeRT *save_item = ql_ui_find_by_class(ui, QL_KIT_CMD_ITEM, 1);
            QL_CHECK(input != NULL && open_item != NULL && save_item != NULL);
            if (input != NULL && open_item != NULL && save_item != NULL) {
                QL_CHECK_EQ(ql_ui_input_set_value(ui, input, "op"), QL_OK);
                value_node(ui, input, "op");
                QL_CHECK_EQ(ql_ui_node_hidden(ui, open_item), 0);
                QL_CHECK_EQ(ql_ui_node_hidden(ui, save_item), 1);
                key_node(ui, ql_ui_find_by_id(ui, "cmd"), QL_KEY_ENTER);
                QL_CHECK_EQ(run_count, 1);
            }
            ql_widget_destroy(cmd);
        }

        /* ---------------- Form 校验 ---------------- */
        QLWidget *form = ql_widget_bind(ui, "form");
        QLWidget *ff = ql_widget_bind(ui, "f-name");
        QLWidget *in = ql_widget_bind(ui, "in-name");
        QL_CHECK(form != NULL && ff != NULL && in != NULL);
        if (form != NULL && ff != NULL && in != NULL) {
            QL_CHECK_EQ(ql_widget_on(form, "submit", on_submit, NULL), QL_OK);
            QL_CHECK_EQ(ql_widget_on(form, "invalid", on_invalid, NULL), QL_OK);
            const QLKitRule rules[] = {
                { "in-name", "f-name", QL_KIT_RULE_REQUIRED, 0, NULL,
                  "不能为空" },
                { "in-name", "f-name", QL_KIT_RULE_MIN_LEN, 3, NULL,
                  "至少 3 个字符" },
            };
            int bad = -1;
            QL_CHECK_EQ(ql_kit_form_validate(form, rules, 2, &bad),
                        QL_ERR_INVAL);
            QL_CHECK_EQ(bad, 0);
            QL_CHECK_EQ(invalid_count, 1);
            const char *err = NULL;
            QL_CHECK_EQ(ql_widget_get_text(ff, "error", &err), QL_OK);
            QL_CHECK(strcmp(err, "不能为空") == 0);

            QL_CHECK_EQ(ql_widget_set_text(in, "value", "abcdef"), QL_OK);
            QL_CHECK_EQ(ql_kit_form_validate(form, rules, 2, &bad), QL_OK);
            QL_CHECK_EQ(submit_count, 1);
            QL_CHECK_EQ(ql_widget_get_text(ff, "error", &err), QL_OK);
            QL_CHECK(strcmp(err, "") == 0);
            ql_widget_destroy(in);
            ql_widget_destroy(ff);
            ql_widget_destroy(form);
        }
    }

    release();
QL_TEST_END()
