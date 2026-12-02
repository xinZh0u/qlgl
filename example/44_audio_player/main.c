/**
 * @file    main.c
 * @brief   极简音频播放器：文件名 + 进度条 + 时间 + 播放/暂停。
 *
 *   ./build/example/example_44_audio_player song.mp3
 *
 * 演示 `<audio>` 的引擎层（QLMedia）+ 普通 HTML/CSS 控件：
 * 文件名、时间、进度条、播放/暂停全部是 DOM；进度条可点击/拖动跳转
 * （`ql_window_set_event_filter` 做命中与坐标换算），←/→ 各 5 秒。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <qlgl/qlgl.h>

#define W 380
#define H 190

typedef struct {
    QLMedia    *media;
    QLWindow   *win;
    QLUIRoot   *ui;
    QLUINodeRT *bar;      /* <progress> */
    QLUINodeRT *time;     /* 时间文本 */
    QLUINodeRT *play;     /* 播放/暂停按钮 */
    int         last_shown_ms;
    int         dragging;        /* 正在拖进度条 */
    int         drag_ms;         /* 拖动/点击的预览位置（-1 = 没有） */
    char        time_buf[48];
    char        name_buf[96];
} App;

static void fmt_time(char *out, size_t cap, int64_t ms)
{
    if (ms < 0)
        ms = 0;
    const int64_t s = ms / 1000;
    snprintf(out, cap, "%d:%02d", (int)(s / 60), (int)(s % 60));
}

static void update_ui(App *app, int force)
{
    int64_t pos = ql_media_position_ms(app->media);
    if (app->drag_ms >= 0)
        pos = app->drag_ms;          /* 拖动时先显示目标位置，不等 seek 完成 */
    if (!force && pos / 250 == app->last_shown_ms / 250)
        return;
    app->last_shown_ms = (int)pos;

    char cur[16], total[16];
    fmt_time(cur, sizeof(cur), pos);
    fmt_time(total, sizeof(total), ql_media_duration_ms(app->media));
    snprintf(app->time_buf, sizeof(app->time_buf), "%s / %s", cur, total);
    (void)ql_ui_set_text(app->ui, app->time, app->time_buf);

    const int dur = (int)ql_media_duration_ms(app->media);
    (void)ql_ui_progress_set(app->ui, app->bar, (int)pos, dur > 0 ? dur : 1000);

    (void)ql_ui_set_text(app->ui, app->play,
                         (ql_media_state(app->media) == QL_MEDIA_PLAYING) ? "暂停"
                                                                         : "播放");
}

static int64_t duration_ms(const App *app)
{
    const int64_t d = ql_media_duration_ms(app->media);
    return (d > 0) ? d : 1;
}

/* 把 x 换算成进度（毫秒）；进度条之外的坐标夹到两端 */
static int64_t ms_at_x(const App *app, const QLRect r, int32_t x)
{
    if (r.w <= 0)
        return 0;
    int64_t dx = x - r.x;
    if (dx < 0)
        dx = 0;
    if (dx > r.w)
        dx = r.w;
    return dx * duration_ms(app) / r.w;
}

static int on_event(QLUIRoot *ui, const QLInputEvent *ev, void *user)
{
    (void)ui;
    App *app = (App *)user;
    if (app->bar == NULL)
        return 0;

    const QLRect r = ql_ui_node_rect(app->bar);
    /* 纵向多给 6px 的抓取范围，细进度条也好点 */
    const int inside = (ev->x >= r.x && ev->x < r.x + r.w &&
                        ev->y >= r.y - 6 && ev->y < r.y + r.h + 6);

    switch (ev->type) {
    case QL_INPUT_POINTER_DOWN:
        if (!inside)
            return 0;
        app->dragging = 1;
        app->drag_ms = (int)ms_at_x(app, r, ev->x);
        return 1;
    case QL_INPUT_POINTER_MOVE:
        if (!app->dragging)
            return 0;
        app->drag_ms = (int)ms_at_x(app, r, ev->x);
        return 1;
    case QL_INPUT_POINTER_UP:
        if (!app->dragging)
            return 0;
        app->dragging = 0;
        app->drag_ms = (int)ms_at_x(app, r, ev->x);
        return 1;
    case QL_INPUT_KEY_DOWN: {
        const int64_t pos = ql_media_position_ms(app->media);
        if (ev->key == QL_KEY_LEFT) {
            (void)ql_media_seek(app->media, pos > 5000 ? pos - 5000 : 0);
            update_ui(app, 1);
            return 1;
        }
        if (ev->key == QL_KEY_RIGHT) {
            (void)ql_media_seek(app->media, pos + 5000);
            update_ui(app, 1);
            return 1;
        }
        break;
    }
    default:
        break;
    }
    return 0;
}

static void on_play_click(QLUIRoot *ui, QLUINodeRT *node, void *user)
{
    (void)ui;
    (void)node;
    App *app = (App *)user;
    if (ql_media_state(app->media) == QL_MEDIA_PLAYING)
        (void)ql_media_pause(app->media);
    else
        (void)ql_media_play(app->media);          /* ENDED 后 play() = 重播 */
    update_ui(app, 1);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("用法：%s <音频文件>\n", argv[0]);
        return 2;
    }
    const char *path = argv[1];

    if (qlgl_init() != QL_OK)
        return 1;

    App app;
    memset(&app, 0, sizeof(app));
    app.last_shown_ms = -1000;
    app.drag_ms = -1;

    app.media = ql_media_open(path);
    if (app.media == NULL) {
        printf("打不开：%s\n", path);
        qlgl_shutdown();
        return 1;
    }

    const char *base = strrchr(path, '/');
    base = (base != NULL) ? base + 1 : path;
    snprintf(app.name_buf, sizeof(app.name_buf), "%s", base);

    app.ui = ql_ui_load_html_file(QL_EX_DIR "/index.html",
                                  QL_EX_DIR "/style.css");
    if (app.ui == NULL) {
        printf("界面编译失败：%s\n", ql_ui_text_last_error());
        ql_media_close(app.media);
        qlgl_shutdown();
        return 1;
    }

    QLUINodeRT *name = ql_ui_find_by_id(app.ui, "name");
    if (name != NULL)
        (void)ql_ui_set_text(app.ui, name, app.name_buf);
    app.time = ql_ui_find_by_id(app.ui, "time");
    app.bar = ql_ui_find_by_id(app.ui, "bar");
    app.play = ql_ui_find_by_id(app.ui, "play");
    if (app.play != NULL)
        (void)ql_ui_set_node_click_cb(app.ui, app.play, on_play_click, &app);

    app.win = ql_window_create("QLGL · 音频", W, H, QL_WINDOW_GL);
    if (app.win == NULL) {
        printf("建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_ui_free(app.ui);
        ql_media_close(app.media);
        qlgl_shutdown();
        return 1;
    }

    (void)ql_window_bind_ui(app.win, app.ui);
    ql_window_set_event_filter(app.win, on_event, &app);
    (void)ql_media_play(app.media);

    for (;;) {
        (void)ql_media_poll(app.media);

        if (app.drag_ms >= 0 && app.dragging) {
            (void)ql_media_seek(app.media, app.drag_ms);
            app.drag_ms = -1;
        } else if (!app.dragging && app.drag_ms >= 0) {
            (void)ql_media_seek(app.media, app.drag_ms);
            app.drag_ms = -1;
            update_ui(&app, 1);
        }

        update_ui(&app, 0);
        if (!ql_window_poll(app.win))
            break;
    }

    printf("欠载：%u\n", (unsigned)ql_media_underruns(app.media));
    ql_window_destroy(app.win);
    ql_ui_free(app.ui);
    ql_media_close(app.media);
    qlgl_shutdown();
    return 0;
}
