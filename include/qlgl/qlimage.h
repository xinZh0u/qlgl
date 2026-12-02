/**
 * @file    qlimage.h
 * @brief   位图：解码结果与解码入口。绘制层与界面层共享的唯一契约。
 *
 * 两条铁律（外来数据必须有界）：
 *   1. **不信任任何输入**：`w/h/stride/len/format` 进绘制层之前先过 `ql_image_validate()`；
 *   2. **溢出先除后乘**：`w * h * bpp` 是这类模块的经典漏洞，见 `ql_image_validate()`。
 *
 * 设计见 doc/图像管线设计.md。
 */
#ifndef QLIMAGE_H
#define QLIMAGE_H

#include <stddef.h>
#include <stdint.h>

#include "qlconfig.h"

/* 解码后像素的排布。与 QLColorFormat 刻意分开：
 *   前者是"图片缓冲"，后者是"显示表面"，转换只发生在 blit 里。 */
/*
 * 顺序有讲究：**RGBA8888 必须是 0**。
 *
 * 它是最常见的"解码输出"格式，而 `QLImageDecodeReq` 通常被 memset 清零后只填
 * 关心里几个字段 —— 让 0 表示 RGBA8888，"没指定就用 RGBA8888"就是自然行为。
 * 反过来（RGB565 = 0）会踩坑：memset 出来的 0 会被当成"要 RGB565"。
 */
typedef enum {
    QL_IMAGE_RGBA8888 = 0,   /* 4 B/px，**非预乘** */
    QL_IMAGE_RGB565   = 1,   /* 2 B/px */
    QL_IMAGE_RGB888   = 2,   /* 3 B/px */
    QL_IMAGE_A8       = 3,   /* 1 B/px，灰度/蒙版 */
} QLImageFormat;

/* 解码输出的默认格式（= 0，所以 memset 出来的请求就是"要 RGBA8888"） */
#define QL_IMAGE_OUT_DEFAULT  ((uint8_t)QL_IMAGE_RGBA8888)

/* 资源在固件里的**编码**形式（不是像素格式） */
typedef enum {
    QL_IMAGE_SRC_RAW  = 0,   /* 构建期已解码：像素按 pixel_format 排布 */
    QL_IMAGE_SRC_BMP  = 1,
    QL_IMAGE_SRC_QOI  = 2,
    QL_IMAGE_SRC_PNG  = 3,
    QL_IMAGE_SRC_GIF  = 4,   /* 只取**首帧**（`QL_FEAT_IMG_GIF`）；动画不做 */
    QL_IMAGE_SRC_JPEG = 5,   /* 只能靠平台后端（`QL_FEAT_IMG_PLATFORM`） */
    QL_IMAGE_SRC_SVG  = 6,   /* 矢量文本（`QL_FEAT_IMG_SVG`；AUTO 按 `<svg`/`<?xml` 探测） */
    QL_IMAGE_SRC_AUTO = 0xFF /* 运行期探测魔数（RAW 无法探测，必须显式给） */
} QLImageSrcFormat;

typedef struct {
    const uint8_t *px;       /* 有效数据；NULL = 未解码 / 解码失败 */
    uint32_t       len;      /* 字节数 = stride * h */
    uint16_t       w, h;
    uint16_t       stride;   /* 字节/行（可大于 w*bpp，便于对齐） */
    uint8_t        format;   /* QLImageFormat */
    uint8_t        owned;    /* 1 = 归调用方（QLUIRoot）释放；0 = 指向 .rodata */
    /*
     * 内容版本（0 = 内容不变）。GL 后端按 `px` 指针缓存纹理；视频这类
     * "复用同一块缓冲、每帧内容都变"的源必须带版本号，否则会命中旧纹理
     * （画面冻在第一帧）。CPU 后端忽略它。
     */
    uint32_t       rev;
} QLImage;

/* 每个像素的字节数；未知格式返回 0 */
uint32_t ql_image_format_bpp(uint8_t format);

/*
 * 是不是 SVG 文本（按开头是否出现 `<svg` 判断，不看扩展名）。
 * 运行期需要"保留源、按尺寸重栅格化"时用它决定要不要留一份字节。
 */
int ql_image_is_svg(const void *data, size_t len);

/*
 * SVG 后端选择（需要 `QL_FEAT_IMG_SVG`）：
 *   "plutosvg" / "pluto"   纯 C 默认后端
 *   "thorvg"               C++ 后端（需要构建时 `QLGL_BUILD_THORVG=ON`）
 *   NULL / "" / "auto"     恢复默认
 * 未知或没编进来的后端返回 `QL_ERR_UNSUPPORTED`（不改变当前选择）。
 * 进程级全局状态；切换后已注册的图会在下一次重栅格化时使用新后端。
 */
QLErr       ql_image_svg_set_backend(const char *name);
const char *ql_image_svg_backend_name(void);

/*
 * 给 ThorVG 后端加载一个字体文件（`.ttf` / `.otf`），供 SVG `<text>` 使用。
 * 字体是进程级全局状态，必须在解码文本 SVG **之前**调用。
 * PlutoSVG 不渲染文本；没有编 ThorVG 时返回 `QL_ERR_UNSUPPORTED`。
 */
QLErr       ql_image_svg_load_font(const char *path);

/*
 * 只记录默认字体路径，**不立刻加载**：第一次真正解码 SVG 时才交给后端。
 *
 * `qlgl_init()` 用这个接口。文本 SVG 很少见，没用到就不该为它常驻一份
 * 字体数据（NotoSansCJK 这类 TTC 有 19 MB）。没有 SVG 后端时是空操作。
 */
void        ql_image_svg_set_default_font(const char *path);

/*
 * 校验一张图的自洽性与上界。返回 1 = 可用。
 * 检查项：format 合法、w/h 非 0、像素数 ≤ QL_CFG_IMAGE_MAX_PIXELS、
 * stride ≥ w*bpp、len == stride*h、stride 能装进 uint16。
 */
int ql_image_validate(const QLImage *img);

/*
 * 解码一段字节到 `out`（`out->px` 由本函数分配，`owned = 1`）。
 * RAW 直通；BMP/QOI/PNG/GIF 由自有解码器按开关编译；JPEG 走平台后端；
 * SVG 需要 `QL_FEAT_IMG_SVG`（vendored PlutoSVG）。
 *
 * `src_format` 传 QL_IMAGE_SRC_AUTO 时按魔数/文本特征探测
 * （PNG/BMP/QOI/GIF/JPEG，以及开头出现 `<svg` 的 SVG）。
 * `pixel_format` / `w` / `h` 只在 RAW 时使用；`target_w/target_h` 只给 SVG。
 */
typedef struct {
    const uint8_t *data;
    size_t         len;
    uint8_t        src_format;   /* QLImageSrcFormat；AUTO = 按魔数/文本特征探测 */
    uint8_t        pixel_format; /* **输入**是 RAW 时的像素格式（其他格式忽略） */
    uint8_t        out_format;   /* 想要的输出格式；0 = RGBA8888（见 QLImageFormat 顺序） */
    uint16_t       w, h;         /* **输入**是 RAW 时的尺寸（其他格式由文件头决定） */
    /*
     * SVG 的目标像素尺寸（`QL_IMAGE_SRC_SVG` / AUTO 探测到 SVG 时使用）：
     *   - 两个都 0：用 SVG 自己的 width/height/viewBox；
     *   - 只给一个：按固有宽高比补另一个；
     *   - 两个都给：精确尺寸（会被 `QL_CFG_IMAGE_SVG_MAX_DIM` 夹住）。
     * 其他格式忽略。
     */
    uint16_t       target_w, target_h;
    /*
     * SVG 的 `currentColor`（0xRRGGBB）。0 = 默认黑色；只对 SVG 有效。
     * 元素颜色变化后调用方可以重新解码（QLUI 的 SVG 重栅格化会自动带上它）。
     */
    uint32_t       current_color;
} QLImageDecodeReq;

/*
 * 解码后的像素预算（字节）。`max_decoded_bytes == 0` = 用
 * `QL_CFG_IMAGE_MAX_DECODED_BYTES` 的编译期默认值。
 *
 * 桌面应用读高分辨率壁纸时（4K RGBA 就是 33MB）可以在**局部**放开：
 *     ql_image_set_decode_budget(128u << 20);
 *     ql_image_decode(...);
 *     ql_image_set_decode_budget(0);      // 恢复默认
 * MCU 上不要动它（默认值本来就按小内存调过）。
 */
void   ql_image_set_decode_budget(size_t max_decoded_bytes);
size_t ql_image_decode_budget(void);

/* 返回 QL_OK / QL_ERR_INVAL / QL_ERR_NOMEM / QL_ERR_UNSUPPORTED */
int ql_image_decode(const QLImageDecodeReq *req, QLImage *out);

/*
 * 把一张已解好的图转到另一个像素格式（新分配，`owned = 1`）。
 * 目标格式与 `src->format` 相同时**不复制**，直接把 `src` 交出去。
 * 用途：平台后端只负责"解出来"，格式统一由这里收口（只写一份转换代码）。
 */
int ql_image_convert(const QLImage *src, uint8_t dst_format, QLImage *out);

/* ------------------------------ 平台后端 ------------------------------ */

/*
 * 平台后端：把"有系统库才能解"的格式（JPEG / GIF / WebP / HEIC…）挂到同一条
 * `ql_image_decode()` 路径上。**自有解码器先跑，返回 `QL_ERR_UNSUPPORTED` 时才问后端**
 * —— 所以后端永远抢不走 BMP/QOI/PNG，也能补上自有解码器明确不做的分支
 * （例如隔行扫描的 PNG）。
 *
 * 契约（后端作者只需满足这三条）：
 *   1. `decode()` 返回 1 = 解出来了、0 = 不认识这种数据、-1 = 认识但失败；
 *   2. `out->px` 必须用 `ql_mem_alloc()` 分配并置 `owned = 1`（失败时不要留半成品）；
 *   3. `w/h/stride/len/format` 自洽 —— **本库会重新校验**，
 *      不合规的结果一律按失败处理并释放（不信任第三方库的返回值）。
 *
 * `out_format` 是调用方想要的像素格式。后端可以只支持 RGBA8888 ——
 * 不一致时本库会用 `ql_image_convert()` 转换，转换失败算后端失败。
 *
 * `err` 可选：写一句人能看懂的原因（后端名会被自动前置），用于
 * `ql_image_last_error()` / `qltext` 的构建期报错。
 */
typedef struct QLImageBackend {
    int (*decode)(const uint8_t *data, size_t len, uint8_t out_format, QLImage *out,
                  char *err, size_t err_cap);
    const char *name;              /* "libjpeg" / "ImageIO" / "WIC"… */
} QLImageBackend;

/* 安装/卸载（传 NULL）平台后端。全局唯一；不设 = 只有自有解码器。 */
void ql_image_set_platform_backend(const QLImageBackend *be);
const QLImageBackend *ql_image_platform_backend(void);

/*
 * 按编译进来的能力自动装一个平台后端（`qlgl_init()` 会调用）：
 *   - 已有后端（应用自己装的）→ 不覆盖；
 *   - 有 libjpeg → 用 libjpeg；
 *   - 都没有 → 保持 NULL，JPEG 解码返回 `QL_ERR_UNSUPPORTED`。
 *
 * 应用通常不需要直接调用；需要换后端时在 `qlgl_init()` 之后
 * `ql_image_set_platform_backend(...)` 覆盖即可。
 */
void ql_image_backend_auto_init(void);

/* 上一次解码失败的人类可读原因（后端文案、坏块位置都在里面）；没有则返回 NULL */
const char *ql_image_last_error(void);

/*
 * Linux/PC 的参考实现：libjpeg-turbo。**只有构建时找到 libjpeg 才有**，
 * 否则返回 NULL（调用方据此决定要不要装别的后端）。
 * 用法：`ql_image_set_platform_backend(ql_image_backend_libjpeg());`
 */
#if QL_FEAT_IMG_LIBJPEG
const QLImageBackend *ql_image_backend_libjpeg(void);
#endif

#endif /* QLIMAGE_H */
