/**
 * @file    test_widget_contract.c
 * @brief   Widget 统一契约：注册 / 绑定 / 属性校验 / 事件 / 生命周期。
 *
 * 这里用**假 Widget**（一个计数器）验证运行时本身，不依赖任何官方控件：
 *   - manifest 与 ABI 校验（坏的直接拒绝）；
 *   - 同一节点只能绑定一个实例；
 *   - 属性名/类型按 manifest 校验；
 *   - 行为模块 emit → 应用回调；
 *   - destroy 只释放运行时对象，不动节点；
 *   - 全程 ql_mem_* 分配，退出时 bytes_live 必须回到 0。
 */
#include "../ql_test.h"

typedef struct {
    int  value;
    char label[32];
} FakeState;

static const QLWidgetProp kProps[] = {
    { .name = "value", .type = QL_WIDGET_PROP_INT },
    { .name = "label", .type = QL_WIDGET_PROP_TEXT },
};

static const QLWidgetEvent kEvents[] = {
    { .name = "change" },
};

static const QLWidgetManifest kManifest = {
    .id         = "qlx.test.counter",
    .name       = "Counter",
    .version    = "1.0.0",
    .api        = QL_WIDGET_ABI_STRING,
    .implements = "test-counter",
    .host_class = NULL,                 /* 缺省：用 implements 当 class */
    .props      = kProps,
    .prop_count = QL_ARRAY_SIZE(kProps),
    .events     = kEvents,
    .event_count = QL_ARRAY_SIZE(kEvents),
};

static int g_change_count;
static int g_last_value;

static void on_change(QLWidget *w, const char *event, void *data, void *user)
{
    QL_UNUSED(w);
    QL_UNUSED(user);
    QL_CHECK_STR(event, "change");
    g_change_count++;
    if (data != NULL)
        g_last_value = *(const int *)data;
}

static void *fake_create(QLWidget *w, QLUIRoot *ui, QLUINodeRT *node)
{
    QL_UNUSED(w);
    QL_UNUSED(ui);
    QL_UNUSED(node);
    FakeState *st = (FakeState *)ql_mem_calloc(1, sizeof(FakeState));
    if (st != NULL) {
        st->value = 7;
        snprintf(st->label, sizeof(st->label), "init");
    }
    return st;
}

static void fake_destroy(QLWidget *w, void *state)
{
    QL_UNUSED(w);
    ql_mem_free(state);
}

static QLErr fake_set(QLWidget *w, void *state, const QLWidgetProp *prop,
                      const QLWidgetValue *value)
{
    FakeState *st = (FakeState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "value") == 0) {
        const int old = st->value;
        st->value = value->i;
        if (old != st->value)
            return ql_widget_emit(w, "change", &st->value);
        return QL_OK;
    }
    if (strcmp(prop->name, "label") == 0) {
        snprintf(st->label, sizeof(st->label), "%s", value->text);
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static QLErr fake_get(QLWidget *w, void *state, const QLWidgetProp *prop,
                      QLWidgetValue *out)
{
    QL_UNUSED(w);
    FakeState *st = (FakeState *)state;
    if (st == NULL)
        return QL_ERR_INVAL;

    if (strcmp(prop->name, "value") == 0) {
        out->i = st->value;
        return QL_OK;
    }
    if (strcmp(prop->name, "label") == 0) {
        out->text = st->label;
        return QL_OK;
    }
    return QL_ERR_UNSUPPORTED;
}

static const QLWidgetBehavior kBehavior = {
    .abi     = QL_WIDGET_ABI,
    .manifest = &kManifest,
    .create  = fake_create,
    .destroy = fake_destroy,
    .set_prop = fake_set,
    .get_prop = fake_get,
};

/* 同 id、不同 behavior 指针：注册必须报 EXISTS */
static const QLWidgetBehavior kDuplicate = {
    .abi      = QL_WIDGET_ABI,
    .manifest = &kManifest,
};

/* api 字符串不匹配的包 */
static const QLWidgetManifest kBadApiManifest = {
    .id         = "qlx.test.badapi",
    .name       = "BadApi",
    .version    = "1.0.0",
    .api        = "qlgl-widget-abi-999",
    .implements = "badapi",
};

QL_TEST_BEGIN("test_widget_contract")

    /* ---------------- 1. ABI / manifest 校验 ---------------- */
    {
        QLWidgetBehavior bad_abi = kBehavior;
        bad_abi.abi = QL_WIDGET_ABI + 1u;
        QL_CHECK_EQ(ql_widget_register(&bad_abi), QL_ERR_VER);

        QLWidgetBehavior bad_api = kBehavior;
        bad_api.manifest = &kBadApiManifest;
        QL_CHECK_EQ(ql_widget_register(&bad_api), QL_ERR_VER);

        QL_CHECK_EQ(ql_widget_register(NULL), QL_ERR_INVAL);
        QL_CHECK_EQ(ql_widget_register(&kBehavior), QL_OK);
        QL_CHECK_EQ(ql_widget_register(&kBehavior), QL_OK);      /* 幂等 */
        QL_CHECK_EQ(ql_widget_register(&kDuplicate), QL_ERR_EXISTS);
        QL_CHECK_EQ(ql_widget_type_count(), 1);
    }

    /* ---------------- 2. 建树 + 绑定 ---------------- */
    QLUIDoc *doc = ql_ui_load_html(
        "<div id=\"box\">"
        "  <div id=\"w\" class=\"test-counter\">hello</div>"
        "  <div id=\"w2\" class=\"test-counter\">two</div>"
        "  <div id=\"plain\">plain</div>"
        "</div>",
        "#box { width: 200px; height: 100px; }");
    QL_CHECK(doc != NULL);

    QLUIRoot *ui = (doc != NULL) ? ql_ui_build(doc) : NULL;
    QL_CHECK(ui != NULL);

    QLUINodeRT *node_w = (ui != NULL) ? ql_ui_find_by_id(ui, "w") : NULL;
    QL_CHECK(node_w != NULL);
    QL_CHECK(ql_ui_node_has_class(ui, node_w, "test-counter"));
    QL_CHECK(!ql_ui_node_has_class(ui, node_w, "plain"));

    QLWidget *w = ql_widget_bind(ui, "w");
    QL_CHECK(w != NULL);
    QL_CHECK(ql_widget_manifest(w) == &kManifest);
    QL_CHECK(ql_widget_root(w) == ui);
    QL_CHECK(ql_widget_node(w) == node_w);
    QL_CHECK_EQ(ql_widget_count(), 1);

    QL_CHECK(ql_widget_bind(ui, "w") == NULL);        /* 同节点重复绑定 */
    QL_CHECK(ql_widget_bind(ui, "plain") == NULL);    /* 没有对应 class */
    QL_CHECK(ql_widget_bind(ui, "nope") == NULL);
    QL_CHECK(ql_widget_bind(NULL, "w") == NULL);

    /* ---------------- 3. 属性和类型校验 ---------------- */
    int value = 0;
    QL_CHECK_EQ(ql_widget_get_int(w, "value", &value), QL_OK);
    QL_CHECK_EQ(value, 7);

    g_change_count = 0;
    QL_CHECK_EQ(ql_widget_set_int(w, "value", 42), QL_OK);
    QL_CHECK_EQ(ql_widget_get_int(w, "value", &value), QL_OK);
    QL_CHECK_EQ(value, 42);

    QL_CHECK_EQ(ql_widget_set_int(w, "value", 42), QL_OK);   /* 值没变：不发事件 */
    QL_CHECK_EQ(g_change_count, 0);

    const char *text = NULL;
    QL_CHECK_EQ(ql_widget_set_text(w, "label", "hi"), QL_OK);
    QL_CHECK_EQ(ql_widget_get_text(w, "label", &text), QL_OK);
    QL_CHECK_STR(text, "hi");

    QL_CHECK_EQ(ql_widget_set_text(w, "label", NULL), QL_OK); /* NULL = 空串 */
    QL_CHECK_EQ(ql_widget_get_text(w, "label", &text), QL_OK);
    QL_CHECK_STR(text, "");

    QL_CHECK_EQ(ql_widget_set_bool(w, "value", 1), QL_ERR_INVAL);   /* 类型不符 */
    QL_CHECK_EQ(ql_widget_set_int(w, "nope", 1), QL_ERR_INVAL);     /* 名字不在 manifest */
    QL_CHECK_EQ(ql_widget_get_int(w, "label", &value), QL_ERR_INVAL);
    QL_CHECK_EQ(ql_widget_set_int(NULL, "value", 1), QL_ERR_INVAL);
    QL_CHECK_EQ(ql_widget_get_int(w, "value", NULL), QL_ERR_INVAL);

    /* ---------------- 4. 事件 ---------------- */
    QL_CHECK_EQ(ql_widget_on(w, "nope", on_change, NULL), QL_ERR_INVAL);
    QL_CHECK_EQ(ql_widget_on(w, "change", NULL, NULL), QL_ERR_INVAL);
    QL_CHECK_EQ(ql_widget_on(w, "change", on_change, NULL), QL_OK);

    g_last_value = -1;
    QL_CHECK_EQ(ql_widget_set_int(w, "value", 99), QL_OK);
    QL_CHECK_EQ(g_change_count, 1);
    QL_CHECK_EQ(g_last_value, 99);

    QL_CHECK_EQ(ql_widget_emit(w, "change", NULL), QL_OK);   /* 行为也可以手动发 */
    QL_CHECK_EQ(g_change_count, 2);

    /* ---------------- 5. 按能力绑定 ---------------- */
    QLWidget *w2 = ql_widget_bind_capability(ui, "test-counter");
    QL_CHECK(w2 != NULL);
    QL_CHECK(ql_widget_node(w2) == ql_ui_find_by_id(ui, "w2"));
    QL_CHECK_EQ(ql_widget_count(), 2);
    QL_CHECK(ql_widget_bind_capability(ui, "test-counter") == NULL);  /* 都绑过了 */
    QL_CHECK(ql_widget_bind_capability(ui, "nope") == NULL);

    /* ---------------- 6. 销毁：只释放运行时对象 ---------------- */
    ql_widget_destroy(w2);
    QL_CHECK_EQ(ql_widget_count(), 1);
    ql_widget_destroy(w);
    QL_CHECK_EQ(ql_widget_count(), 0);
    ql_widget_destroy(NULL);                       /* 空操作 */

    QL_CHECK(ql_ui_find_by_id(ui, "w") != NULL);   /* 节点/树不受影响 */
    QL_CHECK_EQ(ql_ui_node_has_class(ui, node_w, "test-counter"), 1);

    ql_widget_reset();
    QL_CHECK_EQ(ql_widget_type_count(), 0);

    ql_ui_free(ui);
    if (doc != NULL)
        ql_ui_doc_free(doc);

QL_TEST_END()
