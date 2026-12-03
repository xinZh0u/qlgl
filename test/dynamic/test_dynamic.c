/**
 * @file    test_dynamic.c
 * @brief   运行期建删/插入（P2）：create / destroy / move / 预留槽位。
 *
 * 契约：
 *   1. create 克隆整棵子树，已有节点**地址不变**（预留槽位，不 realloc）；
 *   2. destroy 摘链、标记 DEAD、清理节点级回调/焦点/过渡，槽位可复用；
 *   3. move 不搬节点数组，只改树链与 depth；
 *   4. 根节点不能当模板、不能删、不能移；不能移进自己的子树；
 *   5. 结构变化后 layout_dirty 置位，重排后新节点有正常盒子；
 *   6. set_text_copy() 的字符串克隆后各自独立，删一份不影响另一份；
 *   7. ql_ui_free() 之后不留内存。
 */
#include <stdio.h>
#include <string.h>

#include "../ql_test.h"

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

static QLUINodeRT *child_at(QLUINodeRT *p, int n)
{
    QLUINodeRT *c = (p != NULL) ? p->first_child : NULL;
    while (c != NULL && --n > 0)
        c = c->next_sibling;
    return c;
}

static int count_children(const QLUINodeRT *p)
{
    int n = 0;
    for (const QLUINodeRT *c = p->first_child; c != NULL; c = c->next_sibling)
        n++;
    return n;
}

static void count_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    (void)ui;
    (void)node;
    (*(int *)user)++;
}

QL_TEST_BEGIN("dynamic")
    /* 一个带子节点的行模板 + 尾部节点，用来验证整棵子树克隆 */
    QLUIRoot *ui = build(
        "<div id=r>"
        "  <div class=row><div class=cell>row</div></div>"
        "  <div id=tail class=tail>tail</div>"
        "</div>",
        "#r { width: 200px; height: 200px; }"
        ".row { width: 180px; height: 24px; }"
        ".cell { width: 100px; height: 20px; }"
        ".tail { width: 60px; height: 20px; }");
    QL_CHECK(ui != NULL);

    if (ui != NULL) {
        QL_CHECK(ql_ui_dynamic_tree_supported());
        QL_CHECK(ql_ui_node_capacity(ui) >= ui->node_count);
        QL_CHECK_EQ(ql_ui_node_active_count(ui), ui->node_count);

        QLUINodeRT *root = ql_ui_root_node(ui);
        QLUINodeRT *tpl = child_at(root, 1);
        QLUINodeRT *tail = child_at(root, 2);
        QL_CHECK(root != NULL && tpl != NULL && tail != NULL);
        QL_CHECK(tpl->first_child != NULL);

        const uint16_t base = ui->node_count;
        const ql_ui_node_id_t tpl_id = ql_ui_node_id(ui, tpl);

        /* ---------- 1. 克隆整棵子树，插到 tail 前面 ---------- */
        QLUINodeRT *n1 = ql_ui_node_create(ui, tpl, root, tail);
        QL_CHECK(n1 != NULL);
        if (n1 != NULL) {
            QL_CHECK_EQ(ui->node_count, base + 2u);   /* row + cell */
            QL_CHECK_EQ(ql_ui_node_active_count(ui), base + 2u);
            QL_CHECK(n1->parent == root);
            QL_CHECK(n1->next_sibling == tail);
            QL_CHECK_EQ(n1->depth, 1u);
            QL_CHECK(n1->first_child != NULL);
            QL_CHECK_EQ(n1->first_child->depth, 2u);
            QL_CHECK(n1->style == tpl->style);        /* 样式共享只读 */
            QL_CHECK(n1->text == tpl->text);
            QL_CHECK(ql_ui_node_alive(n1));
            QL_CHECK(ql_ui_node_id(ui, n1) != 0);
            QL_CHECK(ql_ui_node_by_id(ui, ql_ui_node_id(ui, n1)) == n1);
            /* 已有节点地址不变 */
            QL_CHECK(ql_ui_node_id(ui, tpl) == tpl_id);
            QL_CHECK(ql_ui_root_node(ui) == root);
        }

        /* ---------- 2. 追加 + 布局 ---------- */
        QLUINodeRT *n2 = ql_ui_node_create(ui, tpl, root, NULL);
        QL_CHECK(n2 != NULL);
        if (n2 != NULL) {
            QL_CHECK(n2->next_sibling == NULL);
            QL_CHECK(n2->parent == root);
        }
        QL_CHECK_EQ(count_children(root), 4);
        QL_CHECK(ql_ui_layout_dirty(ui));
        ql_ui_layout(ui, 200, 200);
        QL_CHECK(!ql_ui_layout_dirty(ui));
        if (n1 != NULL) {
            QLRect r = ql_ui_node_rect(n1);
            QL_CHECK(r.w > 0 && r.h > 0);
            QL_CHECK(ql_ui_node_rect(n1->first_child).w > 0);
        }

        /* ---------- 3. destroy：摘链、DEAD、槽位复用 ---------- */
        if (n1 != NULL) {
            const ql_ui_node_id_t dead_id = ql_ui_node_id(ui, n1);
            QL_CHECK_EQ(ql_ui_node_destroy(ui, n1), QL_OK);
            QL_CHECK(!ql_ui_node_alive(n1));
            QL_CHECK(ql_ui_node_id(ui, n1) == 0);
            QL_CHECK(ql_ui_node_by_id(ui, dead_id) == NULL);
            QL_CHECK_EQ(ql_ui_node_active_count(ui), base + 2u);
            QL_CHECK(ql_ui_layout_dirty(ui));
            /* 兄弟链：n2 是追加的，所以在 tail 后面 */
            QL_CHECK(root->first_child == tpl);
            QL_CHECK(tpl->next_sibling == tail);
            if (tail != NULL)
                QL_CHECK(tail->next_sibling == n2);
            if (n2 != NULL)
                QL_CHECK(n2->next_sibling == NULL);

            QLUINodeRT *n3 = ql_ui_node_create(ui, tpl, root, n2);
            QL_CHECK(n3 == n1);                   /* 刚释放的槽位优先复用 */
            QL_CHECK(ql_ui_node_alive(n3));
            QL_CHECK(n3->next_sibling == n2);
            QL_CHECK(n3->parent == root);
            QL_CHECK_EQ(ql_ui_node_active_count(ui), base + 4u);

            /* ---------- 4. move：只改树链与 depth ---------- */
            QL_CHECK_EQ(ql_ui_node_move(ui, n3, root, root->first_child), QL_OK);
            QL_CHECK(root->first_child == n3);
            QL_CHECK(n3->next_sibling == tpl);
            QL_CHECK_EQ(n3->depth, 1u);

            QL_CHECK_EQ(ql_ui_node_move(ui, n3, tpl, NULL), QL_OK);
            QL_CHECK(n3->parent == tpl);
            QL_CHECK_EQ(n3->depth, 2u);
            QL_CHECK_EQ(ql_ui_node_move(ui, n3, root, tail), QL_OK);
            QL_CHECK(n3->parent == root);
            QL_CHECK_EQ(n3->depth, 1u);
            QL_CHECK(n3->next_sibling == tail);
        }

        /* ---------- 5. 非法操作 ---------- */
        QL_CHECK_EQ(ql_ui_node_destroy(ui, root), QL_ERR_INVAL);
        QL_CHECK_EQ(ql_ui_node_move(ui, root, root, NULL), QL_ERR_INVAL);
        QL_CHECK(ql_ui_node_create(ui, root, root, NULL) == NULL);
        QL_CHECK_EQ(ql_ui_node_move(ui, tpl, tpl->first_child, NULL),
                    QL_ERR_INVAL);                /* 不能挪进自己的子树 */

        /* ---------- 6. 克隆 set_text_copy 的文本要独立 ---------- */
        QLUINodeRT *cell_tpl = tpl->first_child;
        QL_CHECK_EQ(ql_ui_set_text_copy(ui, cell_tpl, "hello"), QL_OK);
        QLUINodeRT *c1 = ql_ui_node_create(ui, cell_tpl, root, tail);
        QL_CHECK(c1 != NULL);
        if (c1 != NULL) {
            QL_CHECK(c1->text != NULL);
            QL_CHECK(strcmp(c1->text, "hello") == 0);
            QL_CHECK(c1->text != cell_tpl->text);  /* 独立副本 */
            QL_CHECK_EQ(ql_ui_node_destroy(ui, c1), QL_OK);
            QL_CHECK(cell_tpl->text != NULL);
            QL_CHECK(strcmp(cell_tpl->text, "hello") == 0);
        }

        /* ---------- 7. 回调清理：只删死节点上的绑定 ---------- */
        int hits = 0;
        QLUINodeRT *n4 = ql_ui_node_create(ui, tpl, root, tail);
        QL_CHECK(n4 != NULL);
        if (n4 != NULL) {
            QL_CHECK_EQ(ql_ui_set_node_click_cb(ui, n4, count_click, &hits), QL_OK);
            QL_CHECK_EQ(ql_ui_set_node_click_cb(ui, root, count_click, &hits), QL_OK);
            const uint8_t before = ui->click_bind_count;
            QL_CHECK_EQ(ql_ui_node_destroy(ui, n4), QL_OK);
            QL_CHECK_EQ(ui->click_bind_count, before - 1u);
            /* 根节点上的绑定还在 */
            int found = 0;
            for (uint8_t i = 0; i < ui->click_bind_count; i++)
                if (ui->click_binds[i].node == root)
                    found = 1;
            QL_CHECK(found);
            QL_CHECK_EQ(ql_ui_set_node_click_cb(ui, root, NULL, NULL), QL_OK);
        }
    }

    release();
QL_TEST_END()
