/**
 * @file    qlinput_win32.h
 * @brief   Win32 消息 → QLInputEvent 的翻译工具（内部头文件，不安装）。
 *
 * 显示后端与测试共用这一份纯函数，避免 VK 表、UTF-16 代理对、坐标换算
 * 在两处各写一遍。调用方必须先包含 <windows.h> 与 <qlgl/qlgl.h>。
 */
#ifndef QLGL_PORT_QLINPUT_WIN32_H
#define QLGL_PORT_QLINPUT_WIN32_H

#include <windows.h>

#include <string.h>

/* 设备像素 → CSS px（四舍五入）。坐标非负；负数原样按有符号除法处理。 */
static inline int32_t ql_win32_css(int32_t v, ql_coord_t scale_fx)
{
    if (scale_fx <= 0)
        return v;
    const int64_t num = (int64_t)v * (int64_t)QL_SCALE_ONE;
    const int64_t half = (v >= 0) ? (int64_t)scale_fx / 2 : -(int64_t)scale_fx / 2;
    return (int32_t)((num + half) / (int64_t)scale_fx);
}

/*
 * VK → 逻辑键码。字母统一小写（与 X11 后端一致）；标点不在表里，
 * 由 WM_CHAR 走 QL_INPUT_TEXT。
 */
static inline uint32_t ql_win32_key_from_vk(UINT vk)
{
    if (vk >= 'A' && vk <= 'Z')
        return (uint32_t)('a' + (vk - 'A'));
    if (vk >= '0' && vk <= '9')
        return (uint32_t)vk;
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
        return (uint32_t)('0' + (vk - VK_NUMPAD0));
    if (vk >= VK_F1 && vk <= VK_F12)
        return (uint32_t)(QL_KEY_F1 + (vk - VK_F1));

    switch (vk) {
    case VK_BACK:   return QL_KEY_BACKSPACE;
    case VK_TAB:    return QL_KEY_TAB;
    case VK_RETURN: return QL_KEY_ENTER;
    case VK_ESCAPE: return QL_KEY_ESCAPE;
    case VK_SPACE:  return QL_KEY_SPACE;
    case VK_DELETE: return QL_KEY_DELETE;
    case VK_LEFT:   return QL_KEY_LEFT;
    case VK_UP:     return QL_KEY_UP;
    case VK_RIGHT:  return QL_KEY_RIGHT;
    case VK_DOWN:   return QL_KEY_DOWN;
    case VK_HOME:   return QL_KEY_HOME;
    case VK_END:    return QL_KEY_END;
    case VK_PRIOR:  return QL_KEY_PAGE_UP;
    case VK_NEXT:   return QL_KEY_PAGE_DOWN;
    case VK_INSERT: return QL_KEY_INSERT;
    default:        return QL_KEY_NONE;
    }
}

static inline uint8_t ql_win32_mods(void)
{
    uint8_t mods = 0;
    if (GetKeyState(VK_SHIFT) & 0x8000)   mods |= QL_MOD_SHIFT;
    if (GetKeyState(VK_CONTROL) & 0x8000) mods |= QL_MOD_CTRL;
    if (GetKeyState(VK_MENU) & 0x8000)    mods |= QL_MOD_ALT;
    if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000))
        mods |= QL_MOD_META;
    if (GetKeyState(VK_CAPITAL) & 0x0001) mods |= QL_MOD_CAPS;
    return mods;
}

/* 一个 Unicode 码点 → UTF-8（最多 4 字节）。返回字节数，非法码点返回 0。 */
static inline int ql_win32_cp_to_utf8(uint32_t cp, char out[4])
{
    if (cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu))
        return 0;
    if (cp < 0x80u) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800u) {
        out[0] = (char)(0xC0u | (cp >> 6));
        out[1] = (char)(0x80u | (cp & 0x3Fu));
        return 2;
    }
    if (cp < 0x10000u) {
        out[0] = (char)(0xE0u | (cp >> 12));
        out[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = (char)(0x80u | (cp & 0x3Fu));
        return 3;
    }
    out[0] = (char)(0xF0u | (cp >> 18));
    out[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
    out[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
    out[3] = (char)(0x80u | (cp & 0x3Fu));
    return 4;
}

/*
 * UTF-16 → UTF-8（含结尾 0）。`units < 0` 表示按 NUL 结尾计算。
 * 孤立代理项写成 U+FFFD；容量不够时在完整码点边界停止。
 * 返回字节数（不含结尾 0），`dst` 始终以 0 结尾（cap > 0 时）。
 */
static inline size_t ql_win32_utf16_to_utf8(const WCHAR *src, int units,
                                            char *dst, size_t cap)
{
    if (dst == NULL || cap == 0)
        return 0;
    dst[0] = '\0';
    if (src == NULL)
        return 0;

    size_t o = 0;
    for (int i = 0; units < 0 ? src[i] != 0 : i < units; i++) {
        uint32_t cp = (uint32_t)(unsigned short)src[i];
        if (cp == 0)
            break;                     /* 提前遇到 NUL：文本结束 */
        if (cp >= 0xD800u && cp <= 0xDBFFu) {
            const int have_next = (units < 0) ? (src[i + 1] != 0) : (i + 1 < units);
            if (have_next) {
                const uint32_t lo = (uint32_t)(unsigned short)src[i + 1];
                if (lo >= 0xDC00u && lo <= 0xDFFFu) {
                    cp = 0x10000u + ((cp - 0xD800u) << 10) + (lo - 0xDC00u);
                    i++;
                } else {
                    cp = 0xFFFDu;
                }
            } else {
                cp = 0xFFFDu;
            }
        } else if (cp >= 0xDC00u && cp <= 0xDFFFu) {
            cp = 0xFFFDu;
        }

        char tmp[4];
        const int n = ql_win32_cp_to_utf8(cp, tmp);
        if (n <= 0 || o + (size_t)n >= cap)
            break;
        memcpy(dst + o, tmp, (size_t)n);
        o += (size_t)n;
    }
    dst[o] = '\0';
    return o;
}

static inline void ql_win32_push_text_cp(QLInput *in, uint32_t cp)
{
    char s[5];
    const int n = ql_win32_cp_to_utf8(cp, s);
    if (n <= 0)
        return;
    s[n] = '\0';
    (void)ql_input_push_text_ex(in, s);
}

/* 把一段 UTF-16 文本按码点逐个入队（不合法的代理项丢弃）。 */
static inline void ql_win32_push_text_utf16(QLInput *in, const WCHAR *src, int units)
{
    if (src == NULL || in == NULL)
        return;
    for (int i = 0; units < 0 ? src[i] != 0 : i < units; i++) {
        uint32_t cp = (uint32_t)(unsigned short)src[i];
        if (cp >= 0xD800u && cp <= 0xDBFFu) {
            const int have_next = (units < 0) ? (src[i + 1] != 0) : (i + 1 < units);
            if (have_next) {
                const uint32_t lo = (uint32_t)(unsigned short)src[i + 1];
                if (lo >= 0xDC00u && lo <= 0xDFFFu) {
                    cp = 0x10000u + ((cp - 0xD800u) << 10) + (lo - 0xDC00u);
                    i++;
                } else {
                    continue;          /* 孤立高代理项：丢弃 */
                }
            } else {
                continue;
            }
        } else if (cp >= 0xDC00u && cp <= 0xDFFFu) {
            continue;                  /* 孤立低代理项：丢弃 */
        }
        ql_win32_push_text_cp(in, cp);
    }
}

/*
 * IME 的 GCS_CURSORPOS 是 UTF-16 码元下标，而 `ql_ui_input_set_preedit()`
 * 要的是码点下标。把前 `caret_units` 个码元里能拼成完整码点的数量数出来。
 */
static inline int ql_win32_utf16_caret_to_cp(const WCHAR *src, int units, int caret_units)
{
    if (src == NULL || caret_units <= 0)
        return 0;
    if (units >= 0 && caret_units > units)
        caret_units = units;

    int cps = 0;
    for (int i = 0; i < caret_units; i++) {
        const uint32_t cp = (uint32_t)(unsigned short)src[i];
        if (cp >= 0xD800u && cp <= 0xDBFFu && i + 1 < caret_units) {
            const uint32_t lo = (uint32_t)(unsigned short)src[i + 1];
            if (lo >= 0xDC00u && lo <= 0xDFFFu)
                i++;
        }
        cps++;
    }
    return cps;
}

#endif /* QLGL_PORT_QLINPUT_WIN32_H */
