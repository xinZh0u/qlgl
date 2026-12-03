/**
 * @file    ql_kit_m1.c
 * @brief   M1 最小 Kit 的补全控件。
 *
 *   Checkbox / Radio     div 结构，互斥组用 `.ql-radio-group`
 *   Textarea             复用 Input 的行为，host_class 不同
 *   IconButton           复用 Button 的行为
 *   List                 静态列表（`.ql-list-item`），选中 + 键盘
 *   Progress             `<progress>` 的运行时值
 *   Tooltip              hover 显示/隐藏 `.ql-tooltip-content`
 *
 * 纯模板包 Card / Badge / Divider / Spinner 没有 C 行为，由 manifest
 * 生成器直接产出空 behavior，这里只负责注册。
 */
#include <qlgl/qlgl.h>
#include "ql_kit.h"
#include "ql_kit_internal.h"

#include "checkbox_manifest.h"
#include "radio_manifest.h"
#include "textarea_manifest.h"
#include "iconbutton_manifest.h"
#include "list_manifest.h"
#include "progress_manifest.h"
#include "tooltip_manifest.h"
/* 纯模板包 */
#include "card_manifest.h"
#include "badge_manifest.h"
#include "divider_manifest.h"
#include "spinner_manifest.h"

#include <stdio.h>
#include <string.h>

#if QL_FEAT_UI_WIDGET

/* ============================== Checkbox =============================== */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *box;
    QLUINodeRT *label;
    int         checked;
    int         disabled;
    int         native;     /* 根节点是 <input type=checkbox>：core 已负责切换 */
} CheckState;

static void check_apply(CheckState *st)
{
    (void)ql_ui_node_set_state(st->ui, st->root, QL_UI_STATE_CHECKED, st->checked);
    (void)ql_ui_node_set_state(st->ui, st->root, QL_UI_STATE_DISABLED,
                               st->disabled);
    if (st->box != NULL) {
        (void)ql_ui_node_set_state(st->ui, st->box, QL_UI_STATE_CHECKED,
                                   st->checked);
        (void)ql_ui_node_set_state(st->ui, st->box, QL_UI_STATE_DISABLED,
                                   st->disabled);
    }
}

static void check_set(CheckState *st, int on, int emit)
{
    const int want = (on != 0);
    if (want == st->checked)
        return;
    st->checked = want;
    check_apply(st);
    if (emit) {
        int v = st->checked;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void check_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    CheckState *st = (CheckState *)user;
    if (st->disabled)
        return;
    if (st->native) {
        st->checked = ql_ui_node_state(st->ui, st->root, QL_UI_STATE_CHECKED) == 1;
        int v = st->checked;
        (void)ql_widget_emit(st->w, "change", &v);
        return;
    }
    check_set(st, !st->checked, 1);
}

/* Space / Enter 与点击等价；聚焦后键盘可达 */
static int check_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                     void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    CheckState *st = (CheckState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    if (ev->key != QL_KEY_SPACE && ev->key != QL_KEY_ENTER)
        return 0;
    if (st->disabled)
        return 1;
    check_click(st->ui, st->root, st);
    return 1;
}

static void *check_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    CheckState *st = (CheckState *)ql_mem_calloc(1, sizeof(CheckState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->box = ql_kit_find_desc(ui, node, QL_KIT_CHECKBOX_BOX);
    st->label = ql_kit_find_desc(ui, node, QL_KIT_CHECKBOX_LABEL);
    if (st->box == NULL && ql_ui_node_first_child(node) == NULL)
        st->box = node;
    if (ql_ui_node_tag(node) == QL_UI_TAG_INPUT)
        st->native = (node->src != NULL &&
                      (node->src->flags & QL_UI_NODE_CHECKBOX) != 0);
    st->checked = ql_ui_node_state(ui, node, QL_UI_STATE_CHECKED) == 1;
    (void)ql_ui_set_node_click_cb(ui, node, check_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, check_key, st);
    check_apply(st);
    return st;
}

static void check_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    CheckState *st = (CheckState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_click_cb(st->ui, st->root, NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr check_set_prop(QLWidget *w, void *state,
                            const QLWidgetProp *prop,
                            const QLWidgetValue *value)
{
    QL_UNUSED(w);
    CheckState *st = (CheckState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "checked") == 0) {
        check_set(st, value->i, 1);
        return QL_OK;
    }
    if (strcmp(prop->name, "disabled") == 0) {
        st->disabled = (value->i != 0);
        check_apply(st);
        return QL_OK;
    }
    if (strcmp(prop->name, "label") == 0) {
        QLUINodeRT *t = (st->label != NULL) ? st->label : st->root;
        return ql_ui_set_text_copy(st->ui, t, value->text);
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr check_get_prop(QLWidget *w, void *state,
                            const QLWidgetProp *prop, QLWidgetValue *out)
{
    QL_UNUSED(w);
    CheckState *st = (CheckState *)state;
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
    if (strcmp(prop->name, "label") == 0) {
        const char *t = ql_ui_node_text(st->label != NULL ? st->label : st->root);
        out->text = (t != NULL) ? t : "";
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_checkbox = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_checkbox_manifest,
    .create = check_create,
    .destroy = check_destroy,
    .set_prop = check_set_prop,
    .get_prop = check_get_prop,
};

/* ================================ Radio ================================= */

#define QL_KIT_RADIOS 12

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *box;
    QLUINodeRT *group;
    QLUINodeRT *radios[QL_KIT_RADIOS];
    uint16_t    count;
    int         checked;
    int         disabled;
} RadioState;

static void radio_apply_group(RadioState *st)
{
    for (uint16_t i = 0; i < st->count; i++) {
        const int on = st->radios[i] == st->root;
        (void)ql_ui_node_set_state(st->ui, st->radios[i],
                                   QL_UI_STATE_CHECKED, on);
    }
    if (st->box != NULL)
        (void)ql_ui_node_set_state(st->ui, st->box, QL_UI_STATE_CHECKED,
                                   st->checked);
}

static void radio_select(RadioState *st, int on)
{
    const int want = (on != 0);
    if (want == st->checked) {
        radio_apply_group(st);
        return;
    }
    st->checked = want;
    radio_apply_group(st);
    {
        int v = st->checked;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void radio_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    RadioState *st = (RadioState *)user;
    if (!st->disabled)
        radio_select(st, 1);
}

/* 方向键在组内移动并选中；Space/Enter 选中当前项 */
static int radio_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                     void *user)
{
    QL_UNUSED(node);
    RadioState *st = (RadioState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;

    if (ev->key == QL_KEY_SPACE || ev->key == QL_KEY_ENTER) {
        if (!st->disabled)
            radio_select(st, 1);
        return 1;
    }

    int idx = -1;
    for (uint16_t i = 0; i < st->count; i++) {
        if (st->radios[i] == st->root) {
            idx = (int)i;
            break;
        }
    }
    if (idx < 0)
        return 0;

    int next = idx;
    switch (ev->key) {
    case QL_KEY_UP:
    case QL_KEY_LEFT:  next = idx - 1; break;
    case QL_KEY_DOWN:
    case QL_KEY_RIGHT: next = idx + 1; break;
    case QL_KEY_HOME:  next = 0; break;
    case QL_KEY_END:   next = (int)st->count - 1; break;
    default: return 0;
    }
    if (next < 0)
        next = 0;
    if (next >= (int)st->count)
        next = (int)st->count - 1;
    if (next == idx)
        return 1;

    /* 走目标项自己的 click 回调：组内状态、事件都由它统一处理 */
    QLUINodeRT *target = st->radios[next];
    (void)ql_ui_set_focus_node(ui, target);
    QLRect r = ql_ui_node_rect(target);
    const ql_coord_t x = (ql_coord_t)(r.x + r.w / 2);
    const ql_coord_t y = (ql_coord_t)(r.y + r.h / 2);
    (void)ql_ui_pointer_down(ui, x, y);
    (void)ql_ui_pointer_up(ui, x, y);
    st->checked =
        ql_ui_node_state(ui, st->root, QL_UI_STATE_CHECKED) == 1;
    return 1;
}

static void *radio_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    RadioState *st = (RadioState *)ql_mem_calloc(1, sizeof(RadioState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->box = ql_kit_find_desc(ui, node, QL_KIT_RADIO_BOX);

    st->group = ql_kit_find_ancestor_class(ui, node, QL_KIT_RADIO_GROUP);
    if (st->group != NULL)
        ql_kit_collect_desc(ui, st->group, QL_KIT_RADIO_CLASS, st->radios,
                            &st->count, QL_KIT_RADIOS);
    if (st->count == 0) {
        st->radios[0] = node;
        st->count = 1;
    }
    st->checked = ql_ui_node_state(ui, node, QL_UI_STATE_CHECKED) == 1;
    (void)ql_ui_set_node_click_cb(ui, node, radio_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, radio_key, st);
    radio_apply_group(st);
    return st;
}

static void radio_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    RadioState *st = (RadioState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_click_cb(st->ui, st->root, NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr radio_set_prop(QLWidget *w, void *state,
                            const QLWidgetProp *prop,
                            const QLWidgetValue *value)
{
    QL_UNUSED(w);
    RadioState *st = (RadioState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "checked") == 0) {
        radio_select(st, value->i);
        return QL_OK;
    }
    if (strcmp(prop->name, "disabled") == 0) {
        st->disabled = (value->i != 0);
        (void)ql_ui_node_set_state(st->ui, st->root, QL_UI_STATE_DISABLED,
                                   st->disabled);
        if (st->box != NULL)
            (void)ql_ui_node_set_state(st->ui, st->box, QL_UI_STATE_DISABLED,
                                       st->disabled);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr radio_get_prop(QLWidget *w, void *state,
                            const QLWidgetProp *prop, QLWidgetValue *out)
{
    QL_UNUSED(w);
    RadioState *st = (RadioState *)state;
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

const QLWidgetBehavior ql_kit_radio = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_radio_manifest,
    .create = radio_create,
    .destroy = radio_destroy,
    .set_prop = radio_set_prop,
    .get_prop = radio_get_prop,
};

/* ================================= List ================================= */

#define QL_KIT_LIST_ROWS 16

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *rows[QL_KIT_LIST_ROWS];
    uint16_t    count;
    int         selected;
} ListState;

static void list_apply(ListState *st)
{
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_node_set_state(st->ui, st->rows[i], QL_UI_STATE_CHECKED,
                                   (int)i == st->selected);
}

static void list_select(ListState *st, int index, int emit)
{
    if (st->count == 0)
        return;
    if (index < -1)
        index = -1;
    if (index >= (int)st->count)
        index = (int)st->count - 1;
    if (index == st->selected)
        return;
    st->selected = index;
    list_apply(st);
    if (emit) {
        int v = st->selected;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void list_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    ListState *st = (ListState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->count; i++)
        if (st->rows[i] == node) {
            list_select(st, (int)i, 1);
            return;
        }
}

static int list_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                    void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    ListState *st = (ListState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN || st->count == 0)
        return 0;
    switch (ev->key) {
    case QL_KEY_UP:
        list_select(st, st->selected - 1, 1);
        return 1;
    case QL_KEY_DOWN:
        list_select(st, st->selected + 1, 1);
        return 1;
    case QL_KEY_HOME:
        list_select(st, 0, 1);
        return 1;
    case QL_KEY_END:
        list_select(st, (int)st->count - 1, 1);
        return 1;
    case QL_KEY_ENTER:
        if (st->selected >= 0) {
            int v = st->selected;
            (void)ql_widget_emit(st->w, "activate", &v);
        }
        return 1;
    default:
        return 0;
    }
}

static void *list_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    ListState *st = (ListState *)ql_mem_calloc(1, sizeof(ListState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->selected = -1;
    ql_kit_collect_desc(ui, node, QL_KIT_LIST_ITEM, st->rows, &st->count,
                        QL_KIT_LIST_ROWS);
    if (st->count == 0) {
        QL_LOGE("ql.list: 模板里没有 .%s", QL_KIT_LIST_ITEM);
        ql_mem_free(st);
        return NULL;
    }
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->rows[i], list_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, list_key, st);
    return st;
}

static void list_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    ListState *st = (ListState *)state;
    if (st == NULL)
        return;
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->rows[i], NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

QLErr ql_kit_list_refresh(QLWidget *w)
{
    if (w == NULL)
        return QL_ERR_INVAL;
    const QLWidgetManifest *m = ql_widget_manifest(w);
    if (m == NULL || m->implements == NULL || strcmp(m->implements, "list") != 0)
        return QL_ERR_UNSUPPORTED;
    ListState *st = (ListState *)ql_widget_state(w);
    if (st == NULL)
        return QL_ERR_INVAL;

    for (uint16_t i = 0; i < st->count; i++)
        if (ql_ui_node_alive(st->rows[i]))
            (void)ql_ui_set_node_click_cb(st->ui, st->rows[i], NULL, NULL);

    st->count = 0;
    ql_kit_collect_desc(st->ui, st->root, QL_KIT_LIST_ITEM, st->rows, &st->count,
                        QL_KIT_LIST_ROWS);
    if (st->count == 0)
        st->selected = -1;
    else if (st->selected >= (int)st->count)
        st->selected = (int)st->count - 1;

    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->rows[i], list_click, st);
    list_apply(st);
    return QL_OK;
}

static QLErr list_set_prop(QLWidget *w, void *state,
                           const QLWidgetProp *prop,
                           const QLWidgetValue *value)
{
    QL_UNUSED(w);
    ListState *st = (ListState *)state;
    if (st == NULL || strcmp(prop->name, "selected") != 0)
        return QL_ERR_UNSUPPORTED;
    list_select(st, value->i, 1);
    return QL_OK;
}

static QLErr list_get_prop(QLWidget *w, void *state,
                           const QLWidgetProp *prop, QLWidgetValue *out)
{
    QL_UNUSED(w);
    ListState *st = (ListState *)state;
    if (st == NULL || strcmp(prop->name, "selected") != 0)
        return QL_ERR_UNSUPPORTED;
    out->i = st->selected;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_list = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_list_manifest,
    .create = list_create,
    .destroy = list_destroy,
    .set_prop = list_set_prop,
    .get_prop = list_get_prop,
};

/* =============================== Progress =============================== */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *bar;
    int         value;
    int         max;
} ProgressState;

static void progress_apply(ProgressState *st)
{
    (void)ql_ui_progress_set(st->ui, st->bar, st->value, st->max);
}

static void *progress_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    ProgressState *st = (ProgressState *)ql_mem_calloc(1, sizeof(ProgressState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->max = 100;
    st->bar = (ql_ui_node_tag(node) == QL_UI_TAG_PROGRESS)
                  ? node
                  : ql_kit_find_tag(node, QL_UI_TAG_PROGRESS);
    if (st->bar == NULL) {
        QL_LOGE("ql.progress: 需要 <progress>");
        ql_mem_free(st);
        return NULL;
    }
    {
        const int perm = ql_ui_progress_permille(ui, st->bar);
        if (perm > 0)
            st->value = perm * st->max / 1000;
    }
    progress_apply(st);
    return st;
}

static void progress_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    ql_mem_free(state);
}

static QLErr progress_set_prop(QLWidget *w, void *state,
                               const QLWidgetProp *prop,
                               const QLWidgetValue *value)
{
    QL_UNUSED(w);
    ProgressState *st = (ProgressState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "value") == 0) {
        st->value = value->i;
        if (st->value < 0)
            st->value = 0;
        if (st->value > st->max)
            st->value = st->max;
        progress_apply(st);
        return QL_OK;
    }
    if (strcmp(prop->name, "max") == 0) {
        st->max = (value->i > 0) ? value->i : 1;
        if (st->value > st->max)
            st->value = st->max;
        progress_apply(st);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr progress_get_prop(QLWidget *w, void *state,
                               const QLWidgetProp *prop, QLWidgetValue *out)
{
    QL_UNUSED(w);
    ProgressState *st = (ProgressState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "value") == 0) {
        out->i = st->value;
        return QL_OK;
    }
    if (strcmp(prop->name, "max") == 0) {
        out->i = st->max;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_progress = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_progress_manifest,
    .create = progress_create,
    .destroy = progress_destroy,
    .set_prop = progress_set_prop,
    .get_prop = progress_get_prop,
};

/* ================================ Tooltip =============================== */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *content;
    int         open;
} TooltipState;

static void tooltip_show(TooltipState *st, int open)
{
    if (st->content == NULL)
        return;
    st->open = (open != 0);
    (void)ql_ui_node_set_hidden(st->ui, st->content, !st->open);
}

static void tooltip_hover(QLUIRoot *ui, QLUINodeRT *node, int entered,
                          void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    TooltipState *st = (TooltipState *)user;
    tooltip_show(st, entered);
}

static void *tooltip_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    TooltipState *st = (TooltipState *)ql_mem_calloc(1, sizeof(TooltipState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->content = ql_kit_find_desc(ui, node, QL_KIT_TOOLTIP_CONTENT);
    if (st->content == NULL) {
        QL_LOGE("ql.tooltip: 需要 .%s", QL_KIT_TOOLTIP_CONTENT);
        ql_mem_free(st);
        return NULL;
    }
    tooltip_show(st, 0);
    (void)ql_ui_set_node_hover_cb(ui, node, tooltip_hover, st);
    return st;
}

static void tooltip_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    TooltipState *st = (TooltipState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_hover_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr tooltip_set_prop(QLWidget *w, void *state,
                              const QLWidgetProp *prop,
                              const QLWidgetValue *value)
{
    QL_UNUSED(w);
    TooltipState *st = (TooltipState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "text") == 0)
        return ql_ui_set_text_copy(st->ui, st->content, value->text);
    if (strcmp(prop->name, "open") == 0) {
        tooltip_show(st, value->i);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr tooltip_get_prop(QLWidget *w, void *state,
                              const QLWidgetProp *prop, QLWidgetValue *out)
{
    QL_UNUSED(w);
    TooltipState *st = (TooltipState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "text") == 0) {
        const char *t = ql_ui_node_text(st->content);
        out->text = (t != NULL) ? t : "";
        return QL_OK;
    }
    if (strcmp(prop->name, "open") == 0) {
        out->i = st->open;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_tooltip = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_tooltip_manifest,
    .create = tooltip_create,
    .destroy = tooltip_destroy,
    .set_prop = tooltip_set_prop,
    .get_prop = tooltip_get_prop,
};

/* ========================= Textarea / IconButton ======================== */

const QLWidgetBehavior ql_kit_textarea = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_textarea_manifest,
    .create = ql_kit_input_create,
    .destroy = ql_kit_input_destroy,
    .set_prop = ql_kit_input_set,
    .get_prop = ql_kit_input_get,
};

const QLWidgetBehavior ql_kit_iconbutton = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_iconbutton_manifest,
    .create = ql_kit_button_create,
    .destroy = ql_kit_button_destroy,
    .set_prop = ql_kit_button_set,
    .get_prop = ql_kit_button_get,
};

/* ------------------------------ 注册入口 ------------------------------ */

QLErr ql_kit_m1_register(void)
{
    const struct {
        QLErr (*fn)(void);
    } regs[] = {
        { ql_kit_checkbox_register }, { ql_kit_radio_register },
        { ql_kit_textarea_register }, { ql_kit_iconbutton_register },
        { ql_kit_list_register }, { ql_kit_progress_register },
        { ql_kit_tooltip_register }, { ql_kit_card_register },
        { ql_kit_badge_register }, { ql_kit_divider_register },
        { ql_kit_spinner_register },
    };
    for (size_t i = 0; i < QL_ARRAY_SIZE(regs); i++) {
        QLErr rc = regs[i].fn();
        if (rc != QL_OK && rc != QL_ERR_EXISTS)
            return rc;
    }
    return QL_OK;
}

#else /* !QL_FEAT_UI_WIDGET */

QLErr ql_kit_m1_register(void)
{
    return QL_ERR_UNSUPPORTED;
}

#endif /* QL_FEAT_UI_WIDGET */
