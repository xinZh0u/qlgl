/**
 * @file    ql_kit_data.c
 * @brief   官方 Kit 的数据控件：Table / Menu / Slider。
 *
 *   Table    静态行（模板里写死），Widget 管选中与键盘；不建删节点。
 *   Menu     按钮 + 弹出列表；点条目发 select，面板用 set_hidden 切。
 *   Slider   用 core 的 <progress> 画填充；按下/拖动靠
 *            `ql_ui_set_node_pointer_cb()` 的捕获语义。
 *
 * 模板约定：
 *
 *   <table id="tbl" class="ql-table">
 *     <thead><tr><th>名字</th><th>大小</th></tr></thead>
 *     <tbody>
 *       <tr class="ql-row"><td>A</td><td>1</td></tr>
 *     </tbody>
 *   </table>
 *
 *   <div id="menu" class="ql-menu">
 *     <div class="ql-menu-button">文件</div>
 *     <div class="ql-menu-list">
 *       <div class="ql-menu-item">新建</div>
 *       <div class="ql-menu-item">打开</div>
 *     </div>
 *   </div>
 *
 *   <div id="vol" class="ql-slider">
 *     <progress class="ql-slider-fill" max="100" value="30"></progress>
 *   </div>
 */
#include <qlgl/qlgl.h>
#include "ql_kit.h"

#include "menu_manifest.h"
#include "slider_manifest.h"
#include "table_manifest.h"
#include "ql_kit_internal.h"

#include <string.h>

#if QL_FEAT_UI_WIDGET

/* ================================= Table ================================ */

#define QL_KIT_TABLE_ROWS 16

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *rows[QL_KIT_TABLE_ROWS];
    uint16_t    count;
    int         selected;
} TableState;

static void table_apply(TableState *st)
{
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_node_set_state(st->ui, st->rows[i], QL_UI_STATE_CHECKED,
                                   (int)i == st->selected);
}

static void table_select(TableState *st, int index, int emit)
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
    table_apply(st);
    if (emit) {
        int v = st->selected;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void table_row_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    TableState *st = (TableState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->count; i++)
        if (st->rows[i] == node) {
            table_select(st, (int)i, 1);
            return;
        }
}

static int table_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                     void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    TableState *st = (TableState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN || st->count == 0)
        return 0;
    switch (ev->key) {
    case QL_KEY_UP:
        table_select(st, st->selected - 1, 1);
        return 1;
    case QL_KEY_DOWN:
        table_select(st, st->selected + 1, 1);
        return 1;
    case QL_KEY_HOME:
        table_select(st, 0, 1);
        return 1;
    case QL_KEY_END:
        table_select(st, (int)st->count - 1, 1);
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

static void *table_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    TableState *st = (TableState *)ql_mem_calloc(1, sizeof(TableState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->selected = -1;

    ql_kit_collect_desc(ui, node, QL_KIT_TABLE_ROW, st->rows, &st->count,
                        QL_KIT_TABLE_ROWS);
    if (st->count == 0) {
        QL_LOGE("ql.table: 模板里没有 .%s", QL_KIT_TABLE_ROW);
        ql_mem_free(st);
        return NULL;
    }
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->rows[i], table_row_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, table_key, st);
    return st;
}

static void table_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    TableState *st = (TableState *)state;
    if (st == NULL)
        return;
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->rows[i], NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

QLErr ql_kit_table_refresh(QLWidget *w)
{
    if (w == NULL)
        return QL_ERR_INVAL;
    const QLWidgetManifest *m = ql_widget_manifest(w);
    if (m == NULL || m->implements == NULL || strcmp(m->implements, "table") != 0)
        return QL_ERR_UNSUPPORTED;
    TableState *st = (TableState *)ql_widget_state(w);
    if (st == NULL)
        return QL_ERR_INVAL;

    for (uint16_t i = 0; i < st->count; i++)
        if (ql_ui_node_alive(st->rows[i]))
            (void)ql_ui_set_node_click_cb(st->ui, st->rows[i], NULL, NULL);

    st->count = 0;
    ql_kit_collect_desc(st->ui, st->root, QL_KIT_TABLE_ROW, st->rows, &st->count,
                        QL_KIT_TABLE_ROWS);
    if (st->count == 0)
        st->selected = -1;
    else if (st->selected >= (int)st->count)
        st->selected = (int)st->count - 1;

    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->rows[i], table_row_click, st);
    table_apply(st);
    return QL_OK;
}

static QLErr table_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                       const QLWidgetValue *value)
{
    QL_UNUSED(w);
    TableState *st = (TableState *)state;
    if (st == NULL || strcmp(prop->name, "selected") != 0)
        return QL_ERR_UNSUPPORTED;
    table_select(st, value->i, 1);
    return QL_OK;
}

static QLErr table_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                       QLWidgetValue *out)
{
    QL_UNUSED(w);
    TableState *st = (TableState *)state;
    if (st == NULL || strcmp(prop->name, "selected") != 0)
        return QL_ERR_UNSUPPORTED;
    out->i = st->selected;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_table = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_table_manifest,
    .create = table_create,
    .destroy = table_destroy,
    .set_prop = table_set,
    .get_prop = table_get,
};

/* ================================= Menu ================================= */

#define QL_KIT_MENU_ITEMS 8

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *button;
    QLUINodeRT *list;
    QLUINodeRT *items[QL_KIT_MENU_ITEMS];
    uint16_t    count;
    int         open;
    int         active;     /* 键盘高亮 */
    int         selected;   /* 最近一次选中 */
} MenuState;

static void menu_mark(MenuState *st, int index)
{
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_node_set_state(st->ui, st->items[i], QL_UI_STATE_CHECKED,
                                   (int)i == index);
}

static void menu_set_open(MenuState *st, int open, int emit)
{
    const int want = (open != 0);
    if (st->list == NULL || want == st->open)
        return;
    st->open = want;
    (void)ql_ui_node_set_hidden(st->ui, st->list, !want);
    if (want) {
        st->active = (st->selected >= 0) ? st->selected : 0;
        if (st->active >= (int)st->count)
            st->active = 0;
        menu_mark(st, st->active);
        ql_ui_set_focus_node(st->ui, st->root);
    } else {
        menu_mark(st, st->selected);
    }
    if (emit) {
        int v = st->open;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void menu_pick(MenuState *st, int index)
{
    if (index < 0 || index >= (int)st->count)
        return;
    st->selected = index;
    menu_set_open(st, 0, 1);
    menu_mark(st, index);
    {
        int v = index;
        (void)ql_widget_emit(st->w, "select", &v);
    }
}

static void menu_button_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    MenuState *st = (MenuState *)user;
    menu_set_open(st, !st->open, 1);
}

static void menu_item_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(ui);
    MenuState *st = (MenuState *)user;
    for (uint16_t i = 0; i < st->count; i++)
        if (st->items[i] == node) {
            menu_pick(st, (int)i);
            return;
        }
}

static int menu_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                    void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    MenuState *st = (MenuState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;

    if (!st->open) {
        if (ev->key == QL_KEY_ENTER || ev->key == QL_KEY_SPACE) {
            menu_set_open(st, 1, 1);
            return 1;
        }
        return 0;
    }

    switch (ev->key) {
    case QL_KEY_ESCAPE:
        menu_set_open(st, 0, 1);
        return 1;
    case QL_KEY_UP:
        st->active = (st->active <= 0) ? (int)st->count - 1 : st->active - 1;
        menu_mark(st, st->active);
        return 1;
    case QL_KEY_DOWN:
        st->active = (st->active + 1) % (int)st->count;
        menu_mark(st, st->active);
        return 1;
    case QL_KEY_ENTER:
    case QL_KEY_SPACE:
        menu_pick(st, st->active);
        return 1;
    default:
        return 0;
    }
}

static void *menu_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    MenuState *st = (MenuState *)ql_mem_calloc(1, sizeof(MenuState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->selected = -1;
    st->active = -1;

    st->button = ql_kit_find_desc(ui, node, QL_KIT_MENU_BUTTON);
    st->list = ql_kit_find_desc(ui, node, QL_KIT_MENU_LIST);
    ql_kit_collect_desc(ui, node, QL_KIT_MENU_ITEM, st->items, &st->count,
                        QL_KIT_MENU_ITEMS);
    if (st->button == NULL || st->list == NULL || st->count == 0) {
        QL_LOGE("ql.menu: 需要 .%s / .%s / .%s", QL_KIT_MENU_BUTTON,
                QL_KIT_MENU_LIST, QL_KIT_MENU_ITEM);
        ql_mem_free(st);
        return NULL;
    }

    (void)ql_ui_node_set_hidden(ui, st->list, 1);
    (void)ql_ui_set_node_click_cb(ui, st->button, menu_button_click, st);
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->items[i], menu_item_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, menu_key, st);
    return st;
}

static void menu_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    MenuState *st = (MenuState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_click_cb(st->ui, st->button, NULL, NULL);
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->items[i], NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr menu_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                      const QLWidgetValue *value)
{
    QL_UNUSED(w);
    MenuState *st = (MenuState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "open") == 0) {
        menu_set_open(st, value->i, 1);
        return QL_OK;
    }
    if (strcmp(prop->name, "selected") == 0) {
        menu_pick(st, value->i);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr menu_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                      QLWidgetValue *out)
{
    QL_UNUSED(w);
    MenuState *st = (MenuState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "open") == 0) {
        out->i = st->open;
        return QL_OK;
    }
    if (strcmp(prop->name, "selected") == 0) {
        out->i = st->selected;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_menu = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_menu_manifest,
    .create = menu_create,
    .destroy = menu_destroy,
    .set_prop = menu_set,
    .get_prop = menu_get,
};

/* ================================ Slider ================================ */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *fill;       /* <progress> */
    int         value;
    int         min;
    int         max;
} SliderState;

static void slider_apply(SliderState *st)
{
    if (st->fill != NULL) {
        const int64_t range = (int64_t)st->max - st->min;
        const int64_t offset = (int64_t)st->value - st->min;
        int permille = 0;
        if (range > 0 && offset > 0) {
            if (offset >= range)
                permille = 1000;
            else
                permille = (int)((offset * 1000 + range / 2) / range);
        }
        (void)ql_ui_progress_set(st->ui, st->fill, permille, 1000);
    }
}

static void slider_set_value(SliderState *st, int value)
{
    if (value < st->min)
        value = st->min;
    if (value > st->max)
        value = st->max;
    if (value == st->value)
        return;
    st->value = value;
    slider_apply(st);
    {
        int v = st->value;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void slider_step(SliderState *st, int delta)
{
    int64_t next = (int64_t)st->value + delta;
    if (next < st->min)
        next = st->min;
    if (next > st->max)
        next = st->max;
    slider_set_value(st, (int)next);
}

static int slider_value_at(SliderState *st, ql_coord_t x)
{
    const QLRect r = ql_ui_node_rect(st->root);
    if (r.w <= 0)
        return st->value;
    const int64_t px = (int64_t)x - r.x;
    if (px <= 0)
        return st->min;
    if (px >= r.w)
        return st->max;

    const int64_t range = (int64_t)st->max - st->min;
    const int64_t offset = (px * range + r.w / 2) / r.w;
    return (int)((int64_t)st->min + offset);
}

static void slider_pointer(QLUIRoot *ui, QLUINodeRT *node, int phase,
                           ql_coord_t x, ql_coord_t y, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    QL_UNUSED(y);
    SliderState *st = (SliderState *)user;
    if (phase == QL_UI_POINTER_CANCEL)
        return;
    slider_set_value(st, slider_value_at(st, x));
}

static int slider_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                      void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    SliderState *st = (SliderState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    switch (ev->key) {
    case QL_KEY_LEFT:
    case QL_KEY_DOWN:
        slider_step(st, -1);
        return 1;
    case QL_KEY_RIGHT:
    case QL_KEY_UP:
        slider_step(st, 1);
        return 1;
    case QL_KEY_HOME:
        slider_set_value(st, st->min);
        return 1;
    case QL_KEY_END:
        slider_set_value(st, st->max);
        return 1;
    default:
        return 0;
    }
}

static void *slider_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    SliderState *st = (SliderState *)ql_mem_calloc(1, sizeof(SliderState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->min = 0;
    st->max = 100;

    st->fill = (ql_ui_node_tag(node) == QL_UI_TAG_PROGRESS)
                   ? node
                   : ql_kit_find_tag(node, QL_UI_TAG_PROGRESS);
    if (st->fill == NULL) {
        QL_LOGE("ql.slider: 需要 <progress class=%s>", QL_KIT_SLIDER_FILL);
        ql_mem_free(st);
        return NULL;
    }

    /* 模板里的 <progress value> 作为初始值 */
    {
        const int perm = ql_ui_progress_permille(ui, st->fill);
        if (perm > 0)
            st->value = st->min + perm * (st->max - st->min) / 1000;
    }

    (void)ql_ui_set_node_pointer_cb(ui, node, slider_pointer, st);
    (void)ql_ui_set_node_key_cb(ui, node, slider_key, st);
    slider_apply(st);
    return st;
}

static void slider_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    SliderState *st = (SliderState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_pointer_cb(st->ui, st->root, NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr slider_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                        const QLWidgetValue *value)
{
    QL_UNUSED(w);
    SliderState *st = (SliderState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "value") == 0) {
        slider_set_value(st, value->i);
        return QL_OK;
    }
    if (strcmp(prop->name, "min") == 0) {
        st->min = value->i;
        if (st->max < st->min)
            st->max = st->min;
        slider_set_value(st, st->value);
        return QL_OK;
    }
    if (strcmp(prop->name, "max") == 0) {
        st->max = value->i;
        if (st->max < st->min)
            st->min = st->max;
        slider_set_value(st, st->value);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr slider_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                        QLWidgetValue *out)
{
    QL_UNUSED(w);
    SliderState *st = (SliderState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "value") == 0) {
        out->i = st->value;
        return QL_OK;
    }
    if (strcmp(prop->name, "min") == 0) {
        out->i = st->min;
        return QL_OK;
    }
    if (strcmp(prop->name, "max") == 0) {
        out->i = st->max;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_slider = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_slider_manifest,
    .create = slider_create,
    .destroy = slider_destroy,
    .set_prop = slider_set,
    .get_prop = slider_get,
};

/* ------------------------------ 注册入口 ------------------------------ */

QLErr ql_kit_data_register(void)
{
    QLErr rc = ql_kit_table_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_menu_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_slider_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    return QL_OK;
}

#else /* !QL_FEAT_UI_WIDGET */

QLErr ql_kit_data_register(void)
{
    return QL_ERR_UNSUPPORTED;
}

#endif /* QL_FEAT_UI_WIDGET */
