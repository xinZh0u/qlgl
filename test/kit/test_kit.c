/**
 * @file    test_kit.c
 * @brief   官方 Widget Kit：Button / Switch / Tabs 的行为测试。
 *
 * 走的是和第三方完全相同的一条路：
 *     ql_kit_register_all() → ql_widget_bind() → set/get/on
 * 覆盖点击、键盘、状态位、面板显隐和禁用。
 */
#include "../ql_test.h"

#include "ql_kit.h"

static int g_tab_events;
static int g_tab_value;
static int g_switch_events;
static int g_switch_value;
static int g_button_events;
static int g_input_events;
static int g_dialog_events;
static int g_dialog_value;
static int g_toast_events;
static int g_more_events;
static int g_data_events;
static int g_data_value;
static int g_data_activate;
static int g_click_events;
static int g_more_value;
static int g_select_events;
static char g_last_text[64];

static void on_tab(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(user);
    QL_CHECK_STR(event, "change");
    g_tab_events++;
    g_tab_value = *(const int *)data;
}

static void on_switch(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    g_switch_events++;
    g_switch_value = *(const int *)data;
}

static void on_click(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(data);
    QL_UNUSED(user);
    QL_CHECK_STR(event, "click");
    g_click_events++;
}

static void on_data(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(user);
    QL_UNUSED(event);
    g_data_events++;
    g_data_value = *(const int *)data;
}

static void on_activate(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(user);
    QL_CHECK_STR(event, "activate");
    g_data_activate = *(const int *)data;
}

static void on_more(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(event);
    QL_UNUSED(user);
    g_more_events++;
    g_more_value = *(const int *)data;
}

static void on_dialog(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(user);
    QL_CHECK_STR(event, "change");
    g_dialog_events++;
    g_dialog_value = *(const int *)data;
}

static void on_toast(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(data);
    QL_UNUSED(user);
    QL_CHECK_STR(event, "dismiss");
    g_toast_events++;
}

static void on_input(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(user);
    QL_CHECK_STR(event, "change");
    g_input_events++;
    snprintf(g_last_text, sizeof(g_last_text), "%s", (const char *)data);
}

static void on_select(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(user);
    QL_CHECK_STR(event, "change");
    g_select_events++;
    snprintf(g_last_text, sizeof(g_last_text), "%s", (const char *)data);
}

static void on_button(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(data);
    QL_UNUSED(user);
    QL_CHECK_STR(event, "click");
    g_button_events++;
}

static void click_node(QLUIRoot *ui, QLUINodeRT *node)
{
    QLRect r = ql_ui_node_rect(node);
    const ql_coord_t x = (ql_coord_t)(r.x + r.w / 2);
    const ql_coord_t y = (ql_coord_t)(r.y + r.h / 2);
    (void)ql_ui_pointer_down(ui, x, y);
    (void)ql_ui_pointer_up(ui, x, y);
}

static void send_key(QLUIRoot *ui, uint32_t key)
{
    QLInputEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = QL_INPUT_KEY_DOWN;
    ev.key = key;
    ql_ui_input_event(ui, &ev);
}

QL_TEST_BEGIN("test_kit")

    QL_CHECK_EQ(ql_kit_register_all(), QL_OK);
    QL_CHECK_EQ(ql_kit_register_all(), QL_OK);         /* 幂等 */

    QLUIDoc *doc = ql_ui_load_html(
        "<div id=\"root\">"
        "  <div id=\"tabs\" class=\"ql-tabs\">"
        "    <div class=\"ql-tab\">One</div>"
        "    <div class=\"ql-tab\">Two</div>"
        "    <div id=\"p1\" class=\"ql-panel\">panel1</div>"
        "    <div id=\"p2\" class=\"ql-panel\">panel2</div>"
        "  </div>"
        "  <div id=\"sw\" class=\"ql-switch\"><div class=\"ql-switch-knob\"></div></div>"
        "  <div id=\"sw-off\" class=\"ql-switch\"><div class=\"ql-switch-knob\"></div></div>"
        "  <div id=\"btn\" class=\"ql-button\">Save</div>"
        "  <div id=\"btn-off\" class=\"ql-button\">Off</div>"
        "  <div id=\"in1\" class=\"ql-input\">"
        "    <input class=\"ql-input-control\" type=\"text\" value=\"abc\"></div>"
        "  <div id=\"in2\" class=\"ql-input\">"
        "    <input class=\"ql-input-control\" type=\"text\"></div>"
        "  <div id=\"sel\" class=\"ql-select\">"
        "    <select class=\"ql-select-control\">"
        "      <option>Red</option><option>Green</option><option>Blue</option>"
        "    </select></div>"
        "  <div id=\"ff\" class=\"ql-form-field\">"
        "    <div class=\"ql-form-label\">Name</div>"
        "    <div class=\"ql-form-help\">help</div>"
        "    <div class=\"ql-form-error\">err</div></div>"
        "</div>",
        "#root { width: 400px; height: 300px; }"
        ".ql-tabs { width: 360px; height: 120px; }"
        ".ql-tab { width: 70px; height: 24px; background-color: #EEEEEE; }"
        ".ql-tab:checked { background-color: #0969DA; }"
        ".ql-panel { width: 320px; height: 60px; }"
        ".ql-switch { width: 44px; height: 24px; background-color: #CCCCCC; }"
        ".ql-switch:checked { background-color: #0969DA; }"
        ".ql-switch-knob { width: 18px; height: 18px; }"
        ".ql-button { width: 80px; height: 24px; }"
        ".ql-button:disabled { background-color: #DDDDDD; }");
    QL_CHECK(doc != NULL);

    QLUIRoot *ui = (doc != NULL) ? ql_ui_build(doc) : NULL;
    QL_CHECK(ui != NULL);
    ql_ui_layout(ui, 400, 300);

    QLUINodeRT *tabs_root = ql_ui_find_by_id(ui, "tabs");
    QLUINodeRT *tab1 = ql_ui_find_by_class(ui, "ql-tab", 0);
    QLUINodeRT *tab2 = ql_ui_find_by_class(ui, "ql-tab", 1);
    QLUINodeRT *p1 = ql_ui_find_by_id(ui, "p1");
    QLUINodeRT *p2 = ql_ui_find_by_id(ui, "p2");
    QLUINodeRT *sw_node = ql_ui_find_by_id(ui, "sw");
    QLUINodeRT *sw_off_node = ql_ui_find_by_id(ui, "sw-off");
    QLUINodeRT *btn_node = ql_ui_find_by_id(ui, "btn");
    QLUINodeRT *btn_off_node = ql_ui_find_by_id(ui, "btn-off");
    QL_CHECK(tabs_root != NULL && tab1 != NULL && tab2 != NULL && p1 != NULL &&
             p2 != NULL && sw_node != NULL && sw_off_node != NULL &&
             btn_node != NULL && btn_off_node != NULL);

    QLWidget *tabs = ql_widget_bind(ui, "tabs");
    QLWidget *sw = ql_widget_bind(ui, "sw");
    QLWidget *sw_off = ql_widget_bind(ui, "sw-off");
    QLWidget *btn = ql_widget_bind(ui, "btn");
    QLWidget *btn_off = ql_widget_bind(ui, "btn-off");
    QLWidget *in1 = ql_widget_bind(ui, "in1");
    QLWidget *in2 = ql_widget_bind(ui, "in2");
    QLWidget *sel = ql_widget_bind(ui, "sel");
    QLWidget *ff = ql_widget_bind(ui, "ff");
    QL_CHECK(in1 != NULL && in2 != NULL && sel != NULL && ff != NULL);
    QL_CHECK(tabs != NULL && sw != NULL && sw_off != NULL && btn != NULL &&
             btn_off != NULL);
    QL_CHECK_EQ(ql_widget_count(), 9);

    /* ---------------- Tabs：初始选中 0 ---------------- */
    {
        int sel = -1;
        QL_CHECK_EQ(ql_widget_manifest(tabs)->id[0], 'q');
        QL_CHECK_EQ(ql_widget_get_int(tabs, "selected", &sel), QL_OK);
        QL_CHECK_EQ(sel, 0);
        QL_CHECK_EQ(ql_ui_node_state(ui, tab1, QL_UI_STATE_CHECKED), 1);
        QL_CHECK_EQ(ql_ui_node_state(ui, tab2, QL_UI_STATE_CHECKED), 0);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, p1), 0);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, p2), 1);

        QL_CHECK_EQ(ql_widget_on(tabs, "change", on_tab, NULL), QL_OK);
        click_node(ui, tab2);
        QL_CHECK_EQ(g_tab_events, 1);
        QL_CHECK_EQ(g_tab_value, 1);
        QL_CHECK_EQ(ql_widget_get_int(tabs, "selected", &sel), QL_OK);
        QL_CHECK_EQ(sel, 1);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, p1), 1);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, p2), 0);
        QL_CHECK_EQ(ql_ui_node_state(ui, tab2, QL_UI_STATE_CHECKED), 1);
    }

    /* ---------------- Tabs：键盘 ← / Home / End ---------------- */
    {
        ql_ui_set_focus_node(ui, tabs_root);
        QL_CHECK(ql_ui_focus_node(ui) == tabs_root);
        send_key(ui, QL_KEY_LEFT);
        QL_CHECK_EQ(g_tab_value, 0);
        send_key(ui, QL_KEY_END);
        QL_CHECK_EQ(g_tab_value, 1);
        send_key(ui, QL_KEY_HOME);
        QL_CHECK_EQ(g_tab_value, 0);
        QL_CHECK_EQ(g_tab_events, 4);
        QL_CHECK_EQ(ql_widget_set_int(tabs, "selected", 1), QL_OK);
        QL_CHECK_EQ(g_tab_value, 1);
        QL_CHECK_EQ(ql_widget_set_int(tabs, "selected", 99), QL_OK);
        QL_CHECK_EQ(g_tab_value, 1);                 /* 夹到最后一个，没变化 */
    }

    /* ---------------- Switch：点击 / 键盘 / 禁用 ---------------- */
    {
        int on = 0;
        QL_CHECK_EQ(ql_widget_get_bool(sw, "checked", &on), QL_OK);
        QL_CHECK_EQ(on, 0);
        QL_CHECK_EQ(ql_widget_on(sw, "change", on_switch, NULL), QL_OK);

        click_node(ui, sw_node);
        QL_CHECK_EQ(g_switch_events, 1);
        QL_CHECK_EQ(g_switch_value, 1);
        QL_CHECK_EQ(ql_widget_get_bool(sw, "checked", &on), QL_OK);
        QL_CHECK_EQ(on, 1);
        QL_CHECK_EQ(ql_ui_node_state(ui, sw_node, QL_UI_STATE_CHECKED), 1);

        ql_ui_set_focus_node(ui, sw_node);
        QL_CHECK(ql_ui_focus_node(ui) == sw_node);
        send_key(ui, QL_KEY_SPACE);
        QL_CHECK_EQ(g_switch_value, 0);
        QL_CHECK_EQ(g_switch_events, 2);

        /* 程序改属性也会发事件 */
        QL_CHECK_EQ(ql_widget_set_bool(sw, "checked", 1), QL_OK);
        QL_CHECK_EQ(g_switch_events, 3);
        QL_CHECK_EQ(g_switch_value, 1);

        /* 禁用后点击/键盘都不动 */
        QL_CHECK_EQ(ql_widget_set_bool(sw_off, "disabled", 1), QL_OK);
        QL_CHECK_EQ(ql_ui_node_state(ui, sw_off_node, QL_UI_STATE_DISABLED), 1);
        g_switch_events = 0;
        click_node(ui, sw_off_node);
        QL_CHECK_EQ(g_switch_events, 0);
        QL_CHECK_EQ(ql_widget_get_bool(sw_off, "checked", &on), QL_OK);
        QL_CHECK_EQ(on, 0);
    }

    /* ---------------- Button：点击 / 键盘 / 禁用 ---------------- */
    {
        QL_CHECK_EQ(ql_widget_on(btn, "click", on_button, NULL), QL_OK);
        click_node(ui, btn_node);
        QL_CHECK_EQ(g_button_events, 1);

        ql_ui_set_focus_node(ui, btn_node);
        QL_CHECK(ql_ui_focus_node(ui) == btn_node);
        send_key(ui, QL_KEY_ENTER);
        QL_CHECK_EQ(g_button_events, 2);
        send_key(ui, QL_KEY_SPACE);
        QL_CHECK_EQ(g_button_events, 3);

        QL_CHECK_EQ(ql_widget_set_bool(btn_off, "disabled", 1), QL_OK);
        g_button_events = 0;
        click_node(ui, btn_off_node);
        QL_CHECK_EQ(g_button_events, 0);

        /* label prop 走 set_text_copy */
        QL_CHECK_EQ(ql_widget_set_text(btn, "label", "保存"), QL_OK);
        QL_CHECK_STR(ql_ui_node_text(btn_node), "保存");
    }

    /* ---------------- Input：值 / 输入 / 禁用 ---------------- */
    {
        const char *v = NULL;
        QL_CHECK_EQ(ql_widget_get_text(in1, "value", &v), QL_OK);
        QL_CHECK_STR(v, "abc");

        QL_CHECK_EQ(ql_widget_set_text(in1, "value", "hello"), QL_OK);
        QL_CHECK_EQ(ql_widget_get_text(in1, "value", &v), QL_OK);
        QL_CHECK_STR(v, "hello");

        QL_CHECK_EQ(ql_widget_on(in1, "change", on_input, NULL), QL_OK);
        QLUINodeRT *ctrl = ql_ui_find_by_class(ui, "ql-input-control", 0);
        QL_CHECK(ctrl != NULL);
        ql_ui_set_focus_node(ui, ctrl);
        QL_CHECK(ql_ui_focus_node(ui) == ctrl);

        QLInputEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = QL_INPUT_TEXT;
        snprintf(ev.text, sizeof(ev.text), "X");
        ql_ui_input_event(ui, &ev);
        QL_CHECK_EQ(g_input_events, 1);
        QL_CHECK_STR(g_last_text, "helloX");
        QL_CHECK_EQ(ql_widget_get_text(in1, "value", &v), QL_OK);
        QL_CHECK_STR(v, "helloX");

        /* 另一个输入框的 Widget 不应该收到事件 */
        QL_CHECK_EQ(ql_widget_on(in2, "change", on_input, NULL), QL_OK);
        g_input_events = 0;
        ev.type = QL_INPUT_TEXT;
        snprintf(ev.text, sizeof(ev.text), "Y");
        ql_ui_input_event(ui, &ev);
        QL_CHECK_EQ(g_input_events, 1);       /* 只有 in1 的绑定被调用 */
        QL_CHECK_STR(g_last_text, "helloXY");

        /* 禁用：焦点被清掉，后续字符不再进入 */
        ql_ui_set_focus_node(ui, ctrl);
        QL_CHECK(ql_ui_focus_node(ui) == ctrl);
        QL_CHECK_EQ(ql_widget_set_bool(in1, "disabled", 1), QL_OK);
        QL_CHECK(ql_ui_focus_node(ui) == NULL);
        g_input_events = 0;
        ev.type = QL_INPUT_TEXT;
        snprintf(ev.text, sizeof(ev.text), "Z");
        ql_ui_input_event(ui, &ev);
        QL_CHECK_EQ(g_input_events, 0);
        QL_CHECK_EQ(ql_widget_get_text(in1, "value", &v), QL_OK);
        QL_CHECK_STR(v, "helloXY");
    }

    /* ---------------- Select：程序选择 / 事件 ---------------- */
    {
        int idx = -1;
        QL_CHECK_EQ(ql_widget_get_int(sel, "selected", &idx), QL_OK);
        QL_CHECK_EQ(idx, 0);
        QL_CHECK_EQ(ql_widget_on(sel, "change", on_select, NULL), QL_OK);

        g_select_events = 0;
        QL_CHECK_EQ(ql_widget_set_int(sel, "selected", 2), QL_OK);
        QL_CHECK_EQ(g_select_events, 1);
        QL_CHECK_STR(g_last_text, "Blue");
        QL_CHECK_EQ(ql_widget_get_int(sel, "selected", &idx), QL_OK);
        QL_CHECK_EQ(idx, 2);

        QL_CHECK_EQ(ql_widget_set_int(sel, "selected", 99), QL_OK);  /* 夹到末尾 */
        QL_CHECK_EQ(ql_widget_get_int(sel, "selected", &idx), QL_OK);
        QL_CHECK_EQ(idx, 2);
    }

    /* ---------------- FormField：label / help / error 显隐 ---------------- */
    {
        const char *v = NULL;
        QL_CHECK_EQ(ql_widget_get_text(ff, "label", &v), QL_OK);
        QL_CHECK_STR(v, "Name");
        QL_CHECK_EQ(ql_widget_get_text(ff, "error", &v), QL_OK);
        QL_CHECK_STR(v, "err");

        QLUINodeRT *err = ql_ui_find_by_class(ui, "ql-form-error", 0);
        QL_CHECK(err != NULL);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, err), 1);   /* 初始收起 */

        QL_CHECK_EQ(ql_widget_set_text(ff, "error", "必填"), QL_OK);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, err), 0);
        QL_CHECK_EQ(ql_widget_set_text(ff, "error", ""), QL_OK);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, err), 1);

        QL_CHECK_EQ(ql_widget_set_text(ff, "label", "昵称"), QL_OK);
        QL_CHECK_EQ(ql_widget_get_text(ff, "label", &v), QL_OK);
        QL_CHECK_STR(v, "昵称");
        QL_CHECK_EQ(ql_widget_set_text(ff, "help", "2–20 个字符"), QL_OK);
    }

    /* ---------------- 换主题：销毁 → 换 root → 重绑 → 迁移 ---------------- */
    {
        QL_CHECK_EQ(ql_widget_set_int(tabs, "selected", 1), QL_OK);
        QL_CHECK_EQ(ql_widget_set_bool(sw, "checked", 1), QL_OK);

        ql_widget_destroy(ff);
        ql_widget_destroy(sel);
        ql_widget_destroy(in2);
        ql_widget_destroy(in1);
        ql_widget_destroy(btn_off);
        ql_widget_destroy(btn);
        ql_widget_destroy(sw_off);
        ql_widget_destroy(sw);
        ql_widget_destroy(tabs);
        QL_CHECK_EQ(ql_widget_count(), 0);

        /* 旧 root 必须在 Widget 之后释放（它们已经把 click/key 绑定摘掉了） */
        ql_ui_free(ui);
        if (doc != NULL)
            ql_ui_doc_free(doc);

        doc = ql_ui_load_html(
            "<div id=\"root\">"
            "  <div id=\"tabs\" class=\"ql-tabs\">"
            "    <div class=\"ql-tab\">One</div>"
            "    <div class=\"ql-tab\">Two</div>"
            "    <div id=\"p1\" class=\"ql-panel\">panel1</div>"
            "    <div id=\"p2\" class=\"ql-panel\">panel2</div>"
            "  </div>"
            "  <div id=\"sw\" class=\"ql-switch\"><div class=\"ql-switch-knob\"></div></div>"
            "  <div id=\"sw-off\" class=\"ql-switch\"><div class=\"ql-switch-knob\"></div></div>"
            "  <div id=\"btn\" class=\"ql-button\">Save</div>"
            "  <div id=\"btn-off\" class=\"ql-button\">Off</div>"
            "</div>",
            "#root { width: 400px; height: 300px; background-color: #101010; }"
            ".ql-tabs { width: 360px; height: 120px; }"
            ".ql-tab { width: 70px; height: 24px; }"
            ".ql-panel { width: 320px; height: 60px; }"
            ".ql-switch { width: 44px; height: 24px; }");
        QL_CHECK(doc != NULL);
        ui = (doc != NULL) ? ql_ui_build(doc) : NULL;
        QL_CHECK(ui != NULL);
        ql_ui_layout(ui, 400, 300);

        tabs = ql_widget_bind(ui, "tabs");
        sw = ql_widget_bind(ui, "sw");
        sw_off = ql_widget_bind(ui, "sw-off");
        btn = ql_widget_bind(ui, "btn");
        btn_off = ql_widget_bind(ui, "btn-off");
        QL_CHECK(tabs != NULL && sw != NULL && sw_off != NULL && btn != NULL &&
                 btn_off != NULL);

        /* 迁移状态：应用自己按 id 搬，Widget 不记得旧实例 */
        QL_CHECK_EQ(ql_widget_set_int(tabs, "selected", 1), QL_OK);
        QL_CHECK_EQ(ql_widget_set_bool(sw, "checked", 1), QL_OK);
        QL_CHECK_EQ(ql_widget_set_bool(sw_off, "disabled", 1), QL_OK);

        int v = -1;
        int on = 0;
        QL_CHECK_EQ(ql_widget_get_int(tabs, "selected", &v), QL_OK);
        QL_CHECK_EQ(v, 1);
        QL_CHECK_EQ(ql_widget_get_bool(sw, "checked", &on), QL_OK);
        QL_CHECK_EQ(on, 1);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, ql_ui_find_by_id(ui, "p1")), 1);
        QL_CHECK_EQ(ql_ui_node_hidden(ui, ql_ui_find_by_id(ui, "p2")), 0);
    }

    /* ---------------- 销毁顺序与泄漏 ---------------- */
    ql_widget_destroy(btn_off);
    ql_widget_destroy(btn);
    ql_widget_destroy(sw_off);
    ql_widget_destroy(sw);
    ql_widget_destroy(tabs);
    QL_CHECK_EQ(ql_widget_count(), 0);
    ql_widget_reset();
    QL_CHECK_EQ(ql_widget_type_count(), 0);

    ql_ui_free(ui);
    if (doc != NULL)
        ql_ui_doc_free(doc);

    /* ---------------- Dialog / Toast（独立一棵树） ---------------- */
    {
        QL_CHECK_EQ(ql_kit_register_all(), QL_OK);   /* reset 清空过注册表 */

        QLUIDoc *odoc = ql_ui_load_html(
            "<div id=\"oroot\">"
            "  <dialog id=\"dlg\" class=\"ql-dialog\">"
            "    <div class=\"ql-dialog-title\">Title</div>"
            "    <div class=\"ql-dialog-body\">body</div>"
            "  </dialog>"
            "  <div id=\"toast\" class=\"ql-toast\">"
            "    <div class=\"ql-toast-text\">hi</div>"
            "  </div>"
            "</div>",
            "#oroot { width: 320px; height: 240px; }"
            "@keyframes ql-test-in { from { opacity: 0; } to { opacity: 1; } }"
            ".ql-toast { width: 200px; height: 32px;"
            "            animation: ql-test-in 100ms; }"
            ".ql-dialog { width: 240px; height: 120px; }");
        QL_CHECK(odoc != NULL);
        QLUIRoot *oui = (odoc != NULL) ? ql_ui_build(odoc) : NULL;
        QL_CHECK(oui != NULL);
        ql_ui_layout(oui, 320, 240);

        QLWidget *dlg = ql_widget_bind(oui, "dlg");
        QLWidget *toast = ql_widget_bind(oui, "toast");
        QL_CHECK(dlg != NULL && toast != NULL);
        QL_CHECK_EQ(ql_widget_count(), 2);

        /* Dialog：open / title */
        int open = 1;
        QL_CHECK_EQ(ql_widget_get_bool(dlg, "open", &open), QL_OK);
        QL_CHECK_EQ(open, 0);
        const char *title = NULL;
        QL_CHECK_EQ(ql_widget_get_text(dlg, "title", &title), QL_OK);
        QL_CHECK_STR(title, "Title");
        QL_CHECK_EQ(ql_widget_set_text(dlg, "title", "New"), QL_OK);
        QL_CHECK_EQ(ql_widget_get_text(dlg, "title", &title), QL_OK);
        QL_CHECK_STR(title, "New");

        /* 程序打开 / close_top / Esc：都走同一条 change */
        g_dialog_events = 0;
        g_dialog_value = -1;
        QL_CHECK_EQ(ql_widget_on(dlg, "change", on_dialog, NULL), QL_OK);

        QL_CHECK_EQ(ql_widget_set_bool(dlg, "open", 1), QL_OK);
        QL_CHECK_EQ(g_dialog_events, 1);
        QL_CHECK_EQ(g_dialog_value, 1);

        /*
         * 文档里有 @keyframes 时，关闭状态的 <dialog> 不能被首帧动画
         * 抓走（s_style_hidden 的 anim 哨兵 + anim_boot 跳过隐藏节点）。
         */
        QLUINodeRT *dnode = ql_ui_find_by_id(oui, "dlg");
        QL_CHECK(dnode != NULL);
        QL_CHECK(ql_ui_node_style(dnode)->display != QL_UI_DISPLAY_NONE);
        QL_CHECK(ql_ui_node_rect(dnode).w > 0);
        QL_CHECK_EQ(ql_ui_dialog_close_top(oui), 1);
        QL_CHECK_EQ(g_dialog_events, 2);
        QL_CHECK_EQ(g_dialog_value, 0);
        QL_CHECK_EQ(ql_ui_node_style(dnode)->display, QL_UI_DISPLAY_NONE);

        QL_CHECK_EQ(ql_widget_set_bool(dlg, "open", 1), QL_OK);
        send_key(oui, QL_KEY_ESCAPE);
        QL_CHECK_EQ(g_dialog_events, 4);
        QL_CHECK_EQ(g_dialog_value, 0);

        /* Toast：默认收起 → open 显示 → 点击 dismiss */
        int ton = 1;
        QL_CHECK_EQ(ql_widget_get_bool(toast, "open", &ton), QL_OK);
        QL_CHECK_EQ(ton, 0);
        QLUINodeRT *tnode = ql_ui_find_by_id(oui, "toast");
        QL_CHECK_EQ(ql_ui_node_hidden(oui, tnode), 1);

        QL_CHECK_EQ(ql_widget_set_text(toast, "text", "已保存"), QL_OK);
        QL_CHECK_EQ(ql_widget_set_bool(toast, "open", 1), QL_OK);
        QL_CHECK_EQ(ql_ui_node_hidden(oui, tnode), 0);
        QL_CHECK_EQ(ql_widget_get_bool(toast, "open", &ton), QL_OK);
        QL_CHECK_EQ(ton, 1);

        g_toast_events = 0;
        QL_CHECK_EQ(ql_widget_on(toast, "dismiss", on_toast, NULL), QL_OK);
        click_node(oui, tnode);
        QL_CHECK_EQ(g_toast_events, 1);

        QL_CHECK_EQ(ql_widget_set_bool(toast, "open", 0), QL_OK);
        QL_CHECK_EQ(ql_ui_node_hidden(oui, tnode), 1);

        ql_widget_destroy(toast);
        ql_widget_destroy(dlg);
        ql_widget_reset();
        ql_ui_free(oui);
        if (odoc != NULL)
            ql_ui_doc_free(odoc);
    }

    /* ---------------- Accordion / Stepper / Pagination ---------------- */
    {
        QL_CHECK_EQ(ql_kit_register_all(), QL_OK);

        QLUIDoc *mdoc = ql_ui_load_html(
            "<div id=\"mroot\">"
            "  <div id=\"acc\" class=\"ql-accordion\">"
            "    <div class=\"ql-accordion-head\">One</div>"
            "    <div class=\"ql-accordion-body\">body1</div>"
            "    <div class=\"ql-accordion-head\">Two</div>"
            "    <div class=\"ql-accordion-body\">body2</div>"
            "  </div>"
            "  <div id=\"step\" class=\"ql-stepper\">"
            "    <div class=\"ql-stepper-dec\">-</div>"
            "    <div class=\"ql-stepper-value\">1</div>"
            "    <div class=\"ql-stepper-inc\">+</div>"
            "  </div>"
            "  <div id=\"pager\" class=\"ql-pagination\">"
            "    <div class=\"ql-page-prev\">p</div>"
            "    <div class=\"ql-page\"></div>"
            "    <div class=\"ql-page\"></div>"
            "    <div class=\"ql-page\"></div>"
            "    <div class=\"ql-page-next\">n</div>"
            "  </div>"
            "</div>",
            "#mroot { width: 400px; height: 400px; }"
            ".ql-accordion-head { height: 24px; }"
            ".ql-accordion-body { height: 40px; }"
            ".ql-stepper-dec, .ql-stepper-inc { width: 30px; height: 30px; }"
            ".ql-page, .ql-page-prev, .ql-page-next { width: 30px; height: 30px; }"
            ".ql-page:checked { background-color: #0969DA; }");
        QL_CHECK(mdoc != NULL);
        QLUIRoot *mui = (mdoc != NULL) ? ql_ui_build(mdoc) : NULL;
        QL_CHECK(mui != NULL);
        ql_ui_layout(mui, 400, 400);

        QLWidget *acc = ql_widget_bind(mui, "acc");
        QLWidget *step = ql_widget_bind(mui, "step");
        QLWidget *pager = ql_widget_bind(mui, "pager");
        QL_CHECK(acc != NULL && step != NULL && pager != NULL);
        QL_CHECK_EQ(ql_widget_count(), 3);

        /* Accordion：初始开第一项 + 互斥展开 */
        {
            int open = -2;
            QL_CHECK_EQ(ql_widget_get_int(acc, "open", &open), QL_OK);
            QL_CHECK_EQ(open, 0);
            QL_CHECK_EQ(ql_widget_on(acc, "change", on_more, NULL), QL_OK);

            QLUINodeRT *h0 = ql_ui_find_by_class(mui, "ql-accordion-head", 0);
            QLUINodeRT *h1 = ql_ui_find_by_class(mui, "ql-accordion-head", 1);
            QLUINodeRT *b0 = ql_ui_find_by_class(mui, "ql-accordion-body", 0);
            QLUINodeRT *b1 = ql_ui_find_by_class(mui, "ql-accordion-body", 1);
            QL_CHECK(h0 != NULL && h1 != NULL && b0 != NULL && b1 != NULL);
            QL_CHECK_EQ(ql_ui_node_state(mui, h0, QL_UI_STATE_CHECKED), 1);
            QL_CHECK_EQ(ql_ui_node_hidden(mui, b0), 0);
            QL_CHECK_EQ(ql_ui_node_hidden(mui, b1), 1);

            g_more_events = 0;
            QL_CHECK_EQ(ql_widget_set_int(acc, "open", 1), QL_OK);
            QL_CHECK_EQ(g_more_events, 1);
            QL_CHECK_EQ(g_more_value, 1);
            QL_CHECK_EQ(ql_ui_node_state(mui, h0, QL_UI_STATE_CHECKED), 0);
            QL_CHECK_EQ(ql_ui_node_state(mui, h1, QL_UI_STATE_CHECKED), 1);
            QL_CHECK_EQ(ql_ui_node_hidden(mui, b0), 1);
            QL_CHECK_EQ(ql_ui_node_hidden(mui, b1), 0);

            /* 用户点第一个标题：切换并互斥 */
            click_node(mui, h0);
            QL_CHECK_EQ(g_more_value, 0);
            QL_CHECK_EQ(ql_ui_node_hidden(mui, b0), 0);
            QL_CHECK_EQ(ql_ui_node_hidden(mui, b1), 1);
        }

        /* Stepper：点击 / 键盘 / 范围夹取 */
        {
            int v = -1;
            QL_CHECK_EQ(ql_widget_get_int(step, "value", &v), QL_OK);
            QL_CHECK_EQ(v, 1);
            QL_CHECK_EQ(ql_widget_on(step, "change", on_more, NULL), QL_OK);

            QLUINodeRT *inc = ql_ui_find_by_class(mui, "ql-stepper-inc", 0);
            QLUINodeRT *dec = ql_ui_find_by_class(mui, "ql-stepper-dec", 0);
            QL_CHECK(inc != NULL && dec != NULL);

            g_more_events = 0;
            click_node(mui, inc);
            QL_CHECK_EQ(g_more_value, 2);
            QL_CHECK_EQ(g_more_events, 1);
            click_node(mui, dec);
            QL_CHECK_EQ(g_more_value, 1);

            QL_CHECK_EQ(ql_widget_set_int(step, "max", 5), QL_OK);
            QL_CHECK_EQ(ql_widget_set_int(step, "value", 99), QL_OK);
            QL_CHECK_EQ(ql_widget_get_int(step, "value", &v), QL_OK);
            QL_CHECK_EQ(v, 5);

            ql_ui_set_focus_node(mui, ql_ui_find_by_id(mui, "step"));
            send_key(mui, QL_KEY_HOME);
            QL_CHECK_EQ(ql_widget_get_int(step, "value", &v), QL_OK);
            QL_CHECK_EQ(v, 0);
            send_key(mui, QL_KEY_END);
            QL_CHECK_EQ(ql_widget_get_int(step, "value", &v), QL_OK);
            QL_CHECK_EQ(v, 5);

            const char *text = ql_ui_node_text(
                ql_ui_find_by_class(mui, "ql-stepper-value", 0));
            QL_CHECK_STR(text, "5");
        }

        /* Pagination：页码文本、点击、prev/next、键盘 */
        {
            int page = -1;
            QL_CHECK_EQ(ql_widget_get_int(pager, "page", &page), QL_OK);
            QL_CHECK_EQ(page, 0);
            QL_CHECK_EQ(ql_widget_on(pager, "change", on_more, NULL), QL_OK);

            QLUINodeRT *p0 = ql_ui_find_by_class(mui, "ql-page", 0);
            QLUINodeRT *p2 = ql_ui_find_by_class(mui, "ql-page", 2);
            QLUINodeRT *prev = ql_ui_find_by_class(mui, "ql-page-prev", 0);
            QLUINodeRT *next = ql_ui_find_by_class(mui, "ql-page-next", 0);
            QL_CHECK(p0 != NULL && p2 != NULL && prev != NULL && next != NULL);
            QL_CHECK_STR(ql_ui_node_text(p0), "1");
            QL_CHECK_STR(ql_ui_node_text(p2), "3");

            g_more_events = 0;
            click_node(mui, p2);
            QL_CHECK_EQ(g_more_events, 1);
            QL_CHECK_EQ(g_more_value, 2);
            QL_CHECK_EQ(ql_ui_node_state(mui, p2, QL_UI_STATE_CHECKED), 1);
            QL_CHECK_EQ(ql_ui_node_state(mui, p0, QL_UI_STATE_CHECKED), 0);

            click_node(mui, prev);
            QL_CHECK_EQ(g_more_value, 1);
            click_node(mui, next);
            QL_CHECK_EQ(g_more_value, 2);

            ql_ui_set_focus_node(mui, ql_ui_find_by_id(mui, "pager"));
            send_key(mui, QL_KEY_HOME);
            QL_CHECK_EQ(g_more_value, 0);
            send_key(mui, QL_KEY_END);
            QL_CHECK_EQ(g_more_value, 2);
        }

        ql_widget_destroy(pager);
        ql_widget_destroy(step);
        ql_widget_destroy(acc);
        ql_widget_reset();
        ql_ui_free(mui);
        if (mdoc != NULL)
            ql_ui_doc_free(mdoc);
    }

    /* ---------------- Table / Menu / Slider ---------------- */
    {
        QL_CHECK_EQ(ql_kit_register_all(), QL_OK);

        QLUIDoc *ddoc = ql_ui_load_html(
            "<div id=\"droot\">"
            "  <table id=\"tbl\" class=\"ql-table\">"
            "    <thead><tr><th>Name</th><th>Size</th></tr></thead>"
            "    <tbody>"
            "      <tr class=\"ql-row\"><td>A</td><td>1</td></tr>"
            "      <tr class=\"ql-row\"><td>B</td><td>2</td></tr>"
            "      <tr class=\"ql-row\"><td>C</td><td>3</td></tr>"
            "    </tbody>"
            "  </table>"
            "  <div id=\"menu\" class=\"ql-menu\">"
            "    <div class=\"ql-menu-button\">File</div>"
            "    <div class=\"ql-menu-list\">"
            "      <div class=\"ql-menu-item\">New</div>"
            "      <div class=\"ql-menu-item\">Open</div>"
            "      <div class=\"ql-menu-item\">Quit</div>"
            "    </div>"
            "  </div>"
            "  <div id=\"vol\" class=\"ql-slider\">"
            "    <progress class=\"ql-slider-fill\" max=\"100\" value=\"30\"></progress>"
            "  </div>"
            "</div>",
            "#droot { width: 400px; height: 400px; }"
            ".ql-table { width: 320px; }"
            ".ql-row { height: 24px; }"
            ".ql-menu { width: 120px; }"
            ".ql-menu-button { height: 28px; }"
            ".ql-menu-list { width: 140px; }"
            ".ql-menu-item { height: 24px; }"
            ".ql-slider { position: relative; width: 200px; height: 20px; }"
            ".ql-slider-fill { width: 200px; height: 20px; }"
            ".ql-row:checked { background-color: #0969DA; }"
            ".ql-menu-item:checked { background-color: #0969DA; }");
        QL_CHECK(ddoc != NULL);
        QLUIRoot *dui = (ddoc != NULL) ? ql_ui_build(ddoc) : NULL;
        QL_CHECK(dui != NULL);
        ql_ui_layout(dui, 400, 400);

        QLWidget *tbl = ql_widget_bind(dui, "tbl");
        QLWidget *menu = ql_widget_bind(dui, "menu");
        QLWidget *vol = ql_widget_bind(dui, "vol");
        QL_CHECK(tbl != NULL && menu != NULL && vol != NULL);
        QL_CHECK_EQ(ql_widget_count(), 3);

        /* Table：点击 / 键盘选中 / Enter activate */
        {
            int sel = 0;
            QL_CHECK_EQ(ql_widget_get_int(tbl, "selected", &sel), QL_OK);
            QL_CHECK_EQ(sel, -1);
            QL_CHECK_EQ(ql_widget_on(tbl, "change", on_data, NULL), QL_OK);
            QL_CHECK_EQ(ql_widget_on(tbl, "activate", on_activate, NULL), QL_OK);

            QLUINodeRT *r1 = ql_ui_find_by_class(dui, "ql-row", 1);
            QL_CHECK(r1 != NULL);
            g_data_events = 0;
            click_node(dui, r1);
            QL_CHECK_EQ(g_data_events, 1);
            QL_CHECK_EQ(g_data_value, 1);
            QL_CHECK_EQ(ql_ui_node_state(dui, r1, QL_UI_STATE_CHECKED), 1);

            ql_ui_set_focus_node(dui, ql_ui_find_by_id(dui, "tbl"));
            send_key(dui, QL_KEY_DOWN);
            QL_CHECK_EQ(g_data_value, 2);
            g_data_activate = -1;
            send_key(dui, QL_KEY_ENTER);
            QL_CHECK_EQ(g_data_activate, 2);
        }

        /* Menu：按钮开合 / 选项 / Esc */
        {
            int open = 1;
            QL_CHECK_EQ(ql_widget_get_bool(menu, "open", &open), QL_OK);
            QL_CHECK_EQ(open, 0);
            QLUINodeRT *list = ql_ui_find_by_class(dui, "ql-menu-list", 0);
            QL_CHECK(list != NULL);
            QL_CHECK_EQ(ql_ui_node_hidden(dui, list), 1);

            QLUINodeRT *btn = ql_ui_find_by_class(dui, "ql-menu-button", 0);
            QL_CHECK(btn != NULL);
            click_node(dui, btn);
            QL_CHECK_EQ(ql_widget_get_bool(menu, "open", &open), QL_OK);
            QL_CHECK_EQ(open, 1);
            QL_CHECK_EQ(ql_ui_node_hidden(dui, list), 0);

            QLUINodeRT *it1 = ql_ui_find_by_class(dui, "ql-menu-item", 1);
            QL_CHECK(it1 != NULL);
            g_data_events = 0;
            QL_CHECK_EQ(ql_widget_on(menu, "select", on_data, NULL), QL_OK);
            click_node(dui, it1);
            QL_CHECK_EQ(g_data_events, 1);
            QL_CHECK_EQ(g_data_value, 1);
            QL_CHECK_EQ(ql_widget_get_bool(menu, "open", &open), QL_OK);
            QL_CHECK_EQ(open, 0);
            QL_CHECK_EQ(ql_ui_node_hidden(dui, list), 1);
            int sel = -1;
            QL_CHECK_EQ(ql_widget_get_int(menu, "selected", &sel), QL_OK);
            QL_CHECK_EQ(sel, 1);

            /* 键盘：Enter 打开，Down 移动，Esc 关闭 */
            ql_ui_set_focus_node(dui, ql_ui_find_by_id(dui, "menu"));
            send_key(dui, QL_KEY_ENTER);
            QL_CHECK_EQ(ql_widget_get_bool(menu, "open", &open), QL_OK);
            QL_CHECK_EQ(open, 1);
            send_key(dui, QL_KEY_ESCAPE);
            QL_CHECK_EQ(ql_widget_get_bool(menu, "open", &open), QL_OK);
            QL_CHECK_EQ(open, 0);
        }

        /* Slider：初值 / 点击 / 拖动 / 键盘 / 夹取 */
        {
            int v = -1;
            QL_CHECK_EQ(ql_widget_get_int(vol, "value", &v), QL_OK);
            QL_CHECK_EQ(v, 30);
            QL_CHECK_EQ(ql_widget_on(vol, "change", on_data, NULL), QL_OK);

            QLUINodeRT *track = ql_ui_find_by_id(dui, "vol");
            QLRect r = ql_ui_node_rect(track);
            QL_CHECK(r.w > 0);

            /* 点击 75% 位置 */
            g_data_events = 0;
            (void)ql_ui_pointer_down(dui, r.x + r.w * 3 / 4, r.y + r.h / 2);
            (void)ql_ui_pointer_up(dui, r.x + r.w * 3 / 4, r.y + r.h / 2);
            QL_CHECK_EQ(ql_widget_get_int(vol, "value", &v), QL_OK);
            QL_CHECK(v >= 73 && v <= 77);
            QL_CHECK(g_data_events > 0);

            /* 拖动：按下 20% → 移到 60% → 抬起到 80%，最终 80 */
            (void)ql_ui_pointer_down(dui, r.x + r.w / 5, r.y + r.h / 2);
            (void)ql_ui_pointer_move(dui, r.x + r.w * 3 / 5, r.y + r.h / 2);
            (void)ql_ui_pointer_up(dui, r.x + r.w * 4 / 5, r.y + r.h / 2);
            QL_CHECK_EQ(ql_widget_get_int(vol, "value", &v), QL_OK);
            QL_CHECK(v >= 78 && v <= 82);

            /* 键盘 */
            ql_ui_set_focus_node(dui, track);
            send_key(dui, QL_KEY_HOME);
            QL_CHECK_EQ(ql_widget_get_int(vol, "value", &v), QL_OK);
            QL_CHECK_EQ(v, 0);
            send_key(dui, QL_KEY_END);
            QL_CHECK_EQ(ql_widget_get_int(vol, "value", &v), QL_OK);
            QL_CHECK_EQ(v, 100);

            /* max 调小后夹取 */
            QL_CHECK_EQ(ql_widget_set_int(vol, "max", 50), QL_OK);
            QL_CHECK_EQ(ql_widget_get_int(vol, "value", &v), QL_OK);
            QL_CHECK_EQ(v, 50);
        }

        ql_widget_destroy(vol);
        ql_widget_destroy(menu);
        ql_widget_destroy(tbl);
        ql_widget_reset();
        ql_ui_free(dui);
        if (ddoc != NULL)
            ql_ui_doc_free(ddoc);
    }

    /* ---------------- M1 补全：Checkbox / Radio / 其余 ---------------- */
    {
        QL_CHECK_EQ(ql_kit_register_all(), QL_OK);

        QLUIDoc *mdoc1 = ql_ui_load_html(
            "<div id=\"m1root\">"
            "  <div id=\"cb\" class=\"ql-checkbox\">"
            "    <div class=\"ql-checkbox-box\"></div>"
            "    <div class=\"ql-checkbox-label\">Check</div></div>"
            "  <div class=\"ql-radio-group\">"
            "    <div id=\"r1\" class=\"ql-radio\"><div class=\"ql-radio-box\"></div></div>"
            "    <div id=\"r2\" class=\"ql-radio\"><div class=\"ql-radio-box\"></div></div>"
            "  </div>"
            "  <textarea id=\"ta\" class=\"ql-textarea\"></textarea>"
            "  <div id=\"ib\" class=\"ql-icon-button\">+</div>"
            "  <div id=\"list\" class=\"ql-list\">"
            "    <div class=\"ql-list-item\">A</div>"
            "    <div class=\"ql-list-item\">B</div>"
            "    <div class=\"ql-list-item\">C</div>"
            "  </div>"
            "  <div id=\"pg\" class=\"ql-progress\">"
            "    <progress max=\"100\" value=\"20\"></progress></div>"
            "  <div id=\"tip\" class=\"ql-tooltip\">"
            "    <div class=\"ql-tooltip-trigger\">?</div>"
            "    <div class=\"ql-tooltip-content\">hint</div></div>"
            "  <div id=\"card\" class=\"ql-card\">card</div>"
            "  <div id=\"badge\" class=\"ql-badge\">1</div>"
            "  <div id=\"divider\" class=\"ql-divider\"></div>"
            "  <div id=\"spinner\" class=\"ql-spinner\"></div>"
            "</div>",
            "#m1root { width: 400px; height: 400px; }"
            ".ql-checkbox, .ql-radio { width: 120px; height: 28px; }"
            ".ql-checkbox-box { width: 18px; height: 18px; }"
            ".ql-radio-box { width: 16px; height: 16px; }"
            ".ql-textarea { width: 200px; height: 40px; }"
            ".ql-icon-button { width: 32px; height: 32px; }"
            ".ql-list-item { height: 24px; }"
            ".ql-progress progress { width: 150px; height: 12px; }"
            ".ql-tooltip { position: relative; width: 40px; height: 20px; }"
            ".ql-tooltip-content { position: absolute; width: 80px; height: 20px; }"
            ".ql-card, .ql-badge { width: 80px; height: 20px; }");
        QL_CHECK(mdoc1 != NULL);
        QLUIRoot *mui1 = (mdoc1 != NULL) ? ql_ui_build(mdoc1) : NULL;
        QL_CHECK(mui1 != NULL);
        ql_ui_layout(mui1, 400, 400);

        QLWidget *cb = ql_widget_bind(mui1, "cb");
        QLWidget *r1 = ql_widget_bind(mui1, "r1");
        QLWidget *r2 = ql_widget_bind(mui1, "r2");
        QLWidget *ta = ql_widget_bind(mui1, "ta");
        QLWidget *ib = ql_widget_bind(mui1, "ib");
        QLWidget *list = ql_widget_bind(mui1, "list");
        QLWidget *pg = ql_widget_bind(mui1, "pg");
        QLWidget *tip = ql_widget_bind(mui1, "tip");
        QLWidget *card = ql_widget_bind(mui1, "card");
        QLWidget *badge = ql_widget_bind(mui1, "badge");
        QLWidget *divider = ql_widget_bind(mui1, "divider");
        QLWidget *spinner = ql_widget_bind(mui1, "spinner");
        QL_CHECK(cb && r1 && r2 && ta && ib && list && pg && tip && card &&
                 badge && divider && spinner);
        QL_CHECK_EQ(ql_widget_count(), 12);

        /* Tab：Widget（div）也必须进焦点序，否则键盘到不了 Button/Checkbox */
        {
            ql_ui_set_focus_node(mui1, NULL);
            send_key(mui1, QL_KEY_TAB);
            QLUINodeRT *f1 = mui1->focus;
            QL_CHECK(f1 != NULL);
            send_key(mui1, QL_KEY_TAB);
            QL_CHECK(mui1->focus != NULL);
            QL_CHECK(mui1->focus != f1);
        }

        /* Checkbox：点击 / Space 切换 + label + disabled */
        {
            int on = -1;
            QL_CHECK_EQ(ql_widget_get_bool(cb, "checked", &on), QL_OK);
            QL_CHECK_EQ(on, 0);
            QL_CHECK_EQ(ql_widget_on(cb, "change", on_data, NULL), QL_OK);
            g_data_events = 0;
            click_node(mui1, ql_ui_find_by_id(mui1, "cb"));
            QL_CHECK_EQ(g_data_events, 1);
            QL_CHECK_EQ(g_data_value, 1);

            ql_ui_set_focus_node(mui1, ql_ui_find_by_id(mui1, "cb"));
            send_key(mui1, QL_KEY_SPACE);
            QL_CHECK_EQ(g_data_events, 2);
            QL_CHECK_EQ(g_data_value, 0);
            send_key(mui1, QL_KEY_ENTER);
            QL_CHECK_EQ(g_data_events, 3);
            QL_CHECK_EQ(g_data_value, 1);

            QL_CHECK_EQ(ql_widget_set_text(cb, "label", "Done"), QL_OK);
            QL_CHECK_STR(ql_ui_node_text(
                ql_ui_find_by_class(mui1, "ql-checkbox-label", 0)), "Done");

            QL_CHECK_EQ(ql_widget_set_bool(cb, "disabled", 1), QL_OK);
            send_key(mui1, QL_KEY_SPACE);
            QL_CHECK_EQ(g_data_events, 3);   /* 禁用后键盘不动作 */
            QL_CHECK_EQ(g_data_value, 1);
        }

        /* Radio：组内互斥 + 方向键/Home/End */
        {
            QL_CHECK_EQ(ql_widget_on(r1, "change", on_data, NULL), QL_OK);
            click_node(mui1, ql_ui_find_by_id(mui1, "r1"));
            QL_CHECK_EQ(ql_ui_node_state(mui1, ql_ui_find_by_id(mui1, "r1"),
                                         QL_UI_STATE_CHECKED), 1);
            click_node(mui1, ql_ui_find_by_id(mui1, "r2"));
            QL_CHECK_EQ(ql_ui_node_state(mui1, ql_ui_find_by_id(mui1, "r1"),
                                         QL_UI_STATE_CHECKED), 0);
            QL_CHECK_EQ(ql_ui_node_state(mui1, ql_ui_find_by_id(mui1, "r2"),
                                         QL_UI_STATE_CHECKED), 1);

            ql_ui_set_focus_node(mui1, ql_ui_find_by_id(mui1, "r2"));
            send_key(mui1, QL_KEY_LEFT);
            QL_CHECK_EQ(ql_ui_node_state(mui1, ql_ui_find_by_id(mui1, "r1"),
                                         QL_UI_STATE_CHECKED), 1);
            QL_CHECK_EQ(ql_ui_node_state(mui1, ql_ui_find_by_id(mui1, "r2"),
                                         QL_UI_STATE_CHECKED), 0);
            send_key(mui1, QL_KEY_RIGHT);
            QL_CHECK_EQ(ql_ui_node_state(mui1, ql_ui_find_by_id(mui1, "r2"),
                                         QL_UI_STATE_CHECKED), 1);
            send_key(mui1, QL_KEY_HOME);
            QL_CHECK_EQ(ql_ui_node_state(mui1, ql_ui_find_by_id(mui1, "r1"),
                                         QL_UI_STATE_CHECKED), 1);
            send_key(mui1, QL_KEY_END);
            QL_CHECK_EQ(ql_ui_node_state(mui1, ql_ui_find_by_id(mui1, "r2"),
                                         QL_UI_STATE_CHECKED), 1);
        }

        /* Textarea / IconButton */
        {
            const char *v = NULL;
            QL_CHECK_EQ(ql_widget_set_text(ta, "value", "hello\nworld"), QL_OK);
            QL_CHECK_EQ(ql_widget_get_text(ta, "value", &v), QL_OK);
            QL_CHECK_STR(v, "hello\nworld");

            g_click_events = 0;
            QL_CHECK_EQ(ql_widget_on(ib, "click", on_click, NULL), QL_OK);
            click_node(mui1, ql_ui_find_by_id(mui1, "ib"));
            QL_CHECK_EQ(g_click_events, 1);
            ql_ui_set_focus_node(mui1, ql_ui_find_by_id(mui1, "ib"));
            send_key(mui1, QL_KEY_ENTER);
            QL_CHECK_EQ(g_click_events, 2);
            send_key(mui1, QL_KEY_SPACE);
            QL_CHECK_EQ(g_click_events, 3);
        }

        /* List：选中 + Enter activate */
        {
            QL_CHECK_EQ(ql_widget_on(list, "change", on_data, NULL), QL_OK);
            QL_CHECK_EQ(ql_widget_on(list, "activate", on_activate, NULL), QL_OK);
            click_node(mui1, ql_ui_find_by_class(mui1, "ql-list-item", 2));
            QL_CHECK_EQ(g_data_value, 2);
            ql_ui_set_focus_node(mui1, ql_ui_find_by_id(mui1, "list"));
            send_key(mui1, QL_KEY_HOME);
            QL_CHECK_EQ(g_data_value, 0);
            send_key(mui1, QL_KEY_ENTER);
            QL_CHECK_EQ(g_data_activate, 0);
            send_key(mui1, QL_KEY_DOWN);
            QL_CHECK_EQ(g_data_value, 1);
            send_key(mui1, QL_KEY_END);
            QL_CHECK_EQ(g_data_value, 2);
            send_key(mui1, QL_KEY_UP);
            QL_CHECK_EQ(g_data_value, 1);
        }

        /* Progress */
        {
            int v = -1;
            QL_CHECK_EQ(ql_widget_get_int(pg, "value", &v), QL_OK);
            QL_CHECK_EQ(v, 20);
            QL_CHECK_EQ(ql_widget_set_int(pg, "value", 60), QL_OK);
            QLUINodeRT *bar = NULL;
            for (QLUINodeRT *c = ql_ui_node_first_child(
                     ql_ui_find_by_id(mui1, "pg")); c != NULL;
                 c = ql_ui_node_next_sibling(c))
                if (ql_ui_node_tag(c) == QL_UI_TAG_PROGRESS)
                    bar = c;
            QL_CHECK(bar != NULL);
            QL_CHECK(ql_ui_progress_permille(mui1, bar) >= 590 &&
                     ql_ui_progress_permille(mui1, bar) <= 610);
        }

        /* Tooltip：hover 显示/离开隐藏 */
        {
            QLUINodeRT *tip_node = ql_ui_find_by_id(mui1, "tip");
            QLUINodeRT *content = ql_ui_find_by_class(mui1, "ql-tooltip-content", 0);
            QL_CHECK(tip_node && content);
            QL_CHECK_EQ(ql_ui_node_hidden(mui1, content), 1);
            QLRect r = ql_ui_node_rect(tip_node);
            (void)ql_ui_pointer_move(mui1, r.x + r.w / 2, r.y + r.h / 2);
            QL_CHECK_EQ(ql_ui_node_hidden(mui1, content), 0);
            (void)ql_ui_pointer_move(mui1, 5, 5);
            QL_CHECK_EQ(ql_ui_node_hidden(mui1, content), 1);
        }

        /* 模板型包：能 bind，但没有属性 */
        QL_CHECK(ql_widget_manifest(card) != NULL);
        QL_CHECK_EQ(ql_widget_set_int(card, "value", 1), QL_ERR_INVAL);

        ql_widget_destroy(spinner);
        ql_widget_destroy(divider);
        ql_widget_destroy(badge);
        ql_widget_destroy(card);
        ql_widget_destroy(tip);
        ql_widget_destroy(pg);
        ql_widget_destroy(list);
        ql_widget_destroy(ib);
        ql_widget_destroy(ta);
        ql_widget_destroy(r2);
        ql_widget_destroy(r1);
        ql_widget_destroy(cb);
        ql_widget_reset();
        ql_ui_free(mui1);
        if (mdoc1 != NULL)
            ql_ui_doc_free(mdoc1);
    }

QL_TEST_END()
