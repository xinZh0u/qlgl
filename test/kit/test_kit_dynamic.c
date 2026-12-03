/**
 * @file    test_kit_dynamic.c
 * @brief   P2 与官方 Kit 的集成：List/Table refresh、Widget 自动销毁。
 */
#include <stdio.h>
#include <string.h>

#include "../ql_test.h"
#include "ql_kit.h"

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

QL_TEST_BEGIN("kit_dynamic")
    QL_CHECK_EQ(ql_kit_register_all(), QL_OK);

    /* ---------------- 1. List：create + refresh ---------------- */
    {
        QLUIRoot *ui = build(
            "<div id=list class=ql-list>"
            "  <div class=ql-list-item>one</div>"
            "</div>",
            ".ql-list { width: 200px; }"
            ".ql-list-item { height: 24px; }");
        QL_CHECK(ui != NULL);
        if (ui != NULL) {
            QLWidget *list = ql_widget_bind(ui, "list");
            QL_CHECK(list != NULL);
            QLUINodeRT *root = ql_ui_find_by_id(ui, "list");
            QLUINodeRT *tpl = root->first_child;
            int sel = 0;
            QL_CHECK_EQ(ql_widget_get_int(list, "selected", &sel), QL_OK);

            QLUINodeRT *two = ql_ui_node_create(ui, tpl, root, NULL);
            QL_CHECK(two != NULL);
            (void)ql_ui_set_text_copy(ui, two, "two");
            QL_CHECK_EQ(ql_kit_list_refresh(list), QL_OK);
            QL_CHECK_EQ(ql_widget_set_int(list, "selected", 1), QL_OK);
            QL_CHECK_EQ(ql_ui_node_state(ui, two, QL_UI_STATE_CHECKED), 1);

            QLUINodeRT *three = ql_ui_node_create(ui, tpl, root, NULL);
            QL_CHECK(three != NULL);
            QL_CHECK_EQ(ql_kit_list_refresh(list), QL_OK);
            QL_CHECK_EQ(ql_widget_set_int(list, "selected", 2), QL_OK);
            QL_CHECK_EQ(ql_ui_node_state(ui, three, QL_UI_STATE_CHECKED), 1);

            /* 删掉当前选中行：refresh 后 selected 夹到 1 */
            QL_CHECK_EQ(ql_ui_node_destroy(ui, three), QL_OK);
            QL_CHECK_EQ(ql_kit_list_refresh(list), QL_OK);
            QL_CHECK_EQ(ql_widget_get_int(list, "selected", &sel), QL_OK);
            QL_CHECK_EQ(sel, 1);
            ql_widget_destroy(list);
        }
        release();
    }

    /* ---------------- 2. Table：create + refresh ---------------- */
    {
        QLUIRoot *ui = build(
            "<table id=tbl class=ql-table>"
            "  <thead><tr><th>h</th></tr></thead>"
            "  <tbody><tr class=ql-row><td>one</td></tr></tbody>"
            "</table>",
            ".ql-table { width: 200px; }");
        QL_CHECK(ui != NULL);
        if (ui != NULL) {
            QLWidget *tbl = ql_widget_bind(ui, "tbl");
            QL_CHECK(tbl != NULL);
            QLUINodeRT *root = ql_ui_find_by_id(ui, "tbl");
            QLUINodeRT *tpl = ql_ui_find_by_class(ui, "ql-row", 0);
            QL_CHECK(root != NULL && tpl != NULL);
            if (root != NULL && tpl != NULL) {
                QLUINodeRT *two = ql_ui_node_create(ui, tpl, tpl->parent, NULL);
                QL_CHECK(two != NULL);
                if (two != NULL)
                    (void)ql_ui_set_text_copy(ui, two->first_child, "two");
                QL_CHECK_EQ(ql_kit_table_refresh(tbl), QL_OK);
                QL_CHECK_EQ(ql_widget_set_int(tbl, "selected", 1), QL_OK);
                if (two != NULL)
                    QL_CHECK_EQ(ql_ui_node_state(ui, two, QL_UI_STATE_CHECKED), 1);
            }
            ql_widget_destroy(tbl);
        }
        release();
    }

    /* ---------------- 3. destroy 子树时自动销毁 Widget ---------------- */
    {
        QLUIRoot *ui = build(
            "<div id=top><div id=box><div id=btn class=ql-button>hi</div></div></div>",
            ".ql-button { width: 80px; height: 24px; }");
        QL_CHECK(ui != NULL);
        if (ui != NULL) {
            QLWidget *btn = ql_widget_bind(ui, "btn");
            QL_CHECK(btn != NULL);
            QL_CHECK(ql_widget_is_alive(btn));
            const uint16_t live = ql_widget_live_count();
            QLUINodeRT *box = ql_ui_find_by_id(ui, "box");
            QL_CHECK_EQ(ql_ui_node_destroy(ui, box), QL_OK);
            QL_CHECK(!ql_widget_is_alive(btn));
            QL_CHECK_EQ(ql_widget_live_count(), live - 1u);
            /* 已经销毁的 Widget 再 destroy 是幂等的 */
            ql_widget_destroy(btn);
        }
        release();
    }

QL_TEST_END()
