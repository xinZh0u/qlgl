/**
 * @file    ql_kit.c
 * @brief   官方 Widget Kit 的三个样板：Button / Switch / Tabs。
 *
 * 三个包都只导出 `QLWidgetBehavior`，不提供任何 `ql_kit_*_set_*()` 专用 API；
 * 应用统一走 `ql_widget_bind / set / on`。这样一来：
 *   - 第三个包和第三方包在运行时眼里完全一样；
 *   - 语言绑定只需要认识 `QLWidget`，不需要为每个控件写 wrapper。
 */
#include <qlgl/qlgl.h>
#include "ql_kit.h"

/* manifest 由 tools/qlwidget/qlwidget.py 从 button.json 等生成 */
#include "button_manifest.h"
#include "switch_manifest.h"
#include "tabs_manifest.h"
#include "ql_kit_internal.h"

#include <string.h>

#if QL_FEAT_UI_WIDGET

/* ================================ Button ================================ */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *label;      /* 可选的 .ql-button-label */
    int         disabled;
} ButtonState;

static void button_emit(ButtonState *st)
{
    if (!st->disabled)
        (void)ql_widget_emit(st->w, "click", NULL);
}

static void button_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(node);
    ButtonState *st = (ButtonState *)user;
    ql_ui_set_focus_node(ui, st->root);
    button_emit(st);
}

static int button_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                      void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    ButtonState *st = (ButtonState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    if (ev->key != QL_KEY_ENTER && ev->key != QL_KEY_SPACE)
        return 0;
    button_emit(st);
    return 1;
}

void *ql_kit_button_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    ButtonState *st = (ButtonState *)ql_mem_calloc(1, sizeof(ButtonState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->label = ql_kit_find_desc(ui, node, QL_KIT_BUTTON_LABEL);
    (void)ql_ui_set_node_click_cb(ui, node, button_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, button_key, st);
    return st;
}

void ql_kit_button_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    ButtonState *st = (ButtonState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_click_cb(st->ui, st->root, NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

QLErr ql_kit_button_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                        const QLWidgetValue *value)
{
    QL_UNUSED(w);
    ButtonState *st = (ButtonState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "label") == 0) {
        QLUINodeRT *target = (st->label != NULL) ? st->label : st->root;
        return ql_ui_set_text_copy(st->ui, target, value->text);
    }
    if (strcmp(prop->name, "disabled") == 0) {
        st->disabled = (value->i != 0);
        return ql_ui_node_set_state(st->ui, st->root, QL_UI_STATE_DISABLED,
                                    st->disabled);
    }
    return QL_ERR_UNSUPPORTED;
}

QLErr ql_kit_button_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                        QLWidgetValue *out)
{
    QL_UNUSED(w);
    ButtonState *st = (ButtonState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "label") == 0) {
        out->text = ql_ui_node_text((st->label != NULL) ? st->label : st->root);
        return QL_OK;
    }
    if (strcmp(prop->name, "disabled") == 0) {
        out->i = st->disabled;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_button = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_button_manifest,
    .create = ql_kit_button_create,
    .destroy = ql_kit_button_destroy,
    .set_prop = ql_kit_button_set,
    .get_prop = ql_kit_button_get,
};

/* ================================ Switch ================================ */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *knob;       /* .ql-switch-knob */
    int         checked;
    int         disabled;
} SwitchState;

static void switch_apply(SwitchState *st)
{
    (void)ql_ui_node_set_state(st->ui, st->root, QL_UI_STATE_CHECKED, st->checked);
    (void)ql_ui_node_set_state(st->ui, st->root, QL_UI_STATE_DISABLED,
                               st->disabled);
    if (st->knob != NULL) {
        (void)ql_ui_node_set_state(st->ui, st->knob, QL_UI_STATE_CHECKED,
                                   st->checked);
        (void)ql_ui_node_set_state(st->ui, st->knob, QL_UI_STATE_DISABLED,
                                   st->disabled);
    }
}

static void switch_set_checked(SwitchState *st, int on)
{
    const int want = (on != 0);
    if (want == st->checked)
        return;
    st->checked = want;
    switch_apply(st);
    {
        int value = st->checked;
        (void)ql_widget_emit(st->w, "change", &value);
    }
}

static void switch_toggle(SwitchState *st)
{
    if (st->disabled)
        return;
    switch_set_checked(st, !st->checked);
}

static void switch_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(node);
    SwitchState *st = (SwitchState *)user;
    ql_ui_set_focus_node(ui, st->root);
    switch_toggle(st);
}

static int switch_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                      void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    SwitchState *st = (SwitchState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    if (ev->key != QL_KEY_ENTER && ev->key != QL_KEY_SPACE)
        return 0;
    switch_toggle(st);
    return 1;
}

static void *switch_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    SwitchState *st = (SwitchState *)ql_mem_calloc(1, sizeof(SwitchState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->knob = ql_kit_find_desc(ui, node, QL_KIT_SWITCH_KNOB);
    (void)ql_ui_set_node_click_cb(ui, node, switch_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, switch_key, st);
    switch_apply(st);
    return st;
}

static void switch_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    SwitchState *st = (SwitchState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_click_cb(st->ui, st->root, NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr switch_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                        const QLWidgetValue *value)
{
    QL_UNUSED(w);
    SwitchState *st = (SwitchState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "checked") == 0) {
        switch_set_checked(st, value->i);
        return QL_OK;
    }
    if (strcmp(prop->name, "disabled") == 0) {
        st->disabled = (value->i != 0);
        switch_apply(st);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr switch_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                        QLWidgetValue *out)
{
    QL_UNUSED(w);
    SwitchState *st = (SwitchState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "checked") == 0) {
        out->i = st->checked;
        return QL_OK;
    }
    if (strcmp(prop->name, "disabled") == 0) {
        out->i = st->disabled;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_switch = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_switch_manifest,
    .create = switch_create,
    .destroy = switch_destroy,
    .set_prop = switch_set,
    .get_prop = switch_get,
};

/* ================================= Tabs ================================= */

#define QL_KIT_TABS_MAX 8

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *tabs[QL_KIT_TABS_MAX];
    QLUINodeRT *panels[QL_KIT_TABS_MAX];
    uint16_t    tab_count;
    uint16_t    panel_count;
    int         selected;
} TabsState;

static void tabs_apply(TabsState *st)
{
    for (uint16_t i = 0; i < st->tab_count; i++)
        (void)ql_ui_node_set_state(st->ui, st->tabs[i], QL_UI_STATE_CHECKED,
                                   (int)i == st->selected);

    /* 面板显隐：走运行期 display:none，不建删节点 */
    for (uint16_t i = 0; i < st->panel_count; i++)
        (void)ql_ui_node_set_hidden(st->ui, st->panels[i],
                                    (int)i != st->selected);
}

static void tabs_select(TabsState *st, int index, int emit)
{
    if (st->tab_count == 0)
        return;
    if (index < 0)
        index = 0;
    if (index >= (int)st->tab_count)
        index = (int)st->tab_count - 1;
    if (index == st->selected)
        return;

    st->selected = index;
    tabs_apply(st);
    if (emit) {
        int value = st->selected;
        (void)ql_widget_emit(st->w, "change", &value);
    }
}

static void tab_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    TabsState *st = (TabsState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->tab_count; i++) {
        if (st->tabs[i] == node) {
            tabs_select(st, (int)i, 1);
            return;
        }
    }
}

static int tabs_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                    void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    TabsState *st = (TabsState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN || st->tab_count == 0)
        return 0;

    switch (ev->key) {
    case QL_KEY_LEFT:
        tabs_select(st, st->selected - 1, 1);
        return 1;
    case QL_KEY_RIGHT:
        tabs_select(st, st->selected + 1, 1);
        return 1;
    case QL_KEY_HOME:
        tabs_select(st, 0, 1);
        return 1;
    case QL_KEY_END:
        tabs_select(st, (int)st->tab_count - 1, 1);
        return 1;
    default:
        return 0;
    }
}

static void *tabs_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    TabsState *st = (TabsState *)ql_mem_calloc(1, sizeof(TabsState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;

    ql_kit_collect_desc(ui, node, QL_KIT_TAB_CLASS, st->tabs, &st->tab_count,
                 QL_KIT_TABS_MAX);
    ql_kit_collect_desc(ui, node, QL_KIT_PANEL_CLASS, st->panels, &st->panel_count,
                 QL_KIT_TABS_MAX);

    for (uint16_t i = 0; i < st->tab_count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->tabs[i], tab_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, tabs_key, st);

    /* 初始选中第 0 个；不发事件（应用此时还没订阅） */
    st->selected = 0;
    tabs_apply(st);
    return st;
}

static void tabs_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    TabsState *st = (TabsState *)state;
    if (st == NULL)
        return;
    for (uint16_t i = 0; i < st->tab_count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->tabs[i], NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr tabs_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                      const QLWidgetValue *value)
{
    QL_UNUSED(w);
    TabsState *st = (TabsState *)state;
    if (st == NULL || strcmp(prop->name, "selected") != 0)
        return QL_ERR_UNSUPPORTED;
    tabs_select(st, value->i, 1);
    return QL_OK;
}

static QLErr tabs_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                      QLWidgetValue *out)
{
    QL_UNUSED(w);
    TabsState *st = (TabsState *)state;
    if (st == NULL || strcmp(prop->name, "selected") != 0)
        return QL_ERR_UNSUPPORTED;
    out->i = st->selected;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_tabs = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_tabs_manifest,
    .create = tabs_create,
    .destroy = tabs_destroy,
    .set_prop = tabs_set,
    .get_prop = tabs_get,
};

/* ------------------------------ 注册入口 ------------------------------ */

#if !defined(QL_KIT_MINIMAL) || !QL_KIT_MINIMAL
QLErr ql_kit_register_all(void)
{
    /* 用生成器产出的注册函数：和第三方包走同一条路径 */
    QLErr rc = ql_kit_button_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_switch_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_tabs_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_form_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_overlay_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_more_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_data_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_m1_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_m2_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    return QL_OK;
}
#endif /* !QL_KIT_MINIMAL */

#else /* !QL_FEAT_UI_WIDGET */

QLErr ql_kit_register_all(void)
{
    return QL_ERR_UNSUPPORTED;
}

#endif /* QL_FEAT_UI_WIDGET */
