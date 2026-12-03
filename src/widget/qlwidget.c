/**
 * @file    qlwidget.c
 * @brief   Widget 统一运行时：注册、绑定、属性校验、事件分发、生命周期。
 *
 * 这一层刻意不认识任何具体控件：manifest 决定有哪些属性/事件，行为模块决定
 * 怎么实现。官方 Widget 和第三方 Widget 走的是同一段代码。
 *
 * 内存：所有分配都走 ql_mem_*；实例与监听器在销毁时全部回收，
 * 不拥有节点/文档（ql_ui_free 之后不能再碰 widget）。
 */
#include <qlgl/qlgl.h>

#include <string.h>

#if QL_FEAT_UI_WIDGET

#define QL_WIDGET_MAGIC       0x514C5747u   /* 'QLWG' */
#define QL_WIDGET_MAX_TYPES   64            /* 一次进程里最多注册多少个包 */
#define QL_WIDGET_MAX_LISTEN  16            /* 每个实例每个事件最多几个回调 */

typedef struct QLWidgetListener {
    struct QLWidgetListener *next;
    const char             *event;    /* 指向 manifest 里的静态字符串 */
    ql_widget_event_cb      cb;
    void                   *user;
} QLWidgetListener;

struct QLWidget {
    uint32_t                 magic;
    const QLWidgetBehavior  *behavior;
    QLUIRoot                *ui;
    QLUINodeRT              *node;
    void                    *state;      /* 行为模块的私有状态 */
    QLWidgetListener        *listeners;
    uint16_t                 listener_count;
    uint16_t                 reserved;
    struct QLWidget         *next;       /* 活动实例链表 */
};

static const QLWidgetBehavior *s_types[QL_WIDGET_MAX_TYPES];
static uint16_t                s_type_count;
static QLWidget               *s_live;
static uint16_t                s_live_count;

/* ------------------------------ 小工具 ------------------------------ */

static int widget_alive(const QLWidget *w)
{
    return w != NULL && w->magic == QL_WIDGET_MAGIC;
}

static const char *host_class(const QLWidgetManifest *m)
{
    return (m->host_class != NULL) ? m->host_class : m->implements;
}

static const QLWidgetProp *find_prop(const QLWidgetManifest *m, const char *name)
{
    if (m == NULL || name == NULL || m->props == NULL)
        return NULL;
    for (uint16_t i = 0; i < m->prop_count; i++) {
        if (m->props[i].name != NULL && strcmp(m->props[i].name, name) == 0)
            return &m->props[i];
    }
    return NULL;
}

static const QLWidgetEvent *find_event(const QLWidgetManifest *m, const char *name)
{
    if (m == NULL || name == NULL || m->events == NULL)
        return NULL;
    for (uint16_t i = 0; i < m->event_count; i++) {
        if (m->events[i].name != NULL && strcmp(m->events[i].name, name) == 0)
            return &m->events[i];
    }
    return NULL;
}

static QLWidget *find_by_node(QLUINodeRT *node)
{
    for (QLWidget *w = s_live; w != NULL; w = w->next)
        if (w->node == node)
            return w;
    return NULL;
}

static const QLWidgetBehavior *type_for_node(QLUIRoot *ui, QLUINodeRT *node)
{
    for (uint16_t i = 0; i < s_type_count; i++) {
        const char *cls = host_class(s_types[i]->manifest);
        if (cls != NULL && ql_ui_node_has_class(ui, node, cls))
            return s_types[i];
    }
    return NULL;
}

static int node_in_subtree(const QLUINodeRT *root, const QLUINodeRT *node)
{
    for (const QLUINodeRT *p = node; p != NULL; p = p->parent)
        if (p == root)
            return 1;
    return 0;
}

/* core 要 destroy 子树之前回调：先把绑在里面的 Widget 正常销毁 */
static void widget_node_destroyed(QLUIRoot *ui, QLUINodeRT *root)
{
    (void)ui;
    QLWidget *w = s_live;
    while (w != NULL) {
        QLWidget *next = w->next;
        if (node_in_subtree(root, w->node))
            ql_widget_destroy(w);
        w = next;
    }
}

static QLWidget *bind_behavior(QLUIRoot *ui, QLUINodeRT *node,
                               const QLWidgetBehavior *b)
{
    QLWidget *w = (QLWidget *)ql_mem_calloc(1, sizeof(QLWidget));
    if (w == NULL)
        return NULL;

    w->behavior = b;
    w->ui = ui;
    w->node = node;
    if (b->create != NULL)
        w->state = b->create(w, ui, node);

    w->magic = QL_WIDGET_MAGIC;
    w->next = s_live;
    s_live = w;
    s_live_count++;
    if (ui != NULL && ui->node_destroy_cb == NULL)
        ui->node_destroy_cb = widget_node_destroyed;
    return w;
}

/* ------------------------------ 注册 ------------------------------ */

QLErr ql_widget_register(const QLWidgetBehavior *behavior)
{
    if (behavior == NULL || behavior->manifest == NULL)
        return QL_ERR_INVAL;
    if (behavior->abi != QL_WIDGET_ABI)
        return QL_ERR_VER;

    const QLWidgetManifest *m = behavior->manifest;
    if (m->id == NULL || m->id[0] == '\0' ||
        m->implements == NULL || m->implements[0] == '\0')
        return QL_ERR_INVAL;
    if (m->api == NULL || strcmp(m->api, QL_WIDGET_ABI_STRING) != 0)
        return QL_ERR_VER;
    if (m->prop_count > 0 && m->props == NULL)
        return QL_ERR_INVAL;
    if (m->event_count > 0 && m->events == NULL)
        return QL_ERR_INVAL;
    if (m->slot_count > 0 && m->slots == NULL)
        return QL_ERR_INVAL;

    for (uint16_t i = 0; i < s_type_count; i++) {
        if (s_types[i] == behavior)
            return QL_OK;                       /* 幂等 */
        if (strcmp(s_types[i]->manifest->id, m->id) == 0)
            return QL_ERR_EXISTS;               /* id 冲突 */
    }
    if (s_type_count >= QL_WIDGET_MAX_TYPES)
        return QL_ERR_FULL;

    s_types[s_type_count++] = behavior;
    return QL_OK;
}

uint16_t ql_widget_type_count(void)
{
    return s_type_count;
}

void ql_widget_reset(void)
{
    while (s_live != NULL)
        ql_widget_destroy(s_live);
    memset(s_types, 0, sizeof(s_types));
    s_type_count = 0;
}

/* ------------------------------ 绑定 ------------------------------ */

QLWidget *ql_widget_bind(QLUIRoot *ui, const char *node_id)
{
    if (ui == NULL || node_id == NULL || s_type_count == 0)
        return NULL;

    QLUINodeRT *node = ql_ui_find_by_id(ui, node_id);
    if (node == NULL)
        return NULL;
    if (find_by_node(node) != NULL)
        return NULL;                 /* 一个节点只允许一个活动实例 */

    const QLWidgetBehavior *b = type_for_node(ui, node);
    if (b == NULL)
        return NULL;
    return bind_behavior(ui, node, b);
}

QLWidget *ql_widget_find(QLUIRoot *ui, const char *node_id)
{
    if (ui == NULL || node_id == NULL)
        return NULL;
    QLUINodeRT *node = ql_ui_find_by_id(ui, node_id);
    return (node != NULL) ? find_by_node(node) : NULL;
}

QLWidget *ql_widget_bind_capability(QLUIRoot *ui, const char *implements)
{
    if (ui == NULL || implements == NULL || s_type_count == 0)
        return NULL;

    for (uint16_t i = 0; i < s_type_count; i++) {
        const QLWidgetManifest *m = s_types[i]->manifest;
        if (m->implements == NULL || strcmp(m->implements, implements) != 0)
            continue;
        const char *cls = host_class(m);
        if (cls == NULL)
            continue;
        /* 同类节点可能有多个：跳过已经绑定过的，继续找下一个 */
        for (uint16_t nth = 0;; nth++) {
            QLUINodeRT *node = ql_ui_find_by_class(ui, cls, nth);
            if (node == NULL)
                break;
            if (find_by_node(node) == NULL)
                return bind_behavior(ui, node, s_types[i]);
        }
    }
    return NULL;
}

const QLWidgetManifest *ql_widget_manifest(const QLWidget *w)
{
    return widget_alive(w) ? w->behavior->manifest : NULL;
}

QLUIRoot *ql_widget_root(const QLWidget *w)
{
    return widget_alive(w) ? w->ui : NULL;
}

QLUINodeRT *ql_widget_node(const QLWidget *w)
{
    return widget_alive(w) ? w->node : NULL;
}

void *ql_widget_state(const QLWidget *w)
{
    return widget_alive(w) ? w->state : NULL;
}

int ql_widget_is_alive(const QLWidget *w)
{
    return widget_alive(w);
}

uint16_t ql_widget_live_count(void)
{
    return s_live_count;
}

/* ------------------------------ 属性 ------------------------------ */

static QLErr set_value(QLWidget *w, const char *name, QLWidgetValue *v)
{
    if (!widget_alive(w) || name == NULL)
        return QL_ERR_INVAL;

    const QLWidgetProp *p = find_prop(w->behavior->manifest, name);
    if (p == NULL || p->type != v->type)
        return QL_ERR_INVAL;
    if (w->behavior->set_prop == NULL)
        return QL_ERR_UNSUPPORTED;

    return w->behavior->set_prop(w, w->state, p, v);
}

QLErr ql_widget_set_int(QLWidget *w, const char *prop, int value)
{
    QLWidgetValue v;
    memset(&v, 0, sizeof(v));
    v.type = QL_WIDGET_PROP_INT;
    v.i = value;
    return set_value(w, prop, &v);
}

QLErr ql_widget_set_bool(QLWidget *w, const char *prop, int value)
{
    QLWidgetValue v;
    memset(&v, 0, sizeof(v));
    v.type = QL_WIDGET_PROP_BOOL;
    v.i = (value != 0) ? 1 : 0;
    return set_value(w, prop, &v);
}

QLErr ql_widget_set_text(QLWidget *w, const char *prop, const char *value)
{
    QLWidgetValue v;
    memset(&v, 0, sizeof(v));
    v.type = QL_WIDGET_PROP_TEXT;
    v.text = (value != NULL) ? value : "";
    return set_value(w, prop, &v);
}

static QLErr get_value(QLWidget *w, const char *name, QLWidgetPropType type,
                       QLWidgetValue *out)
{
    if (!widget_alive(w) || name == NULL || out == NULL)
        return QL_ERR_INVAL;

    const QLWidgetProp *p = find_prop(w->behavior->manifest, name);
    if (p == NULL || p->type != type)
        return QL_ERR_INVAL;
    if (w->behavior->get_prop == NULL)
        return QL_ERR_UNSUPPORTED;

    memset(out, 0, sizeof(*out));
    out->type = (uint8_t)type;
    return w->behavior->get_prop(w, w->state, p, out);
}

QLErr ql_widget_get_int(QLWidget *w, const char *prop, int *out)
{
    if (out == NULL)
        return QL_ERR_INVAL;
    QLWidgetValue v;
    QLErr rc = get_value(w, prop, QL_WIDGET_PROP_INT, &v);
    if (rc == QL_OK)
        *out = v.i;
    return rc;
}

QLErr ql_widget_get_bool(QLWidget *w, const char *prop, int *out)
{
    if (out == NULL)
        return QL_ERR_INVAL;
    QLWidgetValue v;
    QLErr rc = get_value(w, prop, QL_WIDGET_PROP_BOOL, &v);
    if (rc == QL_OK)
        *out = (v.i != 0) ? 1 : 0;
    return rc;
}

QLErr ql_widget_get_text(QLWidget *w, const char *prop, const char **out)
{
    if (out == NULL)
        return QL_ERR_INVAL;
    QLWidgetValue v;
    QLErr rc = get_value(w, prop, QL_WIDGET_PROP_TEXT, &v);
    if (rc == QL_OK)
        *out = v.text;
    return rc;
}

/* ------------------------------ 事件 ------------------------------ */

QLErr ql_widget_on(QLWidget *w, const char *event,
                   ql_widget_event_cb cb, void *user)
{
    if (!widget_alive(w) || event == NULL || cb == NULL)
        return QL_ERR_INVAL;
    if (find_event(w->behavior->manifest, event) == NULL)
        return QL_ERR_INVAL;
    if (w->listener_count >= QL_WIDGET_MAX_LISTEN)
        return QL_ERR_FULL;

    QLWidgetListener *l = (QLWidgetListener *)ql_mem_calloc(
        1, sizeof(QLWidgetListener));
    if (l == NULL)
        return QL_ERR_NOMEM;
    l->event = event;
    l->cb = cb;
    l->user = user;

    QLWidgetListener **tail = &w->listeners;
    while (*tail != NULL)
        tail = &(*tail)->next;
    *tail = l;
    w->listener_count++;
    return QL_OK;
}

QLErr ql_widget_emit(QLWidget *w, const char *event, void *data)
{
    if (!widget_alive(w) || event == NULL)
        return QL_ERR_INVAL;

    /*
     * 注意：回调里不要 ql_widget_destroy(w)。运行时不做迭代器快照，
     * 那样每次 emit 都要分配；这条限制和"回调里不要删父节点"一致。
     */
    for (QLWidgetListener *l = w->listeners; l != NULL; l = l->next) {
        if (strcmp(l->event, event) == 0)
            l->cb(w, event, data, l->user);
    }
    return QL_OK;
}

/* ------------------------------ 销毁 ------------------------------ */

void ql_widget_destroy(QLWidget *w)
{
    if (!widget_alive(w))
        return;

    if (w->behavior->destroy != NULL)
        w->behavior->destroy(w, w->state);

    QLWidgetListener *l = w->listeners;
    while (l != NULL) {
        QLWidgetListener *next = l->next;
        ql_mem_free(l);
        l = next;
    }

    for (QLWidget **pp = &s_live; *pp != NULL; pp = &(*pp)->next) {
        if (*pp == w) {
            *pp = w->next;
            break;
        }
    }
    if (s_live_count > 0)
        s_live_count--;

    w->magic = 0;
    ql_mem_free(w);
}

uint16_t ql_widget_count(void)
{
    return s_live_count;
}

#else /* !QL_FEAT_UI_WIDGET */

QLErr ql_widget_register(const QLWidgetBehavior *behavior)
{
    QL_UNUSED(behavior);
    return QL_ERR_UNSUPPORTED;
}

uint16_t ql_widget_type_count(void) { return 0; }
void     ql_widget_reset(void) {}
QLWidget *ql_widget_bind(QLUIRoot *ui, const char *node_id)
{
    QL_UNUSED(ui); QL_UNUSED(node_id);
    return NULL;
}
QLWidget *ql_widget_bind_capability(QLUIRoot *ui, const char *implements)
{
    QL_UNUSED(ui); QL_UNUSED(implements);
    return NULL;
}
const QLWidgetManifest *ql_widget_manifest(const QLWidget *w)
{
    QL_UNUSED(w); return NULL;
}
QLUIRoot   *ql_widget_root(const QLWidget *w) { QL_UNUSED(w); return NULL; }
QLUINodeRT *ql_widget_node(const QLWidget *w) { QL_UNUSED(w); return NULL; }

QLErr ql_widget_set_int(QLWidget *w, const char *prop, int value)
{
    QL_UNUSED(w); QL_UNUSED(prop); QL_UNUSED(value);
    return QL_ERR_UNSUPPORTED;
}
QLErr ql_widget_set_bool(QLWidget *w, const char *prop, int value)
{
    QL_UNUSED(w); QL_UNUSED(prop); QL_UNUSED(value);
    return QL_ERR_UNSUPPORTED;
}
QLErr ql_widget_set_text(QLWidget *w, const char *prop, const char *value)
{
    QL_UNUSED(w); QL_UNUSED(prop); QL_UNUSED(value);
    return QL_ERR_UNSUPPORTED;
}
QLErr ql_widget_get_int(QLWidget *w, const char *prop, int *out)
{
    QL_UNUSED(w); QL_UNUSED(prop); QL_UNUSED(out);
    return QL_ERR_UNSUPPORTED;
}
QLErr ql_widget_get_bool(QLWidget *w, const char *prop, int *out)
{
    QL_UNUSED(w); QL_UNUSED(prop); QL_UNUSED(out);
    return QL_ERR_UNSUPPORTED;
}
QLErr ql_widget_get_text(QLWidget *w, const char *prop, const char **out)
{
    QL_UNUSED(w); QL_UNUSED(prop); QL_UNUSED(out);
    return QL_ERR_UNSUPPORTED;
}
QLErr ql_widget_on(QLWidget *w, const char *event,
                   ql_widget_event_cb cb, void *user)
{
    QL_UNUSED(w); QL_UNUSED(event); QL_UNUSED(cb); QL_UNUSED(user);
    return QL_ERR_UNSUPPORTED;
}
QLErr ql_widget_emit(QLWidget *w, const char *event, void *data)
{
    QL_UNUSED(w); QL_UNUSED(event); QL_UNUSED(data);
    return QL_ERR_UNSUPPORTED;
}
void ql_widget_destroy(QLWidget *w) { QL_UNUSED(w); }
uint16_t ql_widget_count(void) { return 0; }

#endif /* QL_FEAT_UI_WIDGET */
