/**
 * @file    test_node_state.c
 * @brief   W2 运行时能力：状态位 / 显隐 / 文本所有权 / 节点级按键。
 *
 * 覆盖：
 *   - ql_ui_node_set_state(CHECKED/DISABLED) 能命中构建期变体；
 *   - 禁用祖先会清掉子树里的焦点；
 *   - set_hidden 走 display:none 并重新布局，unhide 回到基础样式；
 *   - set_text_copy 真的拷贝、可替换、被 set_text 接管后释放；
 *   - 节点级按键从焦点节点向父链冒泡，返回 1 即消费；
 *   - 退出时 bytes_live 归零（没有泄漏）。
 */
#include "../ql_test.h"

static int g_key_calls;
static int g_last_key;

static int on_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                  void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    QL_UNUSED(user);
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    g_key_calls++;
    g_last_key = (int)ev->key;
    return (ev->key == QL_KEY_ESCAPE) ? 1 : 0;   /* 只消费 Esc */
}

static void send_key(QLUIRoot *ui, uint32_t key, uint8_t type)
{
    QLInputEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = type;
    ev.key = key;
    ql_ui_input_event(ui, &ev);
}

QL_TEST_BEGIN("test_node_state")

    QLUIDoc *doc = ql_ui_load_html(
        "<div id=\"root\">"
        "  <div id=\"cb\" class=\"cb\"></div>"
        "  <button id=\"btn\" class=\"btn\">b</button>"
        "  <div id=\"panel\">p</div>"
        "  <div id=\"after\">a</div>"
        "  <div id=\"box\"><div id=\"kid\">k</div></div>"
        "  <div id=\"lbl\">label</div>"
        "  <div id=\"tr\" class=\"tr\"></div>"
        "</div>",
        "#root { width: 200px; height: 100px; }"
        ".cb { width: 18px; height: 18px; background-color: #F6F8FA; }"
        ".cb:checked { background-color: #0969DA; }"
        ".btn { width: 80px; height: 20px; background-color: #0969DA; }"
        ".btn:disabled { background-color: #E4E8ED; }"
        "#panel { width: 50px; height: 20px; background-color: #FF0000; }"
        ".tr { width: 10px; height: 10px; background-color: #000000;"
        "      transition: background-color 100ms; }"
        ".tr:checked { background-color: #FFFFFF; }");
    QL_CHECK(doc != NULL);

    QLUIRoot *ui = (doc != NULL) ? ql_ui_build(doc) : NULL;
    QL_CHECK(ui != NULL);

    QLUINodeRT *cb = ql_ui_find_by_id(ui, "cb");
    QLUINodeRT *btn = ql_ui_find_by_id(ui, "btn");
    QLUINodeRT *panel = ql_ui_find_by_id(ui, "panel");
    QLUINodeRT *after = ql_ui_find_by_id(ui, "after");
    QLUINodeRT *box = ql_ui_find_by_id(ui, "box");
    QLUINodeRT *kid = ql_ui_find_by_id(ui, "kid");
    QLUINodeRT *lbl = ql_ui_find_by_id(ui, "lbl");
    QL_CHECK(cb != NULL && btn != NULL && panel != NULL && after != NULL &&
             box != NULL && kid != NULL && lbl != NULL);

    ql_ui_layout(ui, 200, 100);

    /* ---------------- 1. :checked ---------------- */
    {
        const QLUIStyle *base = ql_ui_node_style(cb);
        QL_CHECK(base != NULL);
        QL_CHECK_EQ(ql_ui_node_state(ui, cb, QL_UI_STATE_CHECKED), 0);

        QL_CHECK_EQ(ql_ui_node_set_state(ui, cb, QL_UI_STATE_CHECKED, 1), QL_OK);
        QL_CHECK_EQ(ql_ui_node_state(ui, cb, QL_UI_STATE_CHECKED), 1);

        const QLUIStyle *on = ql_ui_node_style(cb);
        QL_CHECK(on != NULL && on != base);
        QL_CHECK(on->bg_color != base->bg_color);

        QL_CHECK_EQ(ql_ui_node_set_state(ui, cb, QL_UI_STATE_CHECKED, 0), QL_OK);
        QL_CHECK(ql_ui_node_style(cb) == base);
    }

    /* ---------------- 2. :disabled + 焦点清理 ---------------- */
    {
        const QLUIStyle *base = ql_ui_node_style(btn);
        QL_CHECK_EQ(ql_ui_node_set_state(ui, btn, QL_UI_STATE_DISABLED, 1), QL_OK);
        const QLUIStyle *dis = ql_ui_node_style(btn);
        QL_CHECK(dis != NULL && dis != base);
        QL_CHECK(dis->bg_color != base->bg_color);
        QL_CHECK_EQ(ql_ui_node_state(ui, btn, QL_UI_STATE_DISABLED), 1);

        ql_ui_set_focus_node(ui, kid);
        QL_CHECK(ql_ui_focus_node(ui) == kid);
        QL_CHECK_EQ(ql_ui_node_set_state(ui, box, QL_UI_STATE_DISABLED, 1), QL_OK);
        QL_CHECK(ql_ui_focus_node(ui) == NULL);
    }

    /* ---------------- 3. 非法参数 ---------------- */
    QL_CHECK_EQ(ql_ui_node_set_state(ui, cb, (QLUIState)99, 1), QL_ERR_INVAL);
    QL_CHECK_EQ(ql_ui_node_set_state(NULL, cb, QL_UI_STATE_CHECKED, 1), QL_ERR_INVAL);
    QL_CHECK_EQ(ql_ui_node_state(NULL, cb, QL_UI_STATE_CHECKED), -1);
    QL_CHECK_EQ(ql_ui_node_set_hidden(ui, NULL, 1), QL_ERR_INVAL);
    QL_CHECK_EQ(ql_ui_node_hidden(NULL, panel), -1);

    /* ---------------- 4. 显隐 ---------------- */
    {
        const QLUIStyle *base = ql_ui_node_style(panel);
        const ql_coord_t w0 = ql_ui_node_rect(panel).w;
        const ql_coord_t y_after0 = ql_ui_node_rect(after).y;
        QL_CHECK(w0 > 0);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, panel), 0);

        QL_CHECK_EQ(ql_ui_node_set_hidden(ui, panel, 1), QL_OK);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, panel), 1);
        QL_CHECK_EQ(ql_ui_node_style(panel)->display, QL_UI_DISPLAY_NONE);
        /* 后面的兄弟往上移：说明真的重新布局了 */
        QL_CHECK(ql_ui_node_rect(after).y < y_after0);

        QL_CHECK_EQ(ql_ui_node_set_hidden(ui, panel, 0), QL_OK);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, panel), 0);
        QL_CHECK(ql_ui_node_style(panel) == base);
        QL_CHECK_EQ(ql_ui_node_rect(after).y, y_after0);
    }

    /* ---------------- 5. 文本所有权 ---------------- */
    {
        char tmp[32];
        snprintf(tmp, sizeof(tmp), "first");

        QL_CHECK_EQ(ql_ui_set_text_copy(ui, lbl, tmp), QL_OK);
        snprintf(tmp, sizeof(tmp), "changed");        /* 改源缓冲 */
        QL_CHECK_STR(ql_ui_node_text(lbl), "first");  /* 节点是独立拷贝 */

        QL_CHECK_EQ(ql_ui_set_text_copy(ui, lbl, "second"), QL_OK);
        QL_CHECK_STR(ql_ui_node_text(lbl), "second");

        QL_CHECK_EQ(ql_ui_set_text_copy(ui, lbl, NULL), QL_OK);
        QL_CHECK_STR(ql_ui_node_text(lbl), "");

        /* set_text 接管：内部拷贝要被释放，且节点指向字面量 */
        QL_CHECK_EQ(ql_ui_set_text_copy(ui, lbl, "temp"), QL_OK);
        QL_CHECK_EQ(ql_ui_set_text(ui, lbl, "literal"), QL_OK);
        QL_CHECK_STR(ql_ui_node_text(lbl), "literal");

        QL_CHECK_EQ(ql_ui_set_text_copy(ui, box, "with-child?"), QL_ERR_INVAL);
        QL_CHECK_EQ(ql_ui_set_text_copy(ui, lbl, "x"), QL_OK);
        QL_CHECK_EQ(ql_ui_node_rect(lbl).w >= 0, 1);  /* 布局不受影响 */
    }

    /* ---------------- 6. 关闭过渡：迁移状态不重播动画 ---------------- */
    {
        QLUINodeRT *tr = ql_ui_find_by_id(ui, "tr");
        QL_CHECK(tr != NULL);
        const QLUIStyle *base = ql_ui_node_style(tr);
        QL_CHECK_EQ(ql_ui_transitions_enabled(ui), 1);

        /* 开着过渡：状态位已改，但生效样式还在起点（起点由过渡托管） */
        QL_CHECK_EQ(ql_ui_node_set_state(ui, tr, QL_UI_STATE_CHECKED, 1), QL_OK);
        QL_CHECK_EQ(ql_ui_node_style(tr)->bg_color, base->bg_color);

        /* 关掉过渡：正在跑的立刻结束，生效样式变成目标 */
        ql_ui_set_transitions_enabled(ui, 0);
        QL_CHECK_EQ(ql_ui_transitions_enabled(ui), 0);
        QL_CHECK(ql_ui_node_style(tr)->bg_color != base->bg_color);
        QL_CHECK_EQ(ql_ui_anim_tick(ui, 0), 0);

        /* 关着改状态：立即生效，不产生过渡 */
        QL_CHECK_EQ(ql_ui_node_set_state(ui, tr, QL_UI_STATE_CHECKED, 0), QL_OK);
        QL_CHECK_EQ(ql_ui_node_style(tr)->bg_color, base->bg_color);
        QL_CHECK_EQ(ql_ui_anim_tick(ui, 0), 0);

        ql_ui_set_transitions_enabled(ui, 1);
        QL_CHECK_EQ(ql_ui_transitions_enabled(ui), 1);
    }

    /* ---------------- 7. 节点级按键：焦点 → 父链 ---------------- */
    {
        QL_CHECK_EQ(ql_ui_set_node_key_cb(ui, box, on_key, NULL), QL_OK);

        g_key_calls = 0;
        ql_ui_set_focus_node(ui, kid);
        send_key(ui, QL_KEY_ESCAPE, QL_INPUT_KEY_DOWN);
        QL_CHECK_EQ(g_key_calls, 1);                  /* 从 kid 冒泡到 box */
        QL_CHECK_EQ(g_last_key, QL_KEY_ESCAPE);

        /* 未消费的键：回调照样被调用（然后继续走内置处理） */
        send_key(ui, 'a', QL_INPUT_KEY_DOWN);
        QL_CHECK_EQ(g_key_calls, 2);

        /* 没有焦点：不派发 */
        ql_ui_set_focus_node(ui, NULL);
        send_key(ui, QL_KEY_ESCAPE, QL_INPUT_KEY_DOWN);
        QL_CHECK_EQ(g_key_calls, 2);

        /* 解绑 */
        QL_CHECK_EQ(ql_ui_set_node_key_cb(ui, box, NULL, NULL), QL_OK);
        ql_ui_set_focus_node(ui, kid);
        send_key(ui, QL_KEY_ESCAPE, QL_INPUT_KEY_DOWN);
        QL_CHECK_EQ(g_key_calls, 2);

        /* 绑定点自己也能收到 */
        QL_CHECK_EQ(ql_ui_set_node_key_cb(ui, kid, on_key, NULL), QL_OK);
        send_key(ui, QL_KEY_ESCAPE, QL_INPUT_KEY_DOWN);
        QL_CHECK_EQ(g_key_calls, 3);
        QL_CHECK_EQ(ql_ui_set_node_key_cb(ui, kid, NULL, NULL), QL_OK);
    }

    ql_ui_free(ui);
    if (doc != NULL)
        ql_ui_doc_free(doc);

QL_TEST_END()
