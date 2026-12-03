/**
 * @file    qlwidget.h
 * @brief   Widget 统一运行时：官方与第三方共用一套 manifest / 生命周期 / 属性事件。
 *
 * 设计见 `doc/Widget统一契约.md`。这里只定 ABI，不包含任何具体控件：
 *
 *     应用 / 语言绑定
 *          │  ql_widget_bind / set_* / on
 *          ▼
 *     QLWidget 运行时（本文件）
 *          │  QLWidgetBehavior（唯一导出符号）
 *          ▼
 *     HTML 模板 + CSS + 可选 C 行为 + manifest
 *
 * 约定：
 *   - 一个 Widget 包只导出**一个** `QLWidgetBehavior` 符号；
 *   - manifest 在构建期生成成 C 表（不引入运行期 JSON 解析）；
 *   - 实例不拥有节点/文档，销毁只释放运行时对象与行为状态；
 *   - 属性名字符串、事件名字符串、文本值都是**借用**，运行时不做拷贝；
 *   - 只在主线程调用（与 ql_ui_* 一致）。
 *
 * 编译期能力：`QL_FEAT_UI_WIDGET`（默认 1）。关掉时这些函数返回
 * `QL_ERR_UNSUPPORTED` / NULL，不增加 flash。
 */
#ifndef QLGL_WIDGET_H
#define QLGL_WIDGET_H

#include "qlui.h"

/* ABI 版本：任何字段/语义变化都要 +1，并同步 manifest 的 api 字符串 */
#define QL_WIDGET_ABI        1u
#define QL_WIDGET_ABI_STRING "qlgl-widget-abi-1"

typedef struct QLWidget QLWidget;

/* 属性类型：运行期按 manifest 校验，类型不匹配直接 QL_ERR_INVAL */
typedef enum {
    QL_WIDGET_PROP_INT = 0,
    QL_WIDGET_PROP_BOOL,
    QL_WIDGET_PROP_TEXT,
} QLWidgetPropType;

typedef struct {
    const char *name;                   /* 例："page" / "selected" / "label" */
    uint8_t     type;                   /* QLWidgetPropType */
    uint8_t     reserved[3];
} QLWidgetProp;

typedef struct {
    const char *name;                   /* 例："change" / "open" / "close" */
} QLWidgetEvent;

typedef struct {
    const char *name;                   /* slot 名，例："pages" / "header" */
    uint8_t     required;               /* 1 = 模板必须提供这个 slot */
    uint8_t     reserved[3];
} QLWidgetSlot;

typedef struct QLWidgetManifest {
    const char *id;            /* 唯一 id，例："qlx.acme.viewpager" */
    const char *name;          /* 展示名 */
    const char *version;       /* 包版本，例："1.0.0" */
    const char *api;           /* 必须等于 QL_WIDGET_ABI_STRING */
    const char *implements;    /* 能力名，例："viewpager"；bind_capability 用它 */
    const char *host_class;    /* 模板根节点上的 class；NULL = 用 implements */

    const QLWidgetProp  *props;   uint16_t prop_count;
    const QLWidgetEvent *events;  uint16_t event_count;
    const QLWidgetSlot  *slots;   uint16_t slot_count;
} QLWidgetManifest;

typedef struct {
    uint8_t     type;          /* QLWidgetPropType */
    uint8_t     reserved[3];
    int         i;             /* INT / BOOL 的值 */
    const char *text;          /* TEXT 的值（借用，不接管所有权） */
} QLWidgetValue;

/* 事件回调：`data` 由行为模块定义，生命周期只在本次调用内有效 */
typedef void (*ql_widget_event_cb)(QLWidget *w, const char *event,
                                   void *data, void *user);

/*
 * 行为模块：**一个 Widget 包只导出这一个符号**。
 *
 * 纯模板 Widget（Button/Card/Badge）可以只提供 manifest，
 * create/destroy/set_prop/get_prop 全为 NULL。
 */
typedef struct QLWidgetBehavior {
    uint32_t    abi;                    /* 必须等于 QL_WIDGET_ABI */
    const QLWidgetManifest *manifest;

    /* 绑定成功后调用一次；返回值作为该实例的私有状态（可为 NULL） */
    void *(*create)(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node);
    /* 销毁实例前调用；负责释放 create 返回的状态 */
    void  (*destroy)(QLWidget *w, void *state);

    /* 运行时不认识的属性不会走到这里（先按 manifest 校验） */
    QLErr (*set_prop)(QLWidget *w, void *state, const QLWidgetProp *prop,
                      const QLWidgetValue *value);
    QLErr (*get_prop)(QLWidget *w, void *state, const QLWidgetProp *prop,
                      QLWidgetValue *out);
} QLWidgetBehavior;

/* ------------------------------ 注册 ------------------------------ */

/*
 * 注册一个 Widget 包。幂等：同一个 behavior 指针重复注册返回 QL_OK；
 * 相同 manifest->id 但不同指针返回 QL_ERR_EXISTS。
 *
 * 生成的 `qlx_<id>_manifest.c` 通常提供一个
 * `void qlx_<id>_register(void)`，应用在 `qlgl_init()` 之后调用一次。
 */
QLErr       ql_widget_register(const QLWidgetBehavior *behavior);

/* 已注册的包数量（诊断/测试用） */
uint16_t    ql_widget_type_count(void);

/* 清空所有实例（逐个走 destroy）并清空注册表（测试/工具用） */
void        ql_widget_reset(void);

/* ------------------------------ 绑定 ------------------------------ */

/*
 * 按 HTML `id` 绑定。类型判定：模板根节点的 class 等于某个已注册包的
 * `host_class`（缺省用 `implements`）。
 *
 * 一个节点只允许一个活动实例；重复绑定返回 NULL。
 * 找不到节点 / 没有匹配的包 / 包 ABI 不兼容都返回 NULL。
 */
QLWidget   *ql_widget_bind(QLUIRoot *ui, const char *node_id);
/* 已经绑定的实例；没有返回 NULL（不会新建）。 */
QLWidget   *ql_widget_find(QLUIRoot *ui, const char *node_id);

/*
 * 按能力名绑定：找第一个带 `implements` class 的节点，再选一个注册包。
 * 应用不关心实现是官方还是第三方时用它。
 */
QLWidget   *ql_widget_bind_capability(QLUIRoot *ui, const char *implements);

const QLWidgetManifest *ql_widget_manifest(const QLWidget *w);
QLUIRoot    *ql_widget_root(const QLWidget *w);
QLUINodeRT  *ql_widget_node(const QLWidget *w);

/*
 * 行为模块的私有状态。给 Widget 包自己的 refresh/扩展函数用；调用方必须
 * 先用 manifest->implements 确认类型，不能拿别的 Widget 的状态乱转。
 * 实例销毁后返回值失效。
 */
void        *ql_widget_state(const QLWidget *w);
int          ql_widget_is_alive(const QLWidget *w);
/* 当前活动实例数（诊断/测试用） */
uint16_t     ql_widget_live_count(void);

/* ------------------------------ 属性 ------------------------------ */

/*
 * 属性名必须在 manifest 里，类型必须匹配；否则 QL_ERR_INVAL。
 * 行为模块没有 set_prop/get_prop 时返回 QL_ERR_UNSUPPORTED。
 *
 * `ql_widget_set_text()` 传 NULL 表示空串。文本只在调用期间有效，
 * 行为模块要保留必须自己拷贝。
 */
QLErr ql_widget_set_int(QLWidget *w, const char *prop, int value);
QLErr ql_widget_set_bool(QLWidget *w, const char *prop, int value);
QLErr ql_widget_set_text(QLWidget *w, const char *prop, const char *value);

QLErr ql_widget_get_int(QLWidget *w, const char *prop, int *out);
QLErr ql_widget_get_bool(QLWidget *w, const char *prop, int *out);
/* `*out` 借用行为模块的存储，下一次 set/销毁后失效 */
QLErr ql_widget_get_text(QLWidget *w, const char *prop, const char **out);

/* ------------------------------ 事件 ------------------------------ */

/*
 * 订阅 manifest 里声明过的事件（拼错直接 QL_ERR_INVAL）。
 * 同一事件可以挂多个回调，按注册顺序调用；每个实例最多 16 个。
 */
QLErr ql_widget_on(QLWidget *w, const char *event,
                   ql_widget_event_cb cb, void *user);

/*
 * 行为模块向应用发事件。`data` 只在下游回调期间有效。
 * 事件名不要求在 manifest 里（内部事件也可以发），但要能被应用订阅到。
 */
QLErr ql_widget_emit(QLWidget *w, const char *event, void *data);

/* ------------------------------ 销毁 ------------------------------ */

/*
 * 只释放 QLWidget 与行为状态；**不动**节点、root、文档。
 * 传入 NULL 是空操作。销毁后句柄不可再用（不做悬垂检查）。
 *
 * 顺序：先 ql_widget_destroy()（或 ql_widget_reset()），再 ql_ui_free()。
 * `qlgl_shutdown()` 不会替你销毁实例 —— 那时 root 往往已经释放了。
 */
void  ql_widget_destroy(QLWidget *w);

/* 活动实例数（测试/诊断用） */
uint16_t ql_widget_count(void);

#endif /* QLGL_WIDGET_H */
