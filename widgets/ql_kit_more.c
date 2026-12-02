/**
 * @file    ql_kit_more.c
 * @brief   官方 Kit 的补全控件：Accordion / Stepper / Pagination。
 *
 * 三个都不需要运行期建树：
 *
 *   Accordion  用 core 的 <details>；展开/收起通知由
 *              `ql_ui_set_node_details_cb()` 提供（用户点 summary 也会回调）。
 *   Stepper    两个按钮 + 一个文本，值由 Widget 自己 clamp。
 *   Pagination 页面按钮在模板里预先写好（最多 12 个），Widget 负责选中态。
 *
 * 模板约定：
 *
 *   <div id="acc" class="ql-accordion">
 *     <details class="ql-accordion-item"><summary>标题</summary>…</details>
 *   </div>
 *
 *   <div id="stepper" class="ql-stepper">
 *     <div class="ql-stepper-dec">−</div>
 *     <div class="ql-stepper-value">1</div>
 *     <div class="ql-stepper-inc">+</div>
 *   </div>
 *
 *   <div id="pager" class="ql-pagination">
 *     <div class="ql-page-prev">‹</div>
 *     <div class="ql-page"></div> … × N
 *     <div class="ql-page-next">›</div>
 *   </div>
 */
#include <qlgl/qlgl.h>
#include "ql_kit.h"

#include "accordion_manifest.h"
#include "pagination_manifest.h"
#include "stepper_manifest.h"
#include "ql_kit_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#if QL_FEAT_UI_WIDGET

/* =============================== Accordion ============================== */

#define QL_KIT_ACC_MAX 8

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *heads[QL_KIT_ACC_MAX];
    QLUINodeRT *bodies[QL_KIT_ACC_MAX];
    uint16_t    count;
    int         open;       /* 展开项下标；-1 = 全收起 */
} AccordionState;

static void acc_apply(AccordionState *st)
{
    for (uint16_t i = 0; i < st->count; i++) {
        (void)ql_ui_node_set_state(st->ui, st->heads[i], QL_UI_STATE_CHECKED,
                                   (int)i == st->open);
        (void)ql_ui_node_set_hidden(st->ui, st->bodies[i],
                                    (int)i != st->open);
    }
}

static void acc_select(AccordionState *st, int index, int emit)
{
    if (st->count == 0)
        return;
    if (index < -1)
        index = -1;
    if (index >= (int)st->count)
        index = (int)st->count - 1;
    if (index == st->open)
        return;

    st->open = index;
    acc_apply(st);
    if (emit) {
        int value = st->open;
        (void)ql_widget_emit(st->w, "change", &value);
    }
}

static void acc_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    AccordionState *st = (AccordionState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->count; i++) {
        if (st->heads[i] != node)
            continue;
        acc_select(st, ((int)i == st->open) ? -1 : (int)i, 1);
        return;
    }
}

static int acc_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                   void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    AccordionState *st = (AccordionState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN || st->count == 0)
        return 0;
    switch (ev->key) {
    case QL_KEY_UP:
    case QL_KEY_LEFT:
        acc_select(st, st->open - 1, 1);
        return 1;
    case QL_KEY_DOWN:
    case QL_KEY_RIGHT:
        acc_select(st, st->open + 1, 1);
        return 1;
    case QL_KEY_HOME:
        acc_select(st, 0, 1);
        return 1;
    case QL_KEY_END:
        acc_select(st, (int)st->count - 1, 1);
        return 1;
    default:
        return 0;
    }
}

static void *accordion_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    AccordionState *st = (AccordionState *)ql_mem_calloc(
        1, sizeof(AccordionState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;

    uint16_t heads = 0;
    uint16_t bodies = 0;
    ql_kit_collect_desc(ui, node, QL_KIT_ACCORDION_HEAD, st->heads, &heads,
                        QL_KIT_ACC_MAX);
    ql_kit_collect_desc(ui, node, QL_KIT_ACCORDION_BODY, st->bodies, &bodies,
                        QL_KIT_ACC_MAX);
    st->count = (heads < bodies) ? heads : bodies;
    if (st->count == 0) {
        QL_LOGE("ql.accordion: 需要成对的 .%s / .%s",
                QL_KIT_ACCORDION_HEAD, QL_KIT_ACCORDION_BODY);
        ql_mem_free(st);
        return NULL;
    }

    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->heads[i], acc_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, acc_key, st);

    st->open = 0;
    acc_apply(st);
    return st;
}

static void accordion_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    AccordionState *st = (AccordionState *)state;
    if (st == NULL)
        return;
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->heads[i], NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr accordion_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                           const QLWidgetValue *value)
{
    QL_UNUSED(w);
    AccordionState *st = (AccordionState *)state;
    if (st == NULL || strcmp(prop->name, "open") != 0)
        return QL_ERR_UNSUPPORTED;
    acc_select(st, value->i, 1);
    return QL_OK;
}

static QLErr accordion_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                           QLWidgetValue *out)
{
    QL_UNUSED(w);
    AccordionState *st = (AccordionState *)state;
    if (st == NULL || strcmp(prop->name, "open") != 0)
        return QL_ERR_UNSUPPORTED;
    out->i = st->open;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_accordion = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_accordion_manifest,
    .create = accordion_create,
    .destroy = accordion_destroy,
    .set_prop = accordion_set,
    .get_prop = accordion_get,
};

/* ================================ Stepper =============================== */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *dec;
    QLUINodeRT *inc;
    QLUINodeRT *value_node;
    int         value;
    int         min;
    int         max;
} StepperState;

static void stepper_sync(StepperState *st)
{
    if (st->value_node == NULL)
        return;
    char buf[24];
    snprintf(buf, sizeof(buf), "%d", st->value);
    (void)ql_ui_set_text_copy(st->ui, st->value_node, buf);
}

static void stepper_set_value(StepperState *st, int value)
{
    if (value < st->min)
        value = st->min;
    if (value > st->max)
        value = st->max;
    if (value == st->value)
        return;
    st->value = value;
    stepper_sync(st);
    {
        int v = st->value;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void stepper_step(StepperState *st, int delta)
{
    int64_t next = (int64_t)st->value + delta;
    if (next < st->min)
        next = st->min;
    if (next > st->max)
        next = st->max;
    stepper_set_value(st, (int)next);
}

static void stepper_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    StepperState *st = (StepperState *)user;
    ql_ui_set_focus_node(ui, st->root);
    stepper_step(st, (node == st->dec) ? -1 : 1);
}

static int stepper_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                       void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    StepperState *st = (StepperState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    switch (ev->key) {
    case QL_KEY_LEFT:
    case QL_KEY_DOWN:
        stepper_step(st, -1);
        return 1;
    case QL_KEY_RIGHT:
    case QL_KEY_UP:
        stepper_step(st, 1);
        return 1;
    case QL_KEY_HOME:
        stepper_set_value(st, st->min);
        return 1;
    case QL_KEY_END:
        stepper_set_value(st, st->max);
        return 1;
    default:
        return 0;
    }
}

static void *stepper_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    StepperState *st = (StepperState *)ql_mem_calloc(1, sizeof(StepperState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->min = 0;
    st->max = 99;

    st->dec = ql_kit_find_desc(ui, node, QL_KIT_STEPPER_DEC);
    st->inc = ql_kit_find_desc(ui, node, QL_KIT_STEPPER_INC);
    st->value_node = ql_kit_find_desc(ui, node, QL_KIT_STEPPER_VALUE);
    if (st->dec == NULL || st->inc == NULL) {
        QL_LOGE("ql.stepper: 缺少 %s / %s", QL_KIT_STEPPER_DEC,
                QL_KIT_STEPPER_INC);
        ql_mem_free(st);
        return NULL;
    }

    /* 模板里写了数字就用它当初始值（<div class=...>3</div>） */
    if (st->value_node != NULL) {
        const char *t = ql_ui_node_text(st->value_node);
        if (t != NULL && t[0] != '\0') {
            char *end = NULL;
            const long v = strtol(t, &end, 10);
            if (end != NULL && end != t) {
                if (v > INT_MAX)
                    st->value = INT_MAX;
                else if (v < INT_MIN)
                    st->value = INT_MIN;
                else
                    st->value = (int)v;
            }
        }
    }
    if (st->value < st->min)
        st->value = st->min;
    if (st->value > st->max)
        st->value = st->max;

    (void)ql_ui_set_node_click_cb(ui, st->dec, stepper_click, st);
    (void)ql_ui_set_node_click_cb(ui, st->inc, stepper_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, stepper_key, st);
    stepper_sync(st);
    return st;
}

static void stepper_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    StepperState *st = (StepperState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_click_cb(st->ui, st->dec, NULL, NULL);
    (void)ql_ui_set_node_click_cb(st->ui, st->inc, NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr stepper_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                         const QLWidgetValue *value)
{
    QL_UNUSED(w);
    StepperState *st = (StepperState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "value") == 0) {
        stepper_set_value(st, value->i);
        return QL_OK;
    }
    if (strcmp(prop->name, "min") == 0) {
        st->min = value->i;
        if (st->max < st->min)
            st->max = st->min;
        stepper_set_value(st, st->value);
        return QL_OK;
    }
    if (strcmp(prop->name, "max") == 0) {
        st->max = value->i;
        if (st->max < st->min)
            st->min = st->max;
        stepper_set_value(st, st->value);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr stepper_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                         QLWidgetValue *out)
{
    QL_UNUSED(w);
    StepperState *st = (StepperState *)state;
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

const QLWidgetBehavior ql_kit_stepper = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_stepper_manifest,
    .create = stepper_create,
    .destroy = stepper_destroy,
    .set_prop = stepper_set,
    .get_prop = stepper_get,
};

/* ============================== Pagination ============================== */

#define QL_KIT_PAGE_MAX 12

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *pages[QL_KIT_PAGE_MAX];
    QLUINodeRT *prev;
    QLUINodeRT *next;
    uint16_t    count;
    int         page;
} PaginationState;

static void pagination_select(PaginationState *st, int page, int emit)
{
    if (st->count == 0)
        return;
    if (page < 0)
        page = 0;
    if (page >= (int)st->count)
        page = (int)st->count - 1;
    if (page == st->page)
        return;

    st->page = page;
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_node_set_state(st->ui, st->pages[i], QL_UI_STATE_CHECKED,
                                   (int)i == page);
    if (emit) {
        int v = st->page;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void pagination_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    PaginationState *st = (PaginationState *)user;
    ql_ui_set_focus_node(ui, st->root);
    if (node == st->prev) {
        pagination_select(st, st->page - 1, 1);
        return;
    }
    if (node == st->next) {
        pagination_select(st, st->page + 1, 1);
        return;
    }
    for (uint16_t i = 0; i < st->count; i++) {
        if (st->pages[i] == node) {
            pagination_select(st, (int)i, 1);
            return;
        }
    }
}

static int pagination_key(QLUIRoot *ui, QLUINodeRT *node,
                          const QLInputEvent *ev, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    PaginationState *st = (PaginationState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    switch (ev->key) {
    case QL_KEY_LEFT:
        pagination_select(st, st->page - 1, 1);
        return 1;
    case QL_KEY_RIGHT:
        pagination_select(st, st->page + 1, 1);
        return 1;
    case QL_KEY_HOME:
        pagination_select(st, 0, 1);
        return 1;
    case QL_KEY_END:
        pagination_select(st, (int)st->count - 1, 1);
        return 1;
    default:
        return 0;
    }
}

static void *pagination_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    PaginationState *st = (PaginationState *)ql_mem_calloc(
        1, sizeof(PaginationState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;

    ql_kit_collect_desc(ui, node, QL_KIT_PAGE_CLASS, st->pages, &st->count,
                        QL_KIT_PAGE_MAX);
    st->prev = ql_kit_find_desc(ui, node, QL_KIT_PAGE_PREV);
    st->next = ql_kit_find_desc(ui, node, QL_KIT_PAGE_NEXT);
    if (st->count == 0) {
        QL_LOGE("ql.pagination: 模板里没有 .%s", QL_KIT_PAGE_CLASS);
        ql_mem_free(st);
        return NULL;
    }

    char buf[8];
    for (uint16_t i = 0; i < st->count; i++) {
        snprintf(buf, sizeof(buf), "%u", (unsigned)(i + 1u));
        (void)ql_ui_set_text_copy(ui, st->pages[i], buf);
        (void)ql_ui_set_node_click_cb(ui, st->pages[i], pagination_click, st);
    }
    if (st->prev != NULL)
        (void)ql_ui_set_node_click_cb(ui, st->prev, pagination_click, st);
    if (st->next != NULL)
        (void)ql_ui_set_node_click_cb(ui, st->next, pagination_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, pagination_key, st);

    st->page = 0;
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_node_set_state(ui, st->pages[i], QL_UI_STATE_CHECKED, i == 0);
    return st;
}

static void pagination_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    PaginationState *st = (PaginationState *)state;
    if (st == NULL)
        return;
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->pages[i], NULL, NULL);
    if (st->prev != NULL)
        (void)ql_ui_set_node_click_cb(st->ui, st->prev, NULL, NULL);
    if (st->next != NULL)
        (void)ql_ui_set_node_click_cb(st->ui, st->next, NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr pagination_set(QLWidget *w, void *state,
                            const QLWidgetProp *prop,
                            const QLWidgetValue *value)
{
    QL_UNUSED(w);
    PaginationState *st = (PaginationState *)state;
    if (st == NULL || strcmp(prop->name, "page") != 0)
        return QL_ERR_UNSUPPORTED;
    pagination_select(st, value->i, 1);
    return QL_OK;
}

static QLErr pagination_get(QLWidget *w, void *state,
                            const QLWidgetProp *prop, QLWidgetValue *out)
{
    QL_UNUSED(w);
    PaginationState *st = (PaginationState *)state;
    if (st == NULL || strcmp(prop->name, "page") != 0)
        return QL_ERR_UNSUPPORTED;
    out->i = st->page;
    return QL_OK;
}

const QLWidgetBehavior ql_kit_pagination = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_pagination_manifest,
    .create = pagination_create,
    .destroy = pagination_destroy,
    .set_prop = pagination_set,
    .get_prop = pagination_get,
};

/* ------------------------------ 注册入口 ------------------------------ */

QLErr ql_kit_more_register(void)
{
    QLErr rc = ql_kit_accordion_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_stepper_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_pagination_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    return QL_OK;
}

#else /* !QL_FEAT_UI_WIDGET */

QLErr ql_kit_more_register(void)
{
    return QL_ERR_UNSUPPORTED;
}

#endif /* QL_FEAT_UI_WIDGET */
