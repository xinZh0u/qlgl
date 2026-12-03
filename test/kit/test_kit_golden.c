/**
 * @file    test_kit_golden.c
 * @brief   Widget M1 验收：每个官方控件一张 golden（light/dark）。
 *
 * 做法：用 example/51_widget_gallery 的真实页面/CSS，绑定全部控件后按
 * 控件节点裁剪 —— 不为每个控件再写一份 fixture，也不会漏掉真实样式。
 * 测试统一关掉系统字体（QL_TEST_FONT_SETUP），只吃内置位图字体，所以
 * Windows/Linux 的基准图可以共用一份。
 *
 *   ./test_kit_golden                     跟 test/golden/kit 比
 *   QLGL_GOLDEN_UPDATE=1 ./test_kit_golden 重建基准（确认画面后再跑）
 *   QLGL_GOLDEN_PPM=1 ./test_kit_golden    写 PPM 到当前目录，人工看
 */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../ql_test.h"

#include "ql_kit.h"

#ifndef QL_KIT_GOLDEN_DIR
#define QL_KIT_GOLDEN_DIR "test/golden/kit"
#endif
#ifndef QL_KIT_GALLERY_DIR
#define QL_KIT_GALLERY_DIR "example/51_widget_gallery"
#endif

#define VIEW_W 760
#define VIEW_H 1400
#define CROP_PAD 6

/* 暗色只在 gallery CSS 后追加覆盖；类名和亮色完全一致。 */
static const char k_dark_css[] =
    "#root{background-color:#0D1117;color:#E6EDF3;}"
    ".h1{color:#58A6FF;}"
    ".sub,.demo-title,.hint,.log,.label,.ql-form-label,.ql-form-help{color:#8B949E;}"
    ".ql-tabs,.demo,.ql-menu-list,.ql-table,.ql-list{background-color:#161B22;"
    "border-color:#30363D;}"
    ".tabbar,.ql-table th,.ql-menu-button,.ql-accordion-head{background-color:"
    "#21262D;border-color:#30363D;}"
    ".ql-tab{color:#8B949E;border-bottom-color:#21262D;}"
    ".ql-tab:checked{color:#58A6FF;border-bottom-color:#58A6FF;}"
    ".ql-button{background-color:#1F6FEB;}"
    ".ql-button.ghost{background-color:#21262D;color:#E6EDF3;"
    "border-color:#30363D;}"
    ".ql-icon-button{background-color:#1F6FEB;}"
    ".ql-badge{background-color:#F85149;}"
    ".ql-switch{background-color:#30363D;}"
    ".ql-switch:checked{background-color:#1F6FEB;}"
    ".ql-switch-knob{background-color:#E6EDF3;}"
    ".ql-checkbox-box,.ql-radio-box{background-color:#0D1117;"
    "border-color:#6E7681;}"
    ".ql-checkbox-box:checked,.ql-radio-box:checked{background-color:#1F6FEB;"
    "border-color:#1F6FEB;}"
    ".ql-accordion{border-color:#30363D;}"
    ".ql-accordion-head:checked{color:#58A6FF;}"
    ".ql-accordion-body{color:#8B949E;}"
    ".ql-tooltip-trigger{background-color:#161B22;color:#8B949E;"
    "border-color:#30363D;}"
    ".ql-tooltip-content{background-color:#E6EDF3;color:#0D1117;}"
    ".ql-input-control,.ql-textarea-input,.ql-select-control{"
    "background-color:#0D1117;color:#E6EDF3;border-color:#30363D;}"
    ".ql-stepper-dec,.ql-stepper-inc,.ql-page,.ql-page-prev,.ql-page-next{"
    "background-color:#21262D;color:#8B949E;border-color:#30363D;}"
    ".ql-page:checked,.ql-menu-item:checked{background-color:#1F6FEB;"
    "border-color:#1F6FEB;color:#FFFFFF;}"
    ".ql-row:checked,.ql-list-item:checked{background-color:#1F6FEB;"
    "color:#FFFFFF;}"
    ".ql-dialog{background-color:#161B22;border-color:#30363D;}"
    ".ql-dialog-body{color:#8B949E;}"
    ".ql-toast{background-color:#E6EDF3;color:#0D1117;}";

typedef struct {
    QLWidget *tabs, *sw, *cb, *r1, *r2, *acc, *tip;
    QLWidget *input, *ta, *sel, *step, *slider, *pager;
    QLWidget *menu, *tbl, *list, *pg, *dlg, *toast;
} KitWidgets;

typedef struct {
    const char *name;
    const char *id;        /* 有 id 用 id */
    const char *cls;       /* 否则按 class + nth */
    uint16_t    nth;
    int         tab;       /* 0..3；-1 表示不在 Tabs 里（dialog/toast） */
    int         open;      /* menu / tooltip / dialog / toast */
} KitCase;

static const KitCase k_cases[] = {
    { "button",      "btn-demo",  NULL, 0, 0, 0 },
    { "iconbutton",  "icon-demo", NULL, 0, 0, 0 },
    { "badge",       NULL, "ql-badge",  0, 0, 0 },
    { "switch",      "sw",        NULL, 0, 0, 0 },
    { "checkbox",    "cb",        NULL, 0, 0, 0 },
    { "radio",       "r1",        NULL, 0, 0, 0 },
    { "tabs",        NULL, "tabbar",    0, 0, 0 },
    { "accordion",   "acc",       NULL, 0, 0, 0 },
    { "tooltip",     "tip",       NULL, 0, 0, 1 },
    { "card",        NULL, "ql-card",   0, 0, 0 },
    { "divider",     NULL, "ql-divider",0, 0, 0 },
    { "formfield",   "ff-name",   NULL, 0, 1, 0 },
    { "input",       "in-name",   NULL, 0, 1, 0 },
    { "textarea",    "ta",        NULL, 0, 1, 0 },
    { "select",      "sel",       NULL, 0, 1, 0 },
    { "stepper",     "step",      NULL, 0, 1, 0 },
    { "slider",      "slider",    NULL, 0, 1, 0 },
    { "pagination",  "pager",     NULL, 0, 1, 0 },
    { "menu",        "menu",      NULL, 0, 2, 1 },
    { "table",       "tbl",       NULL, 0, 2, 0 },
    { "list",        "list",      NULL, 0, 2, 0 },
    { "progress",    "pg",        NULL, 0, 3, 0 },
    { "spinner",     NULL, "ql-spinner", 0, 3, 0 },
    { "dialog",      "dlg",       NULL, 0, -1, 1 },
    { "toast",       "toast",     NULL, 0, -1, 1 },
};

#define CASE_COUNT ((int)(sizeof(k_cases) / sizeof(k_cases[0])))

/* ------------------------------ 工具 ------------------------------ */

static char *read_all(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    const long n = ftell(f);
    if (n < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    char *buf = (char *)ql_mem_alloc((size_t)n + 1u);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }
    const size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[got] = '\0';
    return buf;
}

static uint32_t fixed_now(void)
{
    return 0;
}

/* 极简 RLE：与 test_golden 的 .qlg 完全同一个格式 */
#define GOLDEN_MAGIC "QLG1"

static int golden_save(const char *path, const uint8_t *rgb, int w, int h)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL)
        return 0;
    uint8_t hdr[8];
    memcpy(hdr, GOLDEN_MAGIC, 4);
    hdr[4] = (uint8_t)(w & 0xFF);
    hdr[5] = (uint8_t)((w >> 8) & 0xFF);
    hdr[6] = (uint8_t)(h & 0xFF);
    hdr[7] = (uint8_t)((h >> 8) & 0xFF);
    int ok = fwrite(hdr, 1, sizeof(hdr), f) == sizeof(hdr);

    const long total = (long)w * (long)h;
    long i = 0;
    while (ok && i < total) {
        const uint8_t *a = rgb + (size_t)i * 3u;
        long run = 1;
        while (i + run < total && run < 255 &&
               memcmp(rgb + (size_t)(i + run) * 3u, a, 3) == 0)
            run++;
        uint8_t rec[4] = { (uint8_t)run, a[0], a[1], a[2] };
        ok = fwrite(rec, 1, sizeof(rec), f) == sizeof(rec);
        i += run;
    }
    fclose(f);
    return ok;
}

static int golden_load(const char *path, uint8_t *rgb, int w, int h)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return 0;
    uint8_t hdr[8];
    if (fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr) ||
        memcmp(hdr, GOLDEN_MAGIC, 4) != 0) {
        fclose(f);
        return -1;
    }
    const int fw = hdr[4] | (hdr[5] << 8);
    const int fh = hdr[6] | (hdr[7] << 8);
    if (fw != w || fh != h) {
        fclose(f);
        return -1;
    }
    const long total = (long)w * (long)h;
    long i = 0;
    int rc = 1;
    while (i < total) {
        uint8_t rec[4];
        if (fread(rec, 1, sizeof(rec), f) != sizeof(rec) ||
            i + rec[0] > total) {
            rc = -1;
            break;
        }
        for (int k = 0; k < rec[0]; k++) {
            uint8_t *p = rgb + (size_t)(i + k) * 3u;
            p[0] = rec[1];
            p[1] = rec[2];
            p[2] = rec[3];
        }
        i += rec[0];
    }
    fclose(f);
    return rc;
}

static int save_ppm(const char *path, const uint8_t *rgb, int w, int h)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL)
        return 0;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    const size_t n = fwrite(rgb, 1, (size_t)w * (size_t)h * 3u, f);
    fclose(f);
    return n == (size_t)w * (size_t)h * 3u;
}

static void fetch_rgb(QLDispDriver *disp, QLRect crop, uint8_t *out)
{
    for (ql_coord_t y = 0; y < crop.h; y++) {
        for (ql_coord_t x = 0; x < crop.w; x++) {
            ql_color_t c = ql_disp_mem_pixel(disp, crop.x + x, crop.y + y);
            uint8_t *p = out + ((size_t)y * (size_t)crop.w + (size_t)x) * 3u;
            p[0] = QL_COLOR_GET_R(c);
            p[1] = QL_COLOR_GET_G(c);
            p[2] = QL_COLOR_GET_B(c);
        }
    }
}

static double diff_ratio(const uint8_t *a, const uint8_t *b, int w, int h,
                         int tol, int *out_max)
{
    long bad = 0;
    int mx = 0;
    const long total = (long)w * (long)h;
    for (long i = 0; i < total; i++) {
        const uint8_t *p = a + (size_t)i * 3u;
        const uint8_t *q = b + (size_t)i * 3u;
        int d = 0;
        for (int k = 0; k < 3; k++) {
            int v = (int)p[k] - (int)q[k];
            if (v < 0)
                v = -v;
            if (v > d)
                d = v;
        }
        if (d > mx)
            mx = d;
        if (d > tol)
            bad++;
    }
    if (out_max != NULL)
        *out_max = mx;
    return total > 0 ? (double)bad / (double)total : 0.0;
}

/* ------------------------------ 页面 ------------------------------ */

static QLUIRoot *load_gallery(int dark)
{
    char hpath[512], cpath[512];
    snprintf(hpath, sizeof(hpath), "%s/index.html", QL_KIT_GALLERY_DIR);
    snprintf(cpath, sizeof(cpath), "%s/style.css", QL_KIT_GALLERY_DIR);
    char *html = read_all(hpath);
    char *css = read_all(cpath);
    QL_CHECK(html != NULL && css != NULL);
    if (html == NULL || css == NULL) {
        ql_mem_free(html);
        ql_mem_free(css);
        return NULL;
    }

    char *both = NULL;
    if (dark) {
        const size_t n = strlen(css) + strlen(k_dark_css) + 2u;
        both = (char *)ql_mem_alloc(n);
        QL_CHECK(both != NULL);
        if (both != NULL) {
            snprintf(both, n, "%s\n%s", css, k_dark_css);
        }
    }

    QLUIDoc *doc = ql_ui_load_text(html, both != NULL ? both : css);
    ql_mem_free(html);
    ql_mem_free(css);
    ql_mem_free(both);
    QL_CHECK(doc != NULL);
    if (doc == NULL) {
        printf("  [FAIL] 载入 gallery 失败：%s\n", ql_ui_text_last_error());
        return NULL;
    }

    QLUIRoot *ui = ql_ui_build(doc);
    if (ui == NULL)
        ql_ui_doc_free(doc);
    /* root 不拥有 doc；测试里 doc 与 root 一起手动释放 */
    return ui;
}

static void bind_widgets(QLUIRoot *ui, KitWidgets *w)
{
    memset(w, 0, sizeof(*w));
    const struct {
        const char *id;
        const char *cls;
        QLWidget  **out;
    } binds[] = {
        { "tabs", "ql-tabs", &w->tabs },
        { "sw", "ql-switch", &w->sw },
        { "cb", "ql-checkbox", &w->cb },
        { "r1", "ql-radio", &w->r1 },
        { "r2", "ql-radio", &w->r2 },
        { "acc", "ql-accordion", &w->acc },
        { "tip", "ql-tooltip", &w->tip },
        { "in-name", "ql-input", &w->input },
        { "ta", "ql-textarea", &w->ta },
        { "sel", "ql-select", &w->sel },
        { "step", "ql-stepper", &w->step },
        { "slider", "ql-slider", &w->slider },
        { "pager", "ql-pagination", &w->pager },
        { "menu", "ql-menu", &w->menu },
        { "tbl", "ql-table", &w->tbl },
        { "list", "ql-list", &w->list },
        { "pg", "ql-progress", &w->pg },
        { "dlg", "ql-dialog", &w->dlg },
        { "toast", "ql-toast", &w->toast },
    };
    int ok = 1;
    for (size_t i = 0; i < sizeof(binds) / sizeof(binds[0]); i++) {
        *binds[i].out = ql_widget_bind(ui, binds[i].id);
        if (*binds[i].out == NULL) {
            QLUINodeRT *n = ql_ui_find_by_id(ui, binds[i].id);
            printf("  [FAIL] bind 失败：%s（node=%p has_class=%d）\n",
                   binds[i].id, (void *)n,
                   n != NULL ? ql_ui_node_has_class(ui, n, binds[i].cls) : -1);
            ok = 0;
        }
    }
    QL_CHECK(ok);
}

static void set_states(KitWidgets *w, const KitCase *c)
{
    (void)ql_widget_set_int(w->tabs, "selected", c->tab >= 0 ? c->tab : 0);
    (void)ql_widget_set_bool(w->sw, "checked", 0);
    (void)ql_widget_set_bool(w->cb, "checked", 1);
    (void)ql_widget_set_bool(w->r1, "checked", 1);
    (void)ql_widget_set_bool(w->r2, "checked", 0);
    (void)ql_widget_set_int(w->acc, "open", 0);
    (void)ql_widget_set_text(w->input, "value", "gzx");
    (void)ql_widget_set_text(w->ta, "value", "hello");
    (void)ql_widget_set_int(w->sel, "selected", 0);
    (void)ql_widget_set_int(w->step, "value", 3);
    (void)ql_widget_set_int(w->slider, "value", 40);
    (void)ql_widget_set_int(w->pager, "page", 0);
    (void)ql_widget_set_int(w->tbl, "selected", 0);
    (void)ql_widget_set_int(w->list, "selected", 0);
    (void)ql_widget_set_int(w->pg, "value", 30);
    (void)ql_widget_set_bool(w->menu, "open", 0);
    (void)ql_widget_set_bool(w->tip, "open", 0);
    (void)ql_widget_set_bool(w->dlg, "open", 0);
    (void)ql_widget_set_bool(w->toast, "open", 0);

    if (strcmp(c->name, "menu") == 0)
        (void)ql_widget_set_bool(w->menu, "open", 1);
    if (strcmp(c->name, "tooltip") == 0)
        (void)ql_widget_set_bool(w->tip, "open", 1);
    if (strcmp(c->name, "dialog") == 0)
        (void)ql_widget_set_bool(w->dlg, "open", 1);
    if (strcmp(c->name, "toast") == 0)
        (void)ql_widget_set_bool(w->toast, "open", 1);
}

static QLUINodeRT *find_case_node(QLUIRoot *ui, const KitCase *c)
{
    if (c->id != NULL)
        return ql_ui_find_by_id(ui, c->id);
    return ql_ui_find_by_class(ui, c->cls, c->nth);
}

static int compared, created, missing, bad;

static void check_case(QLUIRoot *ui, const KitCase *c, int dark)
{
    const char *theme = dark ? "dark" : "light";
    QLUINodeRT *node = find_case_node(ui, c);
    QL_CHECK(node != NULL);
    if (node == NULL) {
        printf("  [FAIL] %s/%s：找不到节点\n", c->name, theme);
        return;
    }

    QLRect r = ql_ui_node_rect(node);
    QL_CHECK(r.w > 0 && r.h > 0);
    if (r.w <= 0 || r.h <= 0) {
        printf("  [FAIL] %s/%s：节点矩形 %dx%d\n", c->name, theme, (int)r.w,
               (int)r.h);
        return;
    }

    /* tooltip 的内容绝对定位在触发器右边，要一起裁进来 */
    if (strcmp(c->name, "tooltip") == 0) {
        QLUINodeRT *content = ql_ui_find_by_class(ui, "ql-tooltip-content", 0);
        if (content != NULL)
            r = ql_rect_union(r, ql_ui_node_rect(content));
    }

    QLRect crop = ql_rect_make(r.x - CROP_PAD, r.y - CROP_PAD,
                               r.w + CROP_PAD * 2, r.h + CROP_PAD * 2);
    crop = ql_rect_intersect(crop, ql_rect_make(0, 0, VIEW_W, VIEW_H));
    QL_CHECK(crop.w > 0 && crop.h > 0);
    if (crop.w <= 0 || crop.h <= 0)
        return;

    /* 必须按整页渲染再裁剪：crop 是页面坐标，直接建 crop 大小的画布会把
     * 页面左上角当内容，取出来全是黑的。 */
    QLDispDriver *disp =
        ql_disp_mem_create((ql_coord_t)VIEW_W, (ql_coord_t)VIEW_H,
                           QL_COLOR_ARGB8888);
    QL_CHECK(disp != NULL);
    if (disp == NULL)
        return;
    QLCanvas canvas;
    QL_CHECK_EQ(ql_canvas_from_disp(&canvas, disp), QL_OK);
    ql_disp_mem_clear(disp, 0x000000);
    ql_ui_render_canvas(ui, &canvas);

    const int w = (int)crop.w;
    const int h = (int)crop.h;
    uint8_t *rgb = (uint8_t *)ql_mem_alloc((size_t)w * (size_t)h * 3u);
    QL_CHECK(rgb != NULL);
    if (rgb == NULL) {
        ql_disp_mem_destroy(disp);
        return;
    }
    fetch_rgb(disp, crop, rgb);
    ql_disp_mem_destroy(disp);

    char path[512];
    snprintf(path, sizeof(path), "%s/%s_%s.qlg", QL_KIT_GOLDEN_DIR, c->name,
             theme);

    if (getenv("QLGL_GOLDEN_PPM") != NULL) {
        char pp[512];
        snprintf(pp, sizeof(pp), "kit_%s_%s.ppm", c->name, theme);
        (void)save_ppm(pp, rgb, w, h);
    }

    if (getenv("QLGL_GOLDEN_UPDATE") != NULL) {
        if (golden_save(path, rgb, w, h)) {
            created++;
        } else {
            printf("  [FAIL] 写不了 %s\n", path);
            ql_test_failures++;
        }
    } else {
        uint8_t *ref = (uint8_t *)ql_mem_alloc((size_t)w * (size_t)h * 3u);
        QL_CHECK(ref != NULL);
        if (ref != NULL) {
            const int got = golden_load(path, ref, w, h);
            if (got == 0) {
                printf("  [缺少基准] %s（QLGL_GOLDEN_UPDATE=1 生成）\n", path);
                missing++;
            } else if (got < 0) {
                printf("  [FAIL] %s：格式/尺寸不符（%dx%d）\n", path, w, h);
                bad++;
            } else {
                int mx = 0;
                const int exact = getenv("QLGL_GOLDEN_EXACT") != NULL;
                const double ratio =
                    diff_ratio(ref, rgb, w, h, exact ? 0 : 12, &mx);
                compared++;
                if (ratio > 0.005) {
                    printf("  [FAIL] %s：%.2f%% 像素超差（最大差 %d，%dx%d）\n",
                           path, ratio * 100.0, mx, w, h);
                    bad++;
                }
            }
            ql_mem_free(ref);
        }
    }
    ql_mem_free(rgb);
}

QL_TEST_BEGIN("test_kit_golden")

    ql_anim_set_time_source(fixed_now);
    QL_CHECK_EQ(ql_kit_register_all(), QL_OK);

    for (int dark = 0; dark <= 1; dark++) {
        QLUIRoot *ui = load_gallery(dark);
        QL_CHECK(ui != NULL);
        if (ui == NULL)
            continue;

        KitWidgets w;
        bind_widgets(ui, &w);
        ql_ui_set_transitions_enabled(ui, 0);

        for (int ci = 0; ci < CASE_COUNT; ci++) {
            const KitCase *c = &k_cases[ci];
            set_states(&w, c);
            ql_ui_layout(ui, VIEW_W, VIEW_H);
            check_case(ui, c, dark);
        }

        ql_widget_reset();
        /* reset 会清空已注册的类型；下一轮（dark）还要继续 bind */
        QL_CHECK_EQ(ql_kit_register_all(), QL_OK);
        QLUIRoot *owned = ui;           /* load_gallery 里 build 的 root */
        QLUIDoc *doc = (QLUIDoc *)owned->doc;
        ql_ui_free(owned);
        if (doc != NULL)
            ql_ui_doc_free(doc);
    }

    if (getenv("QLGL_GOLDEN_UPDATE") == NULL) {
        QL_CHECK(missing == 0);
        QL_CHECK(bad == 0);
        printf("  golden: %d 张已比，%d 缺基准，%d 失败\n", compared, missing,
               bad);
    } else {
        printf("  golden: 已重建 %d 张\n", created);
    }

QL_TEST_END()
