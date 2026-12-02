/**
 * @file    main.c
 * @brief   极简视频播放器：`<video>` + 文件名/时间/可调进度条/播放暂停。
 *
 *   ./build/example/example_45_video_player clip.mp4
 *
 *
 * 演示 M2：QLMedia 解出 RGBA 帧 → `ql_ui_bind_media()` 绑到 `<video>` 节点 →
 * 每来新帧把节点标脏，主循环只重绘那一块。控件仍然是普通 HTML/CSS。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <qlgl/qlgl.h>

static void ex_sleep_ms(int ms)
{
#if defined(_WIN32)
    Sleep((DWORD)ms);
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
#endif
}

#define W 480
#define H 360

/*
 * 内置演示字幕：没有任何外部 .vtt 时也能看到 <track> 的渲染效果。
 */
static const char kDemoVtt[] =
    "WEBVTT\n"
    "\n"
    "00:00.000 --> 00:02.000\n"
    "QLMedia 字幕演示（内置 WebVTT）\n"
    "\n"
    "00:02.000 --> 00:00:04.000\n"
    "同目录放一个 track.vtt，就会自动加载外部字幕\n"
    "\n"
    "00:04.000 --> 00:00:06.000\n"
    "容器内嵌字幕（mov_text/ASS）也会自动解析\n";

typedef struct {
    QLMedia    *media;
    QLWindow   *win;
    QLUIRoot   *ui;
    QLUINodeRT *video;
    QLUINodeRT *bar;
    QLUINodeRT *time;
    QLUINodeRT *play;
    int         last_shown_ms;
    int         dragging;
    int         drag_ms;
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
        pos = app->drag_ms;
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

static int64_t ms_at_x(const App *app, QLRect r, int32_t x)
{
    if (r.w <= 0)
        return 0;
    int64_t dx = x - r.x;
    if (dx < 0) dx = 0;
    if (dx > r.w) dx = r.w;
    return dx * duration_ms(app) / r.w;
}

static int on_event(QLUIRoot *ui, const QLInputEvent *ev, void *user)
{
    (void)ui;
    App *app = (App *)user;
    if (app->bar == NULL)
        return 0;
    const QLRect r = ql_ui_node_rect(app->bar);
    const int inside = (ev->x >= r.x && ev->x < r.x + r.w &&
                        ev->y >= r.y - 6 && ev->y < r.y + r.h + 6);

    switch (ev->type) {
    case QL_INPUT_POINTER_DOWN:
        if (!inside) return 0;
        app->dragging = 1;
        app->drag_ms = (int)ms_at_x(app, r, ev->x);
        return 1;
    case QL_INPUT_POINTER_MOVE:
        if (!app->dragging) return 0;
        app->drag_ms = (int)ms_at_x(app, r, ev->x);
        return 1;
    case QL_INPUT_POINTER_UP:
        if (!app->dragging) return 0;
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
        (void)ql_media_play(app->media);
    update_ui(app, 1);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("用法：%s <视频文件>\n", argv[0]);
        return 2;
    }
    const char *path = argv[1];

    if (qlgl_init() != QL_OK)
        return 1;

    App app;
    memset(&app, 0, sizeof(app));
    app.last_shown_ms = -1000;
    app.drag_ms = -1;

    const char *base = strrchr(path, '/');
    base = (base != NULL) ? base + 1 : path;
    snprintf(app.name_buf, sizeof(app.name_buf), "%s", base);

    app.ui = ql_ui_load_html_file(QL_EX_DIR "/index.html",
                                  QL_EX_DIR "/style.css");
    if (app.ui == NULL) {
        printf("界面编译失败：%s\n", ql_ui_text_last_error());
        qlgl_shutdown();
        return 1;
    }

    QLUINodeRT *name = ql_ui_find_by_id(app.ui, "name");
    if (name != NULL)
        (void)ql_ui_set_text(app.ui, name, app.name_buf);
    app.time = ql_ui_find_by_id(app.ui, "time");
    app.bar = ql_ui_find_by_id(app.ui, "bar");
    app.play = ql_ui_find_by_id(app.ui, "play");
    app.video = ql_ui_find_by_id(app.ui, "video");
    if (app.play != NULL)
        (void)ql_ui_set_node_click_cb(app.ui, app.play, on_play_click, &app);
    if (app.video == NULL) {
        printf("界面缺少 <video>\n");
        ql_ui_free(app.ui);
        qlgl_shutdown();
        return 1;
    }

    /* 打开文件 + 绑定；media 归 ui 所有，ql_ui_free() 会 close */
    app.media = ql_ui_bind_media_file(app.ui, app.video, path);
    if (app.media == NULL) {
        printf("打不开：%s\n", path);
        ql_ui_free(app.ui);
        qlgl_shutdown();
        return 1;
    }
    if (!ql_media_has_video(app.media))
        printf("提示：这个文件没有视频轨（只出声）\n");

    /*
     * 字幕：视频同目录的 track.vtt；没有就用内置演示字幕。
     */
    {
        int loaded = 0;
        QLUINodeRT *tr = ql_ui_find_by_id(app.ui, "track");
        const char *src = (tr != NULL) ? ql_ui_node_text(tr) : NULL;
        if (src != NULL && src[0] != '\0') {
            char sub_path[1024];
            if (src[0] == '/') {
                snprintf(sub_path, sizeof(sub_path), "%s", src);
            } else {
                const char *slash = strrchr(path, '/');
                if (slash != NULL)
                    snprintf(sub_path, sizeof(sub_path), "%.*s/%s",
                             (int)(slash - path), path, src);
                else
                    snprintf(sub_path, sizeof(sub_path), "%s", src);
            }
            loaded = (ql_media_load_subtitle(app.media, sub_path) == QL_OK);
        }
        if (!loaded)
            (void)ql_media_set_subtitle_text(app.media, kDemoVtt, 0);
    }

    app.win = ql_window_create("QLGL · 视频", W, H, QL_WINDOW_GL);
    if (app.win == NULL) {
        printf("建窗口失败（需要 EGL + GLES3 + X11/Wayland）\n");
        ql_ui_free(app.ui);
        qlgl_shutdown();
        return 1;
    }

    (void)ql_window_bind_ui(app.win, app.ui);
    ql_window_set_event_filter(app.win, on_event, &app);
    (void)ql_media_play(app.media);

    uint32_t serial = 0;
    for (;;) {
        (void)ql_media_poll(app.media);

        const uint32_t s = ql_media_video_serial(app.media);
        if (s != serial) {
            serial = s;
            ql_ui_invalidate(app.ui, app.video);   /* 只重绘视频那一块 */
        }

        if (app.drag_ms >= 0) {
            (void)ql_media_seek(app.media, app.drag_ms);
            app.drag_ms = -1;
            update_ui(&app, 1);
        } else {
            update_ui(&app, 0);
        }

        if (!ql_window_poll(app.win))
            break;
    }

    printf("欠载：%u\n", (unsigned)ql_media_underruns(app.media));
    ql_window_destroy(app.win);
    ql_ui_free(app.ui);
    qlgl_shutdown();
    return 0;
}
