/**
 * @file    rating.c
 * @brief   示例第三方 Widget：评分（★）——只依赖公开 C ABI + manifest。
 *
 * 这个文件不在 core 里，也不认识官方 Kit：构建期由
 * `ql_widget_package()` 读取 manifest.json 生成 manifest 表，
 * 这里只实现 QLWidgetBehavior 的行为部分。
 *
 * 模板约定：
 *
 *   <div id="rating" class="qlx-rating">
 *     <div class="qlx-rating-star">★</div> × N
 *   </div>
 */
#include <qlgl/qlgl.h>
#include "rating_manifest.h"

#include <string.h>

#define QLX_RATING_MAX 10

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *stars[QLX_RATING_MAX];
    uint16_t    count;
    int         value;
    int         max;
} RatingState;

static void rating_apply(RatingState *st)
{
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_node_set_state(st->ui, st->stars[i],
                                   QL_UI_STATE_CHECKED, (int)i < st->value);
}

static void rating_set_value(RatingState *st, int value)
{
    int max = st->max;
    if (max > (int)st->count)
        max = (int)st->count;
    if (value < 0)
        value = 0;
    if (value > max)
        value = max;
    if (value == st->value)
        return;
    st->value = value;
    rating_apply(st);
    {
        int v = st->value;
        (void)ql_widget_emit(st->w, "change", &v);
    }
}

static void rating_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    RatingState *st = (RatingState *)user;
    ql_ui_set_focus_node(ui, st->root);
    for (uint16_t i = 0; i < st->count; i++) {
        if (st->stars[i] == node) {
            rating_set_value(st, (int)i + 1);
            return;
        }
    }
}

static int rating_key(QLUIRoot *ui, QLUINodeRT *node, const QLInputEvent *ev,
                      void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    RatingState *st = (RatingState *)user;
    if (ev->type != QL_INPUT_KEY_DOWN)
        return 0;
    switch (ev->key) {
    case QL_KEY_LEFT:
    case QL_KEY_DOWN:
        rating_set_value(st, st->value - 1);
        return 1;
    case QL_KEY_RIGHT:
    case QL_KEY_UP:
        rating_set_value(st, st->value + 1);
        return 1;
    case QL_KEY_HOME:
        rating_set_value(st, 0);
        return 1;
    case QL_KEY_END:
        rating_set_value(st, st->max);
        return 1;
    default:
        return 0;
    }
}

static void *rating_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    RatingState *st = (RatingState *)ql_mem_calloc(1, sizeof(RatingState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;

    for (QLUINodeRT *c = ql_ui_node_first_child(node); c != NULL;
         c = ql_ui_node_next_sibling(c)) {
        if (st->count < QLX_RATING_MAX &&
            ql_ui_node_has_class(ui, c, "qlx-rating-star"))
            st->stars[st->count++] = c;
    }
    if (st->count == 0) {
        QL_LOGE("qlx.demo.rating: 模板里没有 .qlx-rating-star");
        ql_mem_free(st);
        return NULL;
    }
    st->max = (int)st->count;

    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(ui, st->stars[i], rating_click, st);
    (void)ql_ui_set_node_key_cb(ui, node, rating_key, st);
    rating_apply(st);
    return st;
}

static void rating_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    RatingState *st = (RatingState *)state;
    if (st == NULL)
        return;
    for (uint16_t i = 0; i < st->count; i++)
        (void)ql_ui_set_node_click_cb(st->ui, st->stars[i], NULL, NULL);
    (void)ql_ui_set_node_key_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr rating_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                        const QLWidgetValue *value)
{
    QL_UNUSED(w);
    RatingState *st = (RatingState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;
    if (strcmp(prop->name, "value") == 0) {
        rating_set_value(st, value->i);
        return QL_OK;
    }
    if (strcmp(prop->name, "max") == 0) {
        st->max = (value->i > 0) ? value->i : 1;
        rating_set_value(st, st->value);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr rating_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                        QLWidgetValue *out)
{
    QL_UNUSED(w);
    RatingState *st = (RatingState *)state;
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

const QLWidgetBehavior qlx_demo_rating_behavior = {
    .abi = QL_WIDGET_ABI,
    .manifest = &qlx_demo_rating_manifest,
    .create = rating_create,
    .destroy = rating_destroy,
    .set_prop = rating_set,
    .get_prop = rating_get,
};
