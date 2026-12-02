/**
 * @file    ql_kit_internal.h
 * @brief   Kit 内部共用的小工具（不对外安装）。
 *
 * 只依赖公开 API：ql_ui_node_* 遍历 + class 查询。
 */
#ifndef QLGL_KIT_INTERNAL_H
#define QLGL_KIT_INTERNAL_H

#include <qlgl/qlgl.h>

/* 向上找第一个带某个 class 的祖先（不含自己） */
static inline QLUINodeRT *ql_kit_find_ancestor_class(QLUIRoot *ui, QLUINodeRT *n,
                                                     const char *cls)
{
    for (QLUINodeRT *p = ql_ui_node_parent(n); p != NULL;
         p = ql_ui_node_parent(p))
        if (ql_ui_node_has_class(ui, p, cls))
            return p;
    return NULL;
}

/* 深度优先收集所有带某个 class 的节点（不含 n 自己） */
static inline void ql_kit_collect_desc(QLUIRoot *ui, QLUINodeRT *n,
                                       const char *cls, QLUINodeRT **out,
                                       uint16_t *count, uint16_t max)
{
    for (QLUINodeRT *c = ql_ui_node_first_child(n); c != NULL;
         c = ql_ui_node_next_sibling(c)) {
        if (*count < max && ql_ui_node_has_class(ui, c, cls))
            out[(*count)++] = c;
        ql_kit_collect_desc(ui, c, cls, out, count, max);
    }
}

/* 深度优先找第一个带某个 class 的后代；没有返回 NULL */
static inline QLUINodeRT *ql_kit_find_desc(QLUIRoot *ui, QLUINodeRT *n,
                                           const char *cls)
{
    for (QLUINodeRT *c = ql_ui_node_first_child(n); c != NULL;
         c = ql_ui_node_next_sibling(c)) {
        if (ql_ui_node_has_class(ui, c, cls))
            return c;
        QLUINodeRT *r = ql_kit_find_desc(ui, c, cls);
        if (r != NULL)
            return r;
    }
    return NULL;
}

/* 深度优先收集所有指定标签的后代（用于 <details>） */
static inline void ql_kit_collect_tag(QLUINodeRT *n, uint16_t tag,
                                      QLUINodeRT **out, uint16_t *count,
                                      uint16_t max)
{
    for (QLUINodeRT *c = ql_ui_node_first_child(n); c != NULL;
         c = ql_ui_node_next_sibling(c)) {
        if (*count < max && ql_ui_node_tag(c) == tag)
            out[(*count)++] = c;
        ql_kit_collect_tag(c, tag, out, count, max);
    }
}

/* 深度优先找第一个指定标签的后代（用于 <input>/<textarea>/<select>） */
static inline QLUINodeRT *ql_kit_find_tag(QLUINodeRT *n, uint16_t tag)
{
    for (QLUINodeRT *c = ql_ui_node_first_child(n); c != NULL;
         c = ql_ui_node_next_sibling(c)) {
        if (ql_ui_node_tag(c) == tag)
            return c;
        QLUINodeRT *r = ql_kit_find_tag(c, tag);
        if (r != NULL)
            return r;
    }
    return NULL;
}

/* 可复用的行为回调（同一套实现给不同 host_class 的包用） */
void *ql_kit_button_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node);
void  ql_kit_button_destroy(QLWidget *w, void *state);
QLErr ql_kit_button_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                        const QLWidgetValue *value);
QLErr ql_kit_button_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                        QLWidgetValue *out);

void *ql_kit_input_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node);
void  ql_kit_input_destroy(QLWidget *w, void *state);
QLErr ql_kit_input_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                       const QLWidgetValue *value);
QLErr ql_kit_input_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                       QLWidgetValue *out);

#endif /* QLGL_KIT_INTERNAL_H */
