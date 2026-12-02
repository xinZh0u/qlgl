/**
 * @file    ql_kit_overlay.c
 * @brief   官方 Kit 的浮层：Dialog / Toast。
 *
 * Dialog 直接用 core 的 `<dialog>`：Esc / 点遮罩关闭也走同一条状态，
 * 行为模块通过 `ql_ui_set_node_dialog_cb()` 得到准确的开/关事件。
 *
 * Toast 是普通节点 + `set_hidden()`；没有运行期建删，也没有内部计时器：
 * 显示多久由应用决定（示例在保存时 show，点一下或下次保存时 hide）。
 *
 * 模板约定：
 *
 *   <dialog id="dlg" class="ql-dialog">
 *     <div class="ql-dialog-title">标题</div>
 *     …正文与按钮…
 *   </dialog>
 *
 *   <div id="toast" class="ql-toast">
 *     <div class="ql-toast-text">已保存</div>
 *   </div>
 */
#include <qlgl/qlgl.h>
#include "ql_kit.h"

#include "dialog_manifest.h"
#include "toast_manifest.h"
#include "ql_kit_internal.h"

#include <string.h>

#if QL_FEAT_UI_WIDGET

/* ================================ Dialog ================================ */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *dialog;
    QLUINodeRT *title;
} DialogState;

static void dialog_changed(QLUIRoot *ui, QLUINodeRT *node, int open, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    DialogState *st = (DialogState *)user;
    int value = (open != 0);
    (void)ql_widget_emit(st->w, "change", &value);
}

static void *dialog_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    DialogState *st = (DialogState *)ql_mem_calloc(1, sizeof(DialogState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->dialog = (ql_ui_node_tag(node) == QL_UI_TAG_DIALOG)
                     ? node
                     : ql_kit_find_tag(node, QL_UI_TAG_DIALOG);
    if (st->dialog == NULL) {
        QL_LOGE("ql.dialog: 模板里没有 <dialog>（class %s）",
                QL_KIT_DIALOG_CLASS);
        ql_mem_free(st);
        return NULL;
    }
    st->title = ql_kit_find_desc(ui, node, QL_KIT_DIALOG_TITLE);
    (void)ql_ui_set_node_dialog_cb(ui, st->dialog, dialog_changed, st);
    return st;
}

static void dialog_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    DialogState *st = (DialogState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_dialog_cb(st->ui, st->dialog, NULL, NULL);
    ql_mem_free(st);
}

static QLErr dialog_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                        const QLWidgetValue *value)
{
    QL_UNUSED(w);
    DialogState *st = (DialogState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "open") == 0)
        return ql_ui_dialog_set_open(st->ui, st->dialog, value->i);
    if (strcmp(prop->name, "title") == 0) {
        if (st->title == NULL)
            return QL_ERR_UNSUPPORTED;
        return ql_ui_set_text_copy(st->ui, st->title, value->text);
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr dialog_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                        QLWidgetValue *out)
{
    QL_UNUSED(w);
    DialogState *st = (DialogState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "open") == 0) {
        out->i = ql_ui_dialog_open(st->ui, st->dialog);
        return QL_OK;
    }
    if (strcmp(prop->name, "title") == 0) {
        const char *v = (st->title != NULL) ? ql_ui_node_text(st->title) : NULL;
        out->text = (v != NULL) ? v : "";
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_dialog = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_dialog_manifest,
    .create = dialog_create,
    .destroy = dialog_destroy,
    .set_prop = dialog_set,
    .get_prop = dialog_get,
};

/* ================================= Toast ================================ */

typedef struct {
    QLWidget   *w;
    QLUIRoot   *ui;
    QLUINodeRT *root;
    QLUINodeRT *text;
    int         open;
} ToastState;

static void toast_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    QL_UNUSED(ui);
    QL_UNUSED(node);
    ToastState *st = (ToastState *)user;
    (void)ql_widget_emit(st->w, "dismiss", NULL);
}

static void *toast_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    ToastState *st = (ToastState *)ql_mem_calloc(1, sizeof(ToastState));
    if (st == NULL)
        return NULL;
    st->w = w;
    st->ui = ui;
    st->root = node;
    st->text = ql_kit_find_desc(ui, node, QL_KIT_TOAST_TEXT);
    if (st->text == NULL && ql_ui_node_first_child(node) == NULL)
        st->text = node;

    /* 默认收起；点一下发 dismiss，显示多久交给应用 */
    (void)ql_ui_node_set_hidden(ui, node, 1);
    (void)ql_ui_set_node_click_cb(ui, node, toast_click, st);
    return st;
}

static void toast_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    ToastState *st = (ToastState *)state;
    if (st == NULL)
        return;
    (void)ql_ui_set_node_click_cb(st->ui, st->root, NULL, NULL);
    ql_mem_free(st);
}

static QLErr toast_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                       const QLWidgetValue *value)
{
    QL_UNUSED(w);
    ToastState *st = (ToastState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "text") == 0) {
        if (st->text == NULL)
            return QL_ERR_UNSUPPORTED;
        return ql_ui_set_text_copy(st->ui, st->text, value->text);
    }
    if (strcmp(prop->name, "open") == 0) {
        const int on = (value->i != 0);
        QLErr rc = ql_ui_node_set_hidden(st->ui, st->root, !on);
        if (rc == QL_OK) {
            st->open = on;
            /* 有 @keyframes 就重播一次进场（没有则忽略） */
            if (on)
                (void)ql_ui_anim_restart(st->ui, st->root);
        }
        return rc;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr toast_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                       QLWidgetValue *out)
{
    QL_UNUSED(w);
    ToastState *st = (ToastState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "text") == 0) {
        const char *v = (st->text != NULL) ? ql_ui_node_text(st->text) : NULL;
        out->text = (v != NULL) ? v : "";
        return QL_OK;
    }
    if (strcmp(prop->name, "open") == 0) {
        out->i = st->open;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

const QLWidgetBehavior ql_kit_toast = {
    .abi = QL_WIDGET_ABI,
    .manifest = &ql_kit_toast_manifest,
    .create = toast_create,
    .destroy = toast_destroy,
    .set_prop = toast_set,
    .get_prop = toast_get,
};

/* ------------------------------ 注册入口 ------------------------------ */

QLErr ql_kit_overlay_register(void)
{
    QLErr rc = ql_kit_dialog_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    rc = ql_kit_toast_register();
    if (rc != QL_OK && rc != QL_ERR_EXISTS)
        return rc;
    return QL_OK;
}

#else /* !QL_FEAT_UI_WIDGET */

QLErr ql_kit_overlay_register(void)
{
    return QL_ERR_UNSUPPORTED;
}

#endif /* QL_FEAT_UI_WIDGET */
