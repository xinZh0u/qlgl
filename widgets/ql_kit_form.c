/**
 * @file    ql_kit_form.c
 * @brief   官方 Kit 的表单三件套：Input / Select / FormField。
 *
 * 和 Button/Switch/Tabs 一样，只导出 `QLWidgetBehavior`，没有专用 API。
 *
 * 模板约定：
 *
 *   Input:
 *     <div class="ql-input"><input class="ql-input-control" type="text"></div>
 *     （根节点本身是 <input>/<textarea> 也可以）
 *
 *   Select:
 *     <div class="ql-select"><select class="ql-select-control">…</select></div>
 *     （根节点本身是 <select> 也可以）
 *
 *   FormField:
 *     <div class="ql-form-field">
 *       <div class="ql-form-label">昵称</div>
 *       …任意控件…
 *       <div class="ql-form-help">帮助文字</div>
 *       <div class="ql-form-error"></div>
 *     </div>
 */
#include <qlgl/qlgl.h>
#include "ql_kit.h"

#include "formfield_manifest.h"
#include "input_manifest.h"
#include "select_manifest.h"
#include "ql_kit_internal.h"

#include <string.h>

#if QL_FEAT_UI_WIDGET

/* ================================= Input ================================= */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *control;    /* 真正的 <input>/<textarea> */
    int         disabled;
} InputState;

static void input_changed(QLUIRoot *ui, QLUINodeRT *node, const char *value,
                          void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    InputState *st = (InputState *)user;
    /* value 只在回调期间有效，和 QLWidget 的文本约定一致 */
    (void)ql_widget_emit(st->w, "change", (void *)value);
}

void *ql_kit_input_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    InputState *st = (InputState *)ql_mem_calloc(1, sizeof(InputState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;

    const uint16_t tag = ql_ui_node_tag(node);
    if (tag == QL_UI_TAG_INPUT || tag == QL_UI_TAG_TEXTAREA)
        st->control = node;
    else
        st->control = ql_kit_find_tag(node, QL_UI_TAG_INPUT);
    if (st->control == NULL)
        st->control = ql_kit_find_tag(node, QL_UI_TAG_TEXTAREA);
    if (st->control == NULL) {
        QL_LOGE("ql.input: 模板里没有 <input>/<textarea>（class %s）",
                QL_KIT_INPUT_CLASS);
        ql_mem_free(st);
        return NULL;
    }

    (void)ql_ui_set_node_value_cb(ui, st->control, input_changed, st);
    return st;
}

void ql_kit_input_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    InputState *st = (InputState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_value_cb(st->ui, st->control, NULL, NULL);
    ql_mem_free(st);
}

QLErr ql_kit_input_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                       const QLWidgetValue *value)
{
    QL_UNUSED(w);
    InputState *st = (InputState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "value") == 0)
        return ql_ui_input_set_value(st->ui, st->control, value->text);
    if (strcmp(prop->name, "disabled") == 0) {
        st->disabled = (value->i != 0);
        (void)ql_ui_node_set_state(st->ui, st->root, QL_UI_STATE_DISABLED,
                                   st->disabled);
        if (st->control != st->root)
            (void)ql_ui_node_set_state(st->ui, st->control,
                                       QL_UI_STATE_DISABLED, st->disabled);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

QLErr ql_kit_input_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                       QLWidgetValue *out)
{
    QL_UNUSED(w);
    InputState *st = (InputState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "value") == 0) {
        const char *v = ql_ui_input_value(st->ui, st->control);
        out->text = (v != NULL) ? v : "";
        return QL_OK;
    }
    if (strcmp(prop->name, "disabled") == 0) {
        out->i = st->disabled;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_input = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_input_manifest,
    .create = ql_kit_input_create,
    .destroy = ql_kit_input_destroy,
    .set_prop = ql_kit_input_set,
    .get_prop = ql_kit_input_get,
};

/* ================================ Select ================================ */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *control;    /* 真正的 <select> */
    int         disabled;
} SelectState;

static void select_changed(QLUIRoot *ui, QLUINodeRT *node, const char *value,
                           void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    SelectState *st = (SelectState *)user;
    (void)ql_widget_emit(st->w, "change", (void *)value);
}

static void *select_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    SelectState *st = (SelectState *)ql_mem_calloc(1, sizeof(SelectState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;

    st->control = (ql_ui_node_tag(node) == QL_UI_TAG_SELECT)
                      ? node
                      : ql_kit_find_tag(node, QL_UI_TAG_SELECT);
    if (st->control == NULL) {
        QL_LOGE("ql.select: 模板里没有 <select>（class %s）",
                QL_KIT_SELECT_CLASS);
        ql_mem_free(st);
        return NULL;
    }

    (void)ql_ui_set_node_value_cb(ui, st->control, select_changed, st);
    return st;
}

static void select_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    SelectState *st = (SelectState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_value_cb(st->ui, st->control, NULL, NULL);
    ql_mem_free(st);
}

static QLErr select_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                        const QLWidgetValue *value)
{
    QL_UNUSED(w);
    SelectState *st = (SelectState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "selected") == 0)
        return ql_ui_select_set_index(st->ui, st->control, value->i);
    if (strcmp(prop->name, "disabled") == 0) {
        st->disabled = (value->i != 0);
        (void)ql_ui_node_set_state(st->ui, st->root, QL_UI_STATE_DISABLED,
                                   st->disabled);
        if (st->control != st->root)
            (void)ql_ui_node_set_state(st->ui, st->control,
                                       QL_UI_STATE_DISABLED, st->disabled);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr select_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                        QLWidgetValue *out)
{
    QL_UNUSED(w);
    SelectState *st = (SelectState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "selected") == 0) {
        out->i = ql_ui_select_index(st->ui, st->control);
        return QL_OK;
    }
    if (strcmp(prop->name, "disabled") == 0) {
        out->i = st->disabled;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_select = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_select_manifest,
    .create = select_create,
    .destroy = select_destroy,
    .set_prop = select_set,
    .get_prop = select_get,
};

/* =============================== FormField =============================== */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *label;
    QLUINodeRT *help;
    QLUINodeRT *error;
} FormFieldState;

static void *formfield_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    FormFieldState *st = (FormFieldState *)ql_mem_calloc(
        1, sizeof(FormFieldState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->label = ql_kit_find_desc(ui, node, QL_KIT_FORM_LABEL);
    st->help = ql_kit_find_desc(ui, node, QL_KIT_FORM_HELP);
    st->error = ql_kit_find_desc(ui, node, QL_KIT_FORM_ERROR);

    /* 初始没有错误：错误行先收起来 */
    if (st->error != NULL)
        (void)ql_ui_node_set_hidden(ui, st->error, 1);
    return st;
}

static void formfield_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    ql_mem_free(state);
}

static QLErr set_field_text(QLUIRoot *ui, QLUINodeRT *node, const char *text,
                            int hide_when_empty)
{
    if (node == NULL)
        return QL_OK;
    const char *v = (text != NULL) ? text : "";
    QLErr rc = ql_ui_set_text_copy(ui, node, v);
    if (rc != QL_OK)
        return rc;
    if (hide_when_empty)
        (void)ql_ui_node_set_hidden(ui, node, v[0] == '\0');
    return QL_OK;
}

static QLErr formfield_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                           const QLWidgetValue *value)
{
    QL_UNUSED(w);
    FormFieldState *st = (FormFieldState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "label") == 0)
        return set_field_text(st->ui, st->label, value->text, 1);
    if (strcmp(prop->name, "help") == 0)
        return set_field_text(st->ui, st->help, value->text, 1);
    if (strcmp(prop->name, "error") == 0)
        return set_field_text(st->ui, st->error, value->text, 1);
    return QL_ERR_UNSUPPORTED;
}

static QLErr formfield_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                           QLWidgetValue *out)
{
    QL_UNUSED(w);
    FormFieldState *st = (FormFieldState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    QLUINodeRT *n = NULL;
    if (strcmp(prop->name, "label") == 0)
        n = st->label;
    else if (strcmp(prop->name, "help") == 0)
        n = st->help;
    else if (strcmp(prop->name, "error") == 0)
        n = st->error;
    else
        return QL_ERR_UNSUPPORTED;

    const char *v = (n != NULL) ? ql_ui_node_text(n) : NULL;
    out->text = (v != NULL) ? v : "";
    return QL_OK;
}

const QLWidgetBehavior ql_kit_formfield = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_formfield_manifest,
    .create = formfield_create,
    .destroy = formfield_destroy,
    .set_prop = formfield_set,
    .get_prop = formfield_get,
};

/* ------------------------------ 注册入口 ------------------------------ */

QLErr ql_kit_form_register(void)
{
    QLErr rc = ql_kit_input_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_select_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_formfield_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    return QL_OK;
}

#else /* !QL_FEAT_UI_WIDGET */

QLErr ql_kit_form_register(void)
{
    return QL_ERR_UNSUPPORTED;
}

#endif /* QL_FEAT_UI_WIDGET */
