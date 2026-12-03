/**
 * @file    ql_kit_m2.c
 * @brief   M2 控件：Tree / DatePicker / Popover / VirtualList / ImageViewer / Form。
 *
 * 都走同一套 QLWidgetBehavior + manifest；不新增运行期机制。
 * VirtualList 是"窗口池"版本（固定行池 + first 偏移），真正的滚轮虚拟化
 * 需要 core 的 scroll 回调，留给后续。
 */
#include <qlgl/qlgl.h>
#include "ql_kit.h"
#include "ql_kit_internal.h"

#include "tree_manifest.h"
#include "datepicker_manifest.h"
#include "popover_manifest.h"
#include "vlist_manifest.h"
#include "imageviewer_manifest.h"
#include "formview_manifest.h"
#include "timepicker_manifest.h"
#include "commandpalette_manifest.h"

#include <stdio.h>
#include <string.h>

#if QL_FEAT_UI_WIDGET

/* ================================ Tree ================================= */

#define QL_KIT_TREE_MAX 32

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *items[QL_KIT_TREE_MAX];
    QLUINodeRT *children[QL_KIT_TREE_MAX];
    uint8_t     expanded[QL_KIT_TREE_MAX];
    uint16_t    count;
    int         selected;
} TreeState;

static void tree_collect(TreeState *st, QLUINodeRT *n)
{
    for (QLUINodeRT *c = ql_ui_node_first_child(n); c != NULL;
         c = ql_ui_node_next_sibling(c)) {
        if (ql_ui_node_has_class(st->ui, c, QL_KIT_TREE_ITEM) &&
            st->count < QL_KIT_TREE_MAX) {
            const uint16_t i = st->count++;
            st->items[i] = c;
            st->children[i] = NULL;
            for (QLUINodeRT *s = ql_ui_node_next_sibling(c); s != NULL;
                 s = ql_ui_node_next_sibling(s)) {
                if (ql_ui_node_has_class(st->ui, s, QL_KIT_TREE_CHILDREN)) {
                    st->children[i] = s;
                    break;
                }
            }
        }
        tree_collect(st, c);
    }
}

static void tree_apply(TreeState *st)
{
    for (uint16_t i = 0; i < st->count; i++) {
        (void)ql_ui_node_set_state(st->ui, st->items[i], QL_UI_STATE_CHECKED,
                                   (int)i == st->selected);
        if (st->children[i] != NULL)
            (void)ql_ui_node_set_hidden(st->ui, st->children[i],
                                        !st->expanded[i]);
    }
}

static int tree_visible(TreeState *st, QLUINodeRT *item)
{
    for (QLUINodeRT *p = ql_ui_node_parent(item); p != NULL && p != st->root;
         p = ql_ui_node_parent(p)) {
        if (ql_ui_node_has_class(st->ui, p, QL_KIT_TREE_CHILDREN) &&
            ql_ui_node_hidden(st->ui, p))
            return 0;
    }
    return 1;
}

static void tree_select(TreeState *st, int index, int emit)
{
    if (st->count == 0)
        return;
    if (index < 0)
        index = 0;
    if (index >= (int)st->count)
        index = (int)st->count - 1;
    if (index == st->selected)
        return;
    st->selected = index;
    tree_apply(st);
    if (emit) {
        int v = st->selected;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void tree_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    TreeState *st = (TreeState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->count; i++) {
        if (st->items[i] != node)
            continue;
        tree_select(st, (int)i, 1);
        if (st->children[i] != NULL) {
            st->expanded[i] = !st->expanded[i];
            tree_apply(st);
        }
        return;
    }
}

static int tree_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                    void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    TreeState *st = (TreeState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN || st->count == 0)
        return 0;
    switch (ev->key) {
    case QL_KEY_UP: {
        for (int i = st->selected - 1; i >= 0; i--)
            if (tree_visible(st, st->items[i])) {
                tree_select(st, i, 1);
                return 1;
            }
        return 1;
    }
    case QL_KEY_DOWN: {
        for (int i = st->selected + 1; i < (int)st->count; i++)
            if (tree_visible(st, st->items[i])) {
                tree_select(st, i, 1);
                return 1;
            }
        return 1;
    }
    case QL_KEY_HOME:
        for (uint16_t i = 0; i < st->count; i++)
            if (tree_visible(st, st->items[i])) {
                tree_select(st, (int)i, 1);
                break;
            }
        return 1;
    case QL_KEY_END:
        for (int i = (int)st->count - 1; i >= 0; i--)
            if (tree_visible(st, st->items[i])) {
                tree_select(st, i, 1);
                break;
            }
        return 1;
    case QL_KEY_LEFT:
        if (st->selected >= 0 && st->children[st->selected] != NULL) {
            st->expanded[st->selected] = 0;
            tree_apply(st);
        }
        return 1;
    case QL_KEY_RIGHT:
        if (st->selected >= 0 && st->children[st->selected] != NULL) {
            st->expanded[st->selected] = 1;
            tree_apply(st);
        }
        return 1;
    case QL_KEY_ENTER:
        if (st->children[st->selected] != NULL) {
            st->expanded[st->selected] = !st->expanded[st->selected];
            tree_apply(st);
        } else {
            int v = st->selected;
            (void)ql_widget_emit(st->w, "activate", &v);
        }
        return 1;
    default:
        return 0;
    }
}

static void *tree_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    TreeState *st = (TreeState *)ql_mem_calloc(1, sizeof(TreeState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->selected = -1;
    tree_collect(st, node);
    if (st->count == 0) {
        QL_LOGE("ql.tree: 模板里没有 .%s", QL_KIT_TREE_ITEM);
        ql_mem_free(st);
        return NULL;
    }
    for (uint16_t i = 0; i < st->count; i++) {
        st->expanded[i] = (st->children[i] != NULL &&
                           !ql_ui_node_hidden(ui, st->children[i])) ? 1 : 0;
        (void)ql_ui_set_node_click_cb(ui, st->items[i], tree_click, st);
    }
    st->selected = 0;
    (void)ql_ui_set_node_key_cb(ui, node, tree_key, st);
    tree_apply(st);
    return st;
}

static void tree_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    TreeState *st = (TreeState *)state;
    if (st == NULL)
        return;
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->items[i], NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr tree_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                      const QLWidgetValue *value)
{
    QL_UNUSED(w);
    TreeState *st = (TreeState *)state;
    if (st == NULL || strcmp(prop->name, "selected") != 0)
        return QL_ERR_UNSUPPORTED;
    tree_select(st, value->i, 1);
    return QL_OK;
}

static QLErr tree_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                      QLWidgetValue *out)
{
    QL_UNUSED(w);
    TreeState *st = (TreeState *)state;
    if (st == NULL || strcmp(prop->name, "selected") != 0)
        return QL_ERR_UNSUPPORTED;
    out->i = st->selected;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_tree = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_tree_manifest,
    .create = tree_create,
    .destroy = tree_destroy,
    .set_prop = tree_set,
    .get_prop = tree_get,
};

/* ============================== DatePicker ============================= */

#define QL_KIT_DP_CELLS 42

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *title;
    QLUINodeRT *prev;
    QLUINodeRT *next;
    QLUINodeRT *cells[QL_KIT_DP_CELLS];
    uint16_t    count;
    int         value;      /* YYYYMMDD；0 = 未选 */
    int         view_y;
    int         view_m;
    char        title_buf[16];
    char        cell_buf[QL_KIT_DP_CELLS][12];
} DateState;

static int dp_leap(int y)
{
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

static int dp_days(int y, int m)
{
    static const int d[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m < 1 || m > 12)
        return 30;
    return (m == 2 && dp_leap(y)) ? 29 : d[m - 1];
}

/* 0 = Sunday */
static int dp_weekday(int y, int m, int d)
{
    static const int t[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (m < 3)
        y -= 1;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

static int dp_valid(int v)
{
    const int y = v / 10000, m = (v / 100) % 100, d = v % 100;
    return y >= 1900 && y <= 9999 && m >= 1 && m <= 12 &&
           d >= 1 && d <= dp_days(y, m);
}

static void dp_apply(DateState *st)
{
    if (st->title != NULL) {
        snprintf(st->title_buf, sizeof(st->title_buf), "%04d-%02d",
                 st->view_y, st->view_m);
        (void)ql_ui_set_text(st->ui, st->title, st->title_buf);
    }
    const int lead = dp_weekday(st->view_y, st->view_m, 1);
    const int days = dp_days(st->view_y, st->view_m);
    for (uint16_t i = 0; i < st->count; i++) {
        const int day = (int)i - lead + 1;
        QLUINodeRT *cell = st->cells[i];
        if (day < 1 || day > days) {
            st->cell_buf[i][0] = '\0';
            (void)ql_ui_set_text(st->ui, cell, st->cell_buf[i]);
            (void)ql_ui_node_set_state(st->ui, cell, QL_UI_STATE_DISABLED, 1);
            (void)ql_ui_node_set_state(st->ui, cell, QL_UI_STATE_CHECKED, 0);
            continue;
        }
        snprintf(st->cell_buf[i], sizeof(st->cell_buf[i]), "%d", day);
        (void)ql_ui_set_text(st->ui, cell, st->cell_buf[i]);
        (void)ql_ui_node_set_state(st->ui, cell, QL_UI_STATE_DISABLED, 0);
        const int v = st->view_y * 10000 + st->view_m * 100 + day;
        (void)ql_ui_node_set_state(st->ui, cell, QL_UI_STATE_CHECKED,
                                   v == st->value);
    }
}

static void dp_set_value(DateState *st, int value, int emit)
{
    if (value != 0 && !dp_valid(value))
        return;
    const int old = st->value;
    st->value = value;
    if (value != 0) {
        st->view_y = value / 10000;
        st->view_m = (value / 100) % 100;
    }
    dp_apply(st);
    if (emit && value != old) {
        int v = st->value;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void dp_cell_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    DateState *st = (DateState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->count; i++) {
        if (st->cells[i] != node)
            continue;
        const int lead = dp_weekday(st->view_y, st->view_m, 1);
        const int day = (int)i - lead + 1;
        const int days = dp_days(st->view_y, st->view_m);
        if (day >= 1 && day <= days)
            dp_set_value(st, st->view_y * 10000 + st->view_m * 100 + day, 1);
        return;
    }
}

static void dp_prev_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(node);
    DateState *st = (DateState *)user;
    ql_ui_set_focus_node(ui, st->root);
    if (--st->view_m < 1) {
        st->view_m = 12;
        st->view_y--;
    }
    dp_apply(st);
}

static void dp_next_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(node);
    DateState *st = (DateState *)user;
    ql_ui_set_focus_node(ui, st->root);
    if (++st->view_m > 12) {
        st->view_m = 1;
        st->view_y++;
    }
    dp_apply(st);
}

static int dp_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                  void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    DateState *st = (DateState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;

    int v = st->value;
    if (v == 0)
        v = st->view_y * 10000 + st->view_m * 100 + 1;
    int y = v / 10000, m = (v / 100) % 100, d = v % 100;

    switch (ev->key) {
    case QL_KEY_LEFT:
    case QL_KEY_RIGHT: {
        const int delta = (ev->key == QL_KEY_LEFT) ? -1 : 1;
        d += delta;
        while (d < 1) {
            if (--m < 1) {
                m = 12;
                y--;
            }
            d += dp_days(y, m);
        }
        while (d > dp_days(y, m)) {
            d -= dp_days(y, m);
            if (++m > 12) {
                m = 1;
                y++;
            }
        }
        dp_set_value(st, y * 10000 + m * 100 + d, 1);
        return 1;
    }
    case QL_KEY_UP:
    case QL_KEY_DOWN: {
        const int delta = (ev->key == QL_KEY_UP) ? -7 : 7;
        d += delta;
        while (d < 1) {
            if (--m < 1) {
                m = 12;
                y--;
            }
            d += dp_days(y, m);
        }
        while (d > dp_days(y, m)) {
            d -= dp_days(y, m);
            if (++m > 12) {
                m = 1;
                y++;
            }
        }
        dp_set_value(st, y * 10000 + m * 100 + d, 1);
        return 1;
    }
    case QL_KEY_PAGE_UP:
    case QL_KEY_PAGE_DOWN:
        if (ev->key == QL_KEY_PAGE_UP) {
            if (--st->view_m < 1) {
                st->view_m = 12;
                st->view_y--;
            }
        } else if (++st->view_m > 12) {
            st->view_m = 1;
            st->view_y++;
        }
        dp_apply(st);
        return 1;
    case QL_KEY_HOME:
        dp_set_value(st, st->view_y * 10000 + st->view_m * 100 + 1, 1);
        return 1;
    case QL_KEY_END:
        dp_set_value(st, st->view_y * 10000 + st->view_m * 100 +
                            dp_days(st->view_y, st->view_m), 1);
        return 1;
    default:
        return 0;
    }
}

static void *dp_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    DateState *st = (DateState *)ql_mem_calloc(1, sizeof(DateState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->view_y = 2026;
    st->view_m = 1;
    st->title = ql_kit_find_desc(ui, node, QL_KIT_DP_TITLE);
    st->prev = ql_kit_find_desc(ui, node, QL_KIT_DP_PREV);
    st->next = ql_kit_find_desc(ui, node, QL_KIT_DP_NEXT);
    ql_kit_collect_desc(ui, node, QL_KIT_DP_CELL, st->cells, &st->count,
                        QL_KIT_DP_CELLS);
    if (st->count == 0) {
        QL_LOGE("ql.datepicker: 模板里没有 .%s", QL_KIT_DP_CELL);
        ql_mem_free(st);
        return NULL;
    }
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->cells[i], dp_cell_click, st);
    if (st->prev != NULL)
        (void)ql_ui_set_node_click_cb(ui, st->prev, dp_prev_click, st);
    if (st->next != NULL)
        (void)ql_ui_set_node_click_cb(ui, st->next, dp_next_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, dp_key, st);
    dp_apply(st);
    return st;
}

static void dp_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    DateState *st = (DateState *)state;
    if (st == NULL)
        return;
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->cells[i], NULL, NULL);
    if (st->prev != NULL)
        (void)ql_ui_set_node_click_cb(st->ui, st->prev, NULL, NULL);
    if (st->next != NULL)
        (void)ql_ui_set_node_click_cb(st->ui, st->next, NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr dp_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                    const QLWidgetValue *value)
{
    QL_UNUSED(w);
    DateState *st = (DateState *)state;
    if (st == NULL || strcmp(prop->name, "value") != 0)
        return QL_ERR_UNSUPPORTED;
    dp_set_value(st, value->i, 1);
    return QL_OK;
}

static QLErr dp_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                    QLWidgetValue *out)
{
    QL_UNUSED(w);
    DateState *st = (DateState *)state;
    if (st == NULL || strcmp(prop->name, "value") != 0)
        return QL_ERR_UNSUPPORTED;
    out->i = st->value;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_datepicker = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_datepicker_manifest,
    .create = dp_create,
    .destroy = dp_destroy,
    .set_prop = dp_set,
    .get_prop = dp_get,
};

/* =============================== Popover =============================== */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *trigger;
    QLUINodeRT *content;
    int         open;
} PopoverState;

static void popover_set(PopoverState *st, int open, int emit)
{
    const int want = (open != 0);
    if (st->content == NULL || want == st->open)
        return;
    st->open = want;
    (void)ql_ui_node_set_hidden(st->ui, st->content, !want);
    if (emit) {
        int v = st->open;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void popover_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(node);
    PopoverState *st = (PopoverState *)user;
    ql_ui_set_focus_node(ui, st->root);
    popover_set(st, !st->open, 1);
}

static int popover_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                       void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    PopoverState *st = (PopoverState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    if (ev->key == QL_KEY_ESCAPE && st->open) {
        popover_set(st, 0, 1);
        return 1;
    }
    if ((ev->key == QL_KEY_ENTER || ev->key == QL_KEY_SPACE) && st->open == 0) {
        popover_set(st, 1, 1);
        return 1;
    }
    return 0;
}

static void *popover_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    PopoverState *st = (PopoverState *)ql_mem_calloc(1, sizeof(PopoverState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->trigger = ql_kit_find_desc(ui, node, QL_KIT_POPOVER_TRIGGER);
    st->content = ql_kit_find_desc(ui, node, QL_KIT_POPOVER_CONTENT);
    if (st->trigger == NULL || st->content == NULL) {
        QL_LOGE("ql.popover: 需要 .%s 与 .%s", QL_KIT_POPOVER_TRIGGER,
                QL_KIT_POPOVER_CONTENT);
        ql_mem_free(st);
        return NULL;
    }
    st->open = 0;
    (void)ql_ui_node_set_hidden(ui, st->content, 1);
    (void)ql_ui_set_node_click_cb(ui, st->trigger, popover_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, popover_key, st);
    return st;
}

static void popover_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    PopoverState *st = (PopoverState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_click_cb(st->ui, st->trigger, NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr popover_set_prop(QLWidget *w, void *state,
                              const QLWidgetProp *prop,
                              const QLWidgetValue *value)
{
    QL_UNUSED(w);
    PopoverState *st = (PopoverState *)state;
    if (st == NULL || strcmp(prop->name, "open") != 0)
        return QL_ERR_UNSUPPORTED;
    popover_set(st, value->i, 1);
    return QL_OK;
}

static QLErr popover_get_prop(QLWidget *w, void *state,
                              const QLWidgetProp *prop, QLWidgetValue *out)
{
    QL_UNUSED(w);
    PopoverState *st = (PopoverState *)state;
    if (st == NULL || strcmp(prop->name, "open") != 0)
        return QL_ERR_UNSUPPORTED;
    out->i = st->open;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_popover = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_popover_manifest,
    .create = popover_create,
    .destroy = popover_destroy,
    .set_prop = popover_set_prop,
    .get_prop = popover_get_prop,
};

/* ============================== VirtualList ============================ */

#define QL_KIT_VLIST_ROWS 8

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *rows[QL_KIT_VLIST_ROWS];
    uint16_t    row_count;
    int         count;
    int         first;
    int         selected;
    char        prefix[32];
    char        labels[QL_KIT_VLIST_ROWS][64];
} VListState;

static void vlist_apply(VListState *st)
{
    if (st->count < 0)
        st->count = 0;
    const int max_first = (st->count > (int)st->row_count)
                              ? st->count - (int)st->row_count
                              : 0;
    if (st->first < 0)
        st->first = 0;
    if (st->first > max_first)
        st->first = max_first;
    if (st->selected >= st->count)
        st->selected = st->count - 1;

    for (uint16_t i = 0; i < st->row_count; i++) {
        const int idx = st->first + (int)i;
        if (idx >= st->count) {
            (void)ql_ui_node_set_hidden(st->ui, st->rows[i], 1);
            continue;
        }
        (void)ql_ui_node_set_hidden(st->ui, st->rows[i], 0);
        snprintf(st->labels[i], sizeof(st->labels[i]), "%s%d", st->prefix,
                 idx + 1);
        (void)ql_ui_set_text(st->ui, st->rows[i], st->labels[i]);
        (void)ql_ui_node_set_state(st->ui, st->rows[i], QL_UI_STATE_CHECKED,
                                   idx == st->selected);
    }
}

static void vlist_select(VListState *st, int index, int emit)
{
    if (st->count == 0)
        return;
    if (index < 0)
        index = 0;
    if (index >= st->count)
        index = st->count - 1;
    if (index == st->selected)
        return;
    st->selected = index;
    if (st->selected < st->first)
        st->first = st->selected;
    if (st->selected >= st->first + (int)st->row_count)
        st->first = st->selected - (int)st->row_count + 1;
    vlist_apply(st);
    if (emit) {
        int v = st->selected;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void vlist_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    VListState *st = (VListState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->row_count; i++)
        if (st->rows[i] == node)
            vlist_select(st, st->first + (int)i, 1);
}

static int vlist_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                     void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    VListState *st = (VListState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN || st->count == 0)
        return 0;
    switch (ev->key) {
    case QL_KEY_UP:
        vlist_select(st, st->selected - 1, 1);
        return 1;
    case QL_KEY_DOWN:
        vlist_select(st, st->selected + 1, 1);
        return 1;
    case QL_KEY_PAGE_UP:
        st->first -= (int)st->row_count;
        vlist_apply(st);
        return 1;
    case QL_KEY_PAGE_DOWN:
        st->first += (int)st->row_count;
        vlist_apply(st);
        return 1;
    case QL_KEY_HOME:
        vlist_select(st, 0, 1);
        return 1;
    case QL_KEY_END:
        vlist_select(st, st->count - 1, 1);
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

static void *vlist_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    VListState *st = (VListState *)ql_mem_calloc(1, sizeof(VListState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->selected = -1;
    snprintf(st->prefix, sizeof(st->prefix), "Item ");
    ql_kit_collect_desc(ui, node, QL_KIT_VLIST_ITEM, st->rows, &st->row_count,
                        QL_KIT_VLIST_ROWS);
    if (st->row_count == 0) {
        QL_LOGE("ql.vlist: 模板里没有 .%s", QL_KIT_VLIST_ITEM);
        ql_mem_free(st);
        return NULL;
    }
    for (uint16_t i = 0; i < st->row_count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->rows[i], vlist_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, vlist_key, st);
    vlist_apply(st);
    return st;
}

static void vlist_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    VListState *st = (VListState *)state;
    if (st == NULL)
        return;
    for (uint16_t i = 0; i < st->row_count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->rows[i], NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr vlist_set_prop(QLWidget *w, void *state,
                            const QLWidgetProp *prop,
                            const QLWidgetValue *value)
{
    QL_UNUSED(w);
    VListState *st = (VListState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "count") == 0) {
        st->count = value->i;
        if (st->selected >= st->count)
            st->selected = st->count - 1;
        vlist_apply(st);
        return QL_OK;
    }
    if (strcmp(prop->name, "first") == 0) {
        st->first = value->i;
        vlist_apply(st);
        return QL_OK;
    }
    if (strcmp(prop->name, "selected") == 0) {
        vlist_select(st, value->i, 1);
        return QL_OK;
    }
    if (strcmp(prop->name, "prefix") == 0) {
        snprintf(st->prefix, sizeof(st->prefix), "%s",
                 (value->text != NULL) ? value->text : "");
        vlist_apply(st);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr vlist_get_prop(QLWidget *w, void *state,
                            const QLWidgetProp *prop, QLWidgetValue *out)
{
    QL_UNUSED(w);
    VListState *st = (VListState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "count") == 0)
        out->i = st->count;
    else if (strcmp(prop->name, "first") == 0)
        out->i = st->first;
    else if (strcmp(prop->name, "selected") == 0)
        out->i = st->selected;
    else if (strcmp(prop->name, "prefix") == 0)
        out->text = st->prefix;
    else
        return QL_ERR_UNSUPPORTED;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_vlist = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_vlist_manifest,
    .create = vlist_create,
    .destroy = vlist_destroy,
    .set_prop = vlist_set_prop,
    .get_prop = vlist_get_prop,
};

/* ============================== ImageViewer ============================ */

#define QL_KIT_IV_MAX 16

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *imgs[QL_KIT_IV_MAX];
    QLUINodeRT *prev;
    QLUINodeRT *next;
    QLUINodeRT *caption;
    uint16_t    count;
    int         index;
    char        cap[32];
} IVState;

static void iv_apply(IVState *st)
{
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_node_set_hidden(st->ui, st->imgs[i], (int)i != st->index);
    if (st->caption != NULL) {
        snprintf(st->cap, sizeof(st->cap), "%d / %d", st->index + 1,
                 (int)st->count);
        (void)ql_ui_set_text(st->ui, st->caption, st->cap);
    }
}

static void iv_select(IVState *st, int index, int emit)
{
    if (st->count == 0)
        return;
    if (index < 0)
        index = (int)st->count - 1;
    if (index >= (int)st->count)
        index = 0;
    if (index == st->index)
        return;
    st->index = index;
    iv_apply(st);
    if (emit) {
        int v = st->index;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void iv_prev_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(node);
    IVState *st = (IVState *)user;
    ql_ui_set_focus_node(ui, st->root);
    iv_select(st, st->index - 1, 1);
}

static void iv_next_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(node);
    IVState *st = (IVState *)user;
    ql_ui_set_focus_node(ui, st->root);
    iv_select(st, st->index + 1, 1);
}

static int iv_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                  void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    IVState *st = (IVState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    switch (ev->key) {
    case QL_KEY_LEFT:
        iv_select(st, st->index - 1, 1);
        return 1;
    case QL_KEY_RIGHT:
        iv_select(st, st->index + 1, 1);
        return 1;
    case QL_KEY_HOME:
        iv_select(st, 0, 1);
        return 1;
    case QL_KEY_END:
        iv_select(st, (int)st->count - 1, 1);
        return 1;
    default:
        return 0;
    }
}

static void *iv_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    IVState *st = (IVState *)ql_mem_calloc(1, sizeof(IVState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    ql_kit_collect_desc(ui, node, QL_KIT_IVIEWER_IMAGE, st->imgs, &st->count,
                        QL_KIT_IV_MAX);
    if (st->count == 0) {
        QL_LOGE("ql.imageviewer: 模板里没有 .%s", QL_KIT_IVIEWER_IMAGE);
        ql_mem_free(st);
        return NULL;
    }
    st->prev = ql_kit_find_desc(ui, node, QL_KIT_IVIEWER_PREV);
    st->next = ql_kit_find_desc(ui, node, QL_KIT_IVIEWER_NEXT);
    st->caption = ql_kit_find_desc(ui, node, QL_KIT_IVIEWER_CAPTION);
    if (st->prev != NULL)
        (void)ql_ui_set_node_click_cb(ui, st->prev, iv_prev_click, st);
    if (st->next != NULL)
        (void)ql_ui_set_node_click_cb(ui, st->next, iv_next_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, iv_key, st);
    iv_apply(st);
    return st;
}

static void iv_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    IVState *st = (IVState *)state;
    if (st == NULL)
        return;
    if (st->prev != NULL)
        (void)ql_ui_set_node_click_cb(st->ui, st->prev, NULL, NULL);
    if (st->next != NULL)
        (void)ql_ui_set_node_click_cb(st->ui, st->next, NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr iv_set_prop(QLWidget *w, void *state, const QLWidgetProp *prop,
                         const QLWidgetValue *value)
{
    QL_UNUSED(w);
    IVState *st = (IVState *)state;
    if (st == NULL || strcmp(prop->name, "index") != 0)
        return QL_ERR_UNSUPPORTED;
    if (value->i < 0)
        iv_select(st, 0, 1);
    else if (value->i >= (int)st->count)
        iv_select(st, (int)st->count - 1, 1);
    else
        iv_select(st, value->i, 1);
    return QL_OK;
}

static QLErr iv_get_prop(QLWidget *w, void *state, const QLWidgetProp *prop,
                         QLWidgetValue *out)
{
    QL_UNUSED(w);
    IVState *st = (IVState *)state;
    if (st == NULL || strcmp(prop->name, "index") != 0)
        return QL_ERR_UNSUPPORTED;
    out->i = st->index;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_imageviewer = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_imageviewer_manifest,
    .create = iv_create,
    .destroy = iv_destroy,
    .set_prop = iv_set_prop,
    .get_prop = iv_get_prop,
};


/* ============================== TimePicker ============================= */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *values[2];
    QLUINodeRT *ups[2];
    QLUINodeRT *downs[2];
    uint16_t    value_count;
    uint16_t    up_count;
    uint16_t    down_count;
    int         hour;
    int         minute;
    char        buf[2][4];
} TimeState;

static void tp_apply(TimeState *st)
{
    if (st->value_count > 0) {
        snprintf(st->buf[0], sizeof(st->buf[0]), "%02d", st->hour);
        (void)ql_ui_set_text(st->ui, st->values[0], st->buf[0]);
    }
    if (st->value_count > 1) {
        snprintf(st->buf[1], sizeof(st->buf[1]), "%02d", st->minute);
        (void)ql_ui_set_text(st->ui, st->values[1], st->buf[1]);
    }
}

static int tp_value(const TimeState *st)
{
    return st->hour * 100 + st->minute;
}

static void tp_set_time(TimeState *st, int hour, int minute, int emit)
{
    while (hour < 0) hour += 24;
    while (hour > 23) hour -= 24;
    while (minute < 0) minute += 60;
    while (minute > 59) minute -= 60;
    const int old = tp_value(st);
    st->hour = hour;
    st->minute = minute;
    tp_apply(st);
    if (emit && tp_value(st) != old) {
        int v = tp_value(st);
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void tp_bump(TimeState *st, int col, int delta, int emit)
{
    if (col == 0)
        tp_set_time(st, st->hour + delta, st->minute, emit);
    else
        tp_set_time(st, st->hour, st->minute + delta, emit);
}

static void tp_up_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    TimeState *st = (TimeState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->up_count; i++)
        if (st->ups[i] == node) {
            tp_bump(st, (int)i, 1, 1);
            return;
        }
}

static void tp_down_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    TimeState *st = (TimeState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->down_count; i++)
        if (st->downs[i] == node) {
            tp_bump(st, (int)i, -1, 1);
            return;
        }
}

static int tp_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                  void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    TimeState *st = (TimeState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    switch (ev->key) {
    case QL_KEY_UP:    tp_bump(st, 1, 1, 1); return 1;
    case QL_KEY_DOWN:  tp_bump(st, 1, -1, 1); return 1;
    case QL_KEY_LEFT:  tp_bump(st, 0, -1, 1); return 1;
    case QL_KEY_RIGHT: tp_bump(st, 0, 1, 1); return 1;
    default: return 0;
    }
}

static void *tp_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    TimeState *st = (TimeState *)ql_mem_calloc(1, sizeof(TimeState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->hour = 12;
    st->minute = 0;
    ql_kit_collect_desc(ui, node, QL_KIT_TP_VALUE, st->values, &st->value_count, 2);
    ql_kit_collect_desc(ui, node, QL_KIT_TP_UP, st->ups, &st->up_count, 2);
    ql_kit_collect_desc(ui, node, QL_KIT_TP_DOWN, st->downs, &st->down_count, 2);
    if (st->value_count < 2) {
        QL_LOGE("ql.timepicker: 需要两个 .%s", QL_KIT_TP_VALUE);
        ql_mem_free(st);
        return NULL;
    }
    for (uint16_t i = 0; i < st->up_count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->ups[i], tp_up_click, st);
    for (uint16_t i = 0; i < st->down_count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->downs[i], tp_down_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, tp_key, st);
    tp_apply(st);
    return st;
}

static void tp_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    TimeState *st = (TimeState *)state;
    if (st == NULL)
        return;
    for (uint16_t i = 0; i < st->up_count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->ups[i], NULL, NULL);
    for (uint16_t i = 0; i < st->down_count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->downs[i], NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr tp_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                    const QLWidgetValue *value)
{
    QL_UNUSED(w);
    TimeState *st = (TimeState *)state;
    if (st == NULL || strcmp(prop->name, "value") != 0)
        return QL_ERR_UNSUPPORTED;
    int v = value->i;
    if (v < 0) v = 0;
    if (v > 2359) v = 2359;
    tp_set_time(st, v / 100, v % 100, 1);
    return QL_OK;
}

static QLErr tp_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                    QLWidgetValue *out)
{
    QL_UNUSED(w);
    TimeState *st = (TimeState *)state;
    if (st == NULL || strcmp(prop->name, "value") != 0)
        return QL_ERR_UNSUPPORTED;
    out->i = tp_value(st);
    return QL_OK;
}

const QLWidgetBehavior ql_kit_timepicker = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_timepicker_manifest,
    .create = tp_create,
    .destroy = tp_destroy,
    .set_prop = tp_set,
    .get_prop = tp_get,
};

/* ============================ CommandPalette =========================== */

#define QL_KIT_CMD_MAX 24

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *input;
    QLUINodeRT *items[QL_KIT_CMD_MAX];
    uint8_t     visible[QL_KIT_CMD_MAX];
    uint16_t    count;
    int         selected;
    int         open;
} CmdState;

static int ci_contains(const char *hay, const char *needle)
{
    if (needle == NULL || needle[0] == '\0')
        return 1;
    const size_t nl = strlen(needle);
    for (const char *p = hay; *p != '\0'; p++) {
        size_t i = 0;
        while (i < nl) {
            char a = p[i], b = needle[i];
            if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
            if (a != b) break;
            i++;
        }
        if (i == nl) return 1;
    }
    return 0;
}

static void cmd_apply(CmdState *st)
{
    if (st->selected >= (int)st->count)
        st->selected = (int)st->count - 1;
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_node_set_state(st->ui, st->items[i], QL_UI_STATE_CHECKED,
                                   (int)i == st->selected);
}

static void cmd_filter(CmdState *st, const char *query)
{
    int first = -1;
    for (uint16_t i = 0; i < st->count; i++) {
        const int match = ci_contains(ql_ui_node_text(st->items[i]), query);
        st->visible[i] = (uint8_t)(match ? 1 : 0);
        (void)ql_ui_node_set_hidden(st->ui, st->items[i], !match);
        if (match && first < 0)
            first = (int)i;
    }
    st->selected = first;
    cmd_apply(st);
}

static void cmd_input_changed(QLUIRoot *ui, QLUINodeRT *node,
                              const char *value, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    cmd_filter((CmdState *)user, value);
}

static int cmd_next_visible(CmdState *st, int from, int dir)
{
    for (int i = from + dir; i >= 0 && i < (int)st->count; i += dir)
        if (st->visible[i])
            return i;
    return -1;
}

static void cmd_select(CmdState *st, int index, int emit)
{
    if (index < 0 || index >= (int)st->count || !st->visible[index])
        return;
    if (index == st->selected)
        return;
    st->selected = index;
    cmd_apply(st);
    if (emit) {
        int v = index;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void cmd_run(CmdState *st)
{
    if (st->selected < 0 || st->selected >= (int)st->count ||
        !st->visible[st->selected])
        return;
    int v = st->selected;
    (void)ql_widget_emit(st->w, "run", &v);
}

static void cmd_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    CmdState *st = (CmdState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->count; i++)
        if (st->items[i] == node) {
            cmd_select(st, (int)i, 1);
            cmd_run(st);
            return;
        }
}

static int cmd_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                   void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    CmdState *st = (CmdState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    switch (ev->key) {
    case QL_KEY_DOWN: {
        int n = cmd_next_visible(st, st->selected, 1);
        if (n >= 0) cmd_select(st, n, 1);
        return 1;
    }
    case QL_KEY_UP: {
        int n = cmd_next_visible(st, st->selected, -1);
        if (n >= 0) cmd_select(st, n, 1);
        return 1;
    }
    case QL_KEY_ENTER:
        cmd_run(st);
        return 1;
    case QL_KEY_ESCAPE:
        if (st->open) {
            st->open = 0;
            (void)ql_ui_node_set_hidden(ui, st->root, 1);
            int v = 0;
            (void)ql_widget_emit(st->w, "change", &v);
        }
        return 1;
    default:
        return 0;
    }
}

static void *cmd_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    CmdState *st = (CmdState *)ql_mem_calloc(1, sizeof(CmdState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->selected = -1;
    st->open = 1;
    st->input = ql_kit_find_desc(ui, node, QL_KIT_CMD_INPUT);
    ql_kit_collect_desc(ui, node, QL_KIT_CMD_ITEM, st->items, &st->count,
                        QL_KIT_CMD_MAX);
    if (st->count == 0) {
        QL_LOGE("ql.commandpalette: 模板里没有 .%s", QL_KIT_CMD_ITEM);
        ql_mem_free(st);
        return NULL;
    }
    if (st->input != NULL)
        (void)ql_ui_set_node_value_cb(ui, st->input, cmd_input_changed, st);
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->items[i], cmd_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, cmd_key, st);
    cmd_filter(st, "");
    return st;
}

static void cmd_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    CmdState *st = (CmdState *)state;
    if (st == NULL)
        return;
    if (st->input != NULL)
        (void)ql_ui_set_node_value_cb(st->ui, st->input, NULL, NULL);
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->items[i], NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr cmd_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                     const QLWidgetValue *value)
{
    QL_UNUSED(w);
    CmdState *st = (CmdState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "selected") == 0) {
        if (value->i >= 0 && value->i < (int)st->count)
            cmd_select(st, value->i, 1);
        return QL_OK;
    }
    if (strcmp(prop->name, "open") == 0) {
        st->open = (value->i != 0);
        (void)ql_ui_node_set_hidden(st->ui, st->root, !st->open);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr cmd_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                     QLWidgetValue *out)
{
    QL_UNUSED(w);
    CmdState *st = (CmdState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "selected") == 0)
        out->i = st->selected;
    else if (strcmp(prop->name, "open") == 0)
        out->i = st->open;
    else
        return QL_ERR_UNSUPPORTED;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_commandpalette = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_commandpalette_manifest,
    .create = cmd_create,
    .destroy = cmd_destroy,
    .set_prop = cmd_set,
    .get_prop = cmd_get,
};

/* ================================= Form ================================ */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
} FormState;

static void *form_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    FormState *st = (FormState *)ql_mem_calloc(1, sizeof(FormState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    return st;
}

static void form_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    ql_mem_free(state);
}

const QLWidgetBehavior ql_kit_formview = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_formview_manifest,
    .create = form_create,
    .destroy = form_destroy,
};

QLErr ql_kit_form_validate(QLWidget *form, const QLKitRule *rules,
                           int count, int *first_bad)
{
    if (form == NULL || rules == NULL || count < 0)
        return QL_ERR_INVAL;
    QLUIRoot *ui = ql_widget_root(form);
    if (ui == NULL)
        return QL_ERR_INVAL;
    if (first_bad != NULL)
        *first_bad = -1;

    /* 先清掉这些字段的旧错误 */
    for (int i = 0; i < count; i++) {
        if (rules[i].field_id == NULL)
            continue;
        QLWidget *ff = ql_widget_find(ui, rules[i].field_id);
        if (ff != NULL)
            (void)ql_widget_set_text(ff, "error", "");
    }

    for (int i = 0; i < count; i++) {
        const char *value = "";
        QLWidget *in = (rules[i].input_id != NULL)
                           ? ql_widget_find(ui, rules[i].input_id)
                           : NULL;
        if (in != NULL) {
            const char *v = NULL;
            if (ql_widget_get_text(in, "value", &v) == QL_OK && v != NULL)
                value = v;
        } else if (rules[i].input_id != NULL) {
            QLUINodeRT *node = ql_ui_find_by_id(ui, rules[i].input_id);
            if (node != NULL)
                value = ql_ui_node_text(node);
        }

        int ok = 1;
        switch (rules[i].kind) {
        case QL_KIT_RULE_REQUIRED:
            ok = (value[0] != '\0');
            break;
        case QL_KIT_RULE_MIN_LEN:
            ok = ((int)strlen(value) >= rules[i].arg);
            break;
        case QL_KIT_RULE_MAX_LEN:
            ok = ((int)strlen(value) <= rules[i].arg);
            break;
        case QL_KIT_RULE_EQUALS:
            ok = (rules[i].equals != NULL && strcmp(value, rules[i].equals) == 0);
            break;
        default:
            ok = 0;
            break;
        }
        if (!ok) {
            if (rules[i].field_id != NULL) {
                QLWidget *ff = ql_widget_find(ui, rules[i].field_id);
                if (ff != NULL)
                    (void)ql_widget_set_text(ff, "error",
                                             (rules[i].message != NULL)
                                                 ? rules[i].message
                                                 : "输入不合法");
            }
            if (first_bad != NULL)
                *first_bad = i;
            int v = i;
            (void)ql_widget_emit(form, "invalid", &v);
            return QL_ERR_INVAL;
        }
    }
    (void)ql_widget_emit(form, "submit", NULL);
    return QL_OK;
}

/* =============================== 注册入口 ============================== */

QLErr ql_kit_m2_register(void)
{
    QLErr rc = ql_kit_tree_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_datepicker_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_popover_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_vlist_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_imageviewer_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_formview_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_timepicker_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_commandpalette_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    return QL_OK;
}

#else /* !QL_FEAT_UI_WIDGET */

QLErr ql_kit_m2_register(void) { return QL_ERR_UNSUPPORTED; }
QLErr ql_kit_form_validate(QLWidget *form, const QLKitRule *rules,
                           int count, int *first_bad)
{
    QL_UNUSED(form);
    QL_UNUSED(rules);
    QL_UNUSED(count);
    QL_UNUSED(first_bad);
    return QL_ERR_UNSUPPORTED;
}

#endif /* QL_FEAT_UI_WIDGET */
