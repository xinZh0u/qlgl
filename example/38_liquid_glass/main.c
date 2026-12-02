/**
 * @file    main.c
 * @brief   液态玻璃圆盘：复刻 codepen.io/Mikhail-Bespalov/pen/MYwrMNy。
 *
 *   ./build/example/example_38_liquid_glass 照片.jpg
 *
 * 背景图从文件直接加载：
 *   - qlgl_init() 自动挂上编译进来的图像后端（JPEG 等）；
 *   - ql_ui_register_image_file() 读文件、探测格式、解码、注册成资源 "photo"；
 *   - 绘制时按 <img> 的元素盒子自动缩放/裁剪，不需要手动降采样。
 *
 * 图片比窗口高，滚轮上下滚动它，玻璃固定在中间 —— 同一块玻璃会折过照片的
 * 不同部分，折射/模糊对不对一眼就能看出来。
 *
 * 参考稿的核心是把 `backdrop-filter` 交给一个 SVG 滤镜（`feGaussianBlur` 轻度模糊 +
 * `feDisplacementMap` 按法线图位移）。本库把这两步做成两个 CSS 函数：
 *
 *   `blur(<N>px)`      高斯模糊。**半径要小**：模糊只是"看不清细节"，
 *                      一开大，玻璃后面就成了一团均值色，越糊越像塑料。
 *   `refract(<N>px)`   按参考稿那张法线图做位移：位移随半径增长、轮廓处最大，
 *                      方向**朝圆心**（内部画面被压进边缘一圈）。
 *
 * 另外两样是"像玻璃"的廉价部分：8% 白底 + 一圈柔和的亮边（box-shadow：
 * 1px 实心 + 3px 弥散）+ 一层很淡的投影。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <qlgl/qlgl.h>

#define W 720
#define H 460

static QLUINodeRT *s_hint;
static QLUINodeRT *s_wrap;      /* #photo-wrap：滚轮滚它 */
static int         s_count;
static char        s_buf[64];

/* 滚轮：背景是"比窗口高的图片"，滚的是外层容器。 */
static int on_event(QLUIRoot *ui, const QLInputEvent *ev, void *user)
{
    (void)user;
    if (ev->type == QL_INPUT_WHEEL && ev->dy != 0 && s_wrap != NULL) {
        (void)ql_ui_scroll_by(ui, s_wrap, 0,
                              (ql_coord_t)ev->dy * QL_CFG_UI_WHEEL_STEP_PX);
        return 1;               /* 已消费 */
    }
    return 0;
}

static void on_glass_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    (void)node;
    (void)user;
    s_count++;
    snprintf(s_buf, sizeof(s_buf), "第 %d 次点击 · 滚轮可以上下滚动背景", s_count);
    ql_ui_set_text(ui, s_hint, s_buf);
    printf("%s\n", s_buf);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("用法：%s <图片路径>\n", argv[0]);
        return 2;
    }
    const char *image = argv[1];
    const int win_w = W, win_h = H;

    if (qlgl_init() != QL_OK)
        return 1;

    QLUIRoot *ui = ql_ui_load_html_file(QL_EX_DIR "/index.html",
                                       QL_EX_DIR "/style.css");
    if (ui == NULL) {
        printf("界面编译失败：%s\n", ql_ui_text_last_error());
        qlgl_shutdown();
        return 1;
    }

    /* 读文件 → 探测格式 → 解码 → 注册资源 "photo" → 标脏/重排 */
    const QLErr irc = ql_ui_register_image_file(ui, "photo", image);
    if (irc != QL_OK) {
        const char *why = ql_image_last_error();
        printf("图片加载失败：%s（%s）\n", image, why != NULL ? why : "未知错误");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    QLUINodeRT *img = ql_ui_find_by_id(ui, "photo");
    QLUINodeRT *glass = ql_ui_find_by_id(ui, "glass");
    s_wrap = (img != NULL) ? img->parent : NULL;
    s_hint = ql_ui_find_by_id(ui, "hint");
    if (s_wrap == NULL || s_hint == NULL || glass == NULL) {
        printf("界面缺少 #photo / #hint / #glass\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }

    QLWindow *win = ql_window_create("QLGL · 38 liquid glass", win_w, win_h,
                                     QL_WINDOW_GL);
    if (win == NULL) {
        printf("建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_ui_free(ui);
        qlgl_shutdown();
        return 1;
    }
    ql_window_bind_ui(win, ui);

    (void)ql_ui_set_node_click_cb(ui, glass, on_glass_click, NULL);
    ql_window_set_event_filter(win, on_event, NULL);

    const int rc = ql_window_run(win);

    ql_window_destroy(win);
    ql_ui_free(ui);
    qlgl_shutdown();
    return rc;
}
